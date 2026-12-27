#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "tournament/schedule.hpp"
#include "tournament/tournament.hpp"

namespace tempo::tournament {
namespace {

std::string mockEnginePath() {
    return std::string(TEMPO_TEST_BINARY_DIR) + "/tempo_mock_engine";
}

tempo::engine::EngineDefinition makeDefinition(const std::string& name, const std::string& mode) {
    tempo::engine::EngineDefinition definition;
    definition.name = name;
    definition.executablePath = mockEnginePath();
    definition.protocol = tempo::engine::EngineProtocol::Uci;
    definition.arguments = {"uci", mode};
    // macOS checks a new program on its first start, which can take most of a second
    definition.timeoutPolicy.handshakeMs = 5000;
    definition.timeoutPolicy.readyMs = 500;
    definition.timeoutPolicy.searchMs = 500;
    definition.timeoutPolicy.quitMs = 500;
    definition.timeoutPolicy.ioPollMs = 20;
    return definition;
}

TournamentConfig makeTournamentConfig(int participants, const std::string& mode = "deterministic") {
    TournamentConfig config;
    config.type = TournamentType::RoundRobin;
    config.rounds = 1;
    config.gamesPerEncounter = 2;
    config.concurrency = 2;
    config.seed = 42;
    config.timeControl.fixedNodes = 256;
    config.adjudication.maxMoves = 2;
    for (int index = 0; index < participants; ++index) {
        TournamentParticipant participant;
        participant.name = "Engine " + std::to_string(index + 1);
        participant.engine = makeDefinition(participant.name, mode);
        config.participants.push_back(participant);
    }
    return config;
}

TEST(TournamentScheduleTest, RoundRobinScheduleIsDeterministicAndFair) {
    TournamentConfig config = makeTournamentConfig(4);
    auto schedule = generateRoundRobinSchedule(config, 0, 0);
    ASSERT_TRUE(schedule.hasValue()) << schedule.error();
    ASSERT_FALSE(schedule.value().empty());

    auto scheduleAgain = generateRoundRobinSchedule(config, 0, 0);
    ASSERT_TRUE(scheduleAgain.hasValue()) << scheduleAgain.error();
    EXPECT_EQ(schedule.value().size(), scheduleAgain.value().size());

    std::vector<int> whiteCounts(config.participants.size(), 0);
    std::vector<int> blackCounts(config.participants.size(), 0);
    for (std::size_t index = 0; index < schedule.value().size(); ++index) {
        EXPECT_EQ(schedule.value()[index].id, scheduleAgain.value()[index].id);
        EXPECT_EQ(schedule.value()[index].whiteIndex, scheduleAgain.value()[index].whiteIndex);
        EXPECT_EQ(schedule.value()[index].blackIndex, scheduleAgain.value()[index].blackIndex);
        ++whiteCounts[static_cast<std::size_t>(schedule.value()[index].whiteIndex)];
        ++blackCounts[static_cast<std::size_t>(schedule.value()[index].blackIndex)];
    }

    for (std::size_t index = 0; index < whiteCounts.size(); ++index) {
        EXPECT_LE(std::abs(whiteCounts[index] - blackCounts[index]), 1);
    }
}

TEST(TournamentScheduleTest, GauntletAndSwissSchedulesGenerateExpectedPairings) {
    TournamentConfig config = makeTournamentConfig(4);
    config.type = TournamentType::Gauntlet;
    auto gauntlet = generateGauntletSchedule(config, 0, 0);
    ASSERT_TRUE(gauntlet.hasValue()) << gauntlet.error();
    for (const GameSpec& game : gauntlet.value()) {
        EXPECT_TRUE(game.whiteIndex == 0 || game.blackIndex == 0);
    }

    config.type = TournamentType::Swiss;
    const std::vector<StandingEntry> standings = {
        {0, "A", 0, 0, 0, 0, 0.0, 0.0},
        {1, "B", 0, 0, 0, 0, 0.0, 0.0},
        {2, "C", 0, 0, 0, 0, 0.0, 0.0},
        {3, "D", 0, 0, 0, 0, 0.0, 0.0},
    };
    std::vector<int> byes;
    auto swiss = generateSwissRound(config, standings, {}, &byes, 1, 0, 0);
    ASSERT_TRUE(swiss.hasValue()) << swiss.error();
    ASSERT_EQ(swiss.value().size(), 4U);
}

TEST(TournamentRunnerTest, UsesConfiguredConcurrencyAndCompletesGames) {
    TournamentConfig config = makeTournamentConfig(3);
    config.statePath = (std::filesystem::temp_directory_path() / "tempo_tournament_state.json").string();
    config.pgnOutputPath = (std::filesystem::temp_directory_path() / "tempo_tournament_games.pgn").string();
    std::filesystem::remove(config.statePath);
    std::filesystem::remove(config.pgnOutputPath);

    Tournament tournament;
    int maxRunning = 0;
    tournament.updated.connect([&](const TournamentSnapshot& snapshot) {
        maxRunning = std::max(maxRunning, static_cast<int>(snapshot.runningGames.size()));
    });

    tournament.start(config);

    EXPECT_TRUE(tournament.snapshot().finished);
    EXPECT_EQ(tournament.snapshot().completedGamesCount, 6);
    EXPECT_GE(maxRunning, 2);
}

// REQ-GUI-03c: Stop Tournament works while engines think, and half games are not counted.
TEST(TournamentRunnerTest, StopEndsRunningGamesAtOnce) {
    TournamentConfig config = makeTournamentConfig(3, "thinks_until_stop");
    for (TournamentParticipant& participant : config.participants) {
        participant.engine.timeoutPolicy.searchMs = 20000;
    }
    Tournament tournament;
    std::atomic<int> liveUpdates{0};
    tournament.gameUpdated.connect([&](const LiveGame&) { ++liveUpdates; });
    std::thread runner([&] { tournament.start(config); });
    // Not before the engines run and think
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (liveUpdates.load() < 2 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const auto asked = std::chrono::steady_clock::now();
    tournament.stop();
    runner.join();
    EXPECT_LT(std::chrono::steady_clock::now() - asked, std::chrono::seconds(3));
    EXPECT_TRUE(tournament.snapshot().finished);
    EXPECT_TRUE(tournament.snapshot().completedGames.empty());
    EXPECT_TRUE(tournament.snapshot().runningGames.empty());
    EXPECT_EQ(tournament.snapshot().statusMessage, "Tournament stopped");
    EXPECT_GE(liveUpdates.load(), 2);
}

TEST(TournamentRunnerTest, ResumeSkipsAlreadyCompletedGamesFromState) {
    TournamentConfig config = makeTournamentConfig(2);
    config.concurrency = 1;
    config.statePath = (std::filesystem::temp_directory_path() / "tempo_resume_state.json").string();
    config.pgnOutputPath = (std::filesystem::temp_directory_path() / "tempo_resume_games.pgn").string();
    std::filesystem::remove(config.statePath);
    std::filesystem::remove(config.pgnOutputPath);

    Tournament firstRun;
    bool stopIssued = false;
    firstRun.gameFinished.connect([&](const CompletedGame&) {
        if (!stopIssued) {
            stopIssued = true;
            firstRun.stop();
        }
    });
    firstRun.start(config);
    EXPECT_GE(firstRun.snapshot().completedGamesCount, 1);
    EXPECT_LT(firstRun.snapshot().completedGamesCount, 2);

    Tournament resumed;
    resumed.start(config);
    EXPECT_TRUE(resumed.snapshot().finished);
    EXPECT_EQ(resumed.snapshot().completedGamesCount, 2);
}

TEST(TournamentScheduleTest, BothGamesOfAPairHaveTheSamePlayersAndOpening) {
    for (const int gamesPerEncounter : {1, 2, 3}) {
        TournamentConfig config = makeTournamentConfig(4);
        config.openings.reversedPairs = true;
        config.gamesPerEncounter = gamesPerEncounter;
        config.rounds = 2;
        for (const bool gauntlet : {false, true}) {
            const auto schedule =
                gauntlet ? generateGauntletSchedule(config, 0, 0) : generateRoundRobinSchedule(config, 0, 0);
            ASSERT_TRUE(schedule.hasValue()) << schedule.error();
            std::map<int, std::vector<GameSpec>> pairs;
            for (const GameSpec& game : schedule.value()) {
                pairs[game.openingIndex / 2].push_back(game);
                EXPECT_EQ(game.openingIndex / 2, game.pairId);
            }
            EXPECT_EQ(pairs.size() * 2U, schedule.value().size());
            for (const auto& [id, games] : pairs) {
                ASSERT_EQ(games.size(), 2U);
                EXPECT_EQ(games[0].whiteIndex, games[1].blackIndex);
                EXPECT_EQ(games[0].blackIndex, games[1].whiteIndex);
            }
        }
    }
}

std::string statePath(const std::string& name) {
    const std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::filesystem::remove(path);
    return path;
}

// REQ-TOUR-01e: the pairs of a round must not change because some of its games are already played.
TEST(TournamentRunnerTest, ResumedSwissPlaysTheSamePairs) {
    TournamentConfig config = makeTournamentConfig(6);
    config.type = TournamentType::Swiss;
    config.rounds = 3;
    config.concurrency = 1;
    config.adjudication.maxMoves = 0;
    const auto pairs = [](const TournamentSnapshot& snapshot) {
        std::map<int, std::pair<int, int>> players;
        for (const CompletedGame& game : snapshot.completedGames) {
            players[game.spec.id] = {game.whiteParticipantIndex, game.blackParticipantIndex};
        }
        return players;
    };
    Tournament whole;
    whole.start(config);
    ASSERT_EQ(whole.snapshot().completedGamesCount, 18);

    config.statePath = statePath("tempo_swiss_state.json");
    for (int run = 0; run < 18; ++run) {
        Tournament part;
        part.gameFinished.connect([&](const CompletedGame&) { part.stop(); });
        part.start(config);
        ASSERT_EQ(part.snapshot().completedGamesCount, run + 1);
    }
    Tournament last;
    last.start(config);
    EXPECT_EQ(last.snapshot().statusMessage, "Tournament complete");
    EXPECT_EQ(pairs(last.snapshot()), pairs(whole.snapshot()));

    // The games come back with their moves
    for (std::size_t index = 0; index < last.snapshot().completedGames.size(); ++index) {
        EXPECT_EQ(
            last.snapshot().completedGames[index].moves.size(), whole.snapshot().completedGames[index].moves.size());
        EXPECT_FALSE(last.snapshot().completedGames[index].moves.empty());
        EXPECT_NE(last.snapshot().completedGames[index].pgn.find("[White \"Engine"), std::string::npos);
    }
}

TEST(TournamentRunnerTest, StateOfAnotherTournamentIsRefusedAndKept) {
    TournamentConfig config = makeTournamentConfig(3);
    config.statePath = statePath("tempo_other_state.json");
    Tournament first;
    first.start(config);
    ASSERT_EQ(first.snapshot().completedGamesCount, 6);
    const auto size = std::filesystem::file_size(config.statePath);

    TournamentConfig other = config;
    other.participants.pop_back();
    Tournament second;
    second.start(other);
    EXPECT_TRUE(second.snapshot().finished);
    EXPECT_NE(second.snapshot().statusMessage.find("another tournament"), std::string::npos);
    EXPECT_EQ(std::filesystem::file_size(config.statePath), size);

    std::ofstream(config.statePath) << "{\"completedGames\": [{\"id\": 0, \"whiteIndex\": 7, \"blackIndex\": 1";
    Tournament third;
    third.start(config);
    EXPECT_NE(third.snapshot().statusMessage.find("damaged"), std::string::npos);

    // From a version that did not save the names
    std::ofstream(config.statePath)
        << "{\"completedGames\": [{\"id\": 0, \"whiteIndex\": 7, \"blackIndex\": 1, \"resultOutcome\": 1}]}";
    Tournament fourth;
    fourth.start(config);
    EXPECT_NE(fourth.snapshot().statusMessage.find("another tournament"), std::string::npos);
}

TEST(TournamentRunnerTest, KnockoutPlaysTieBreaksAndGivesFreeRoundsAtTheStart) {
    // Every game ends as a draw after two moves
    TournamentConfig config = makeTournamentConfig(5);
    config.type = TournamentType::Knockout;
    config.openings.reversedPairs = true;
    Tournament tournament;
    tournament.start(config);
    const TournamentSnapshot& snapshot = tournament.snapshot();
    EXPECT_EQ(snapshot.statusMessage, "Tournament complete. Engine 1 wins");

    std::map<int, std::set<int>> playersByRound;
    std::map<int, int> gamesByMatch;
    std::map<int, int> whiteGames;
    for (const CompletedGame& game : snapshot.completedGames) {
        playersByRound[game.spec.round].insert({game.whiteParticipantIndex, game.blackParticipantIndex});
        ++gamesByMatch[game.spec.matchId];
        whiteGames[game.spec.matchId] += game.whiteParticipantIndex < game.blackParticipantIndex ? 1 : 0;
    }
    EXPECT_EQ(playersByRound[1], (std::set<int>{3, 4}));
    EXPECT_EQ(playersByRound[2], (std::set<int>{0, 1, 2, 3}));
    EXPECT_EQ(playersByRound[3].size(), 2U);
    EXPECT_EQ(gamesByMatch.size(), 4U);
    for (const auto& [match, games] : gamesByMatch) {
        EXPECT_EQ(games, 8);
        EXPECT_EQ(whiteGames[match], 4);
    }
}

}  // namespace
}  // namespace tempo::tournament
