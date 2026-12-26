#include <atomic>
#include <chrono>
#include <filesystem>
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
    definition.timeoutPolicy.handshakeMs = 500;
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
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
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

}  // namespace
}  // namespace tempo::tournament
