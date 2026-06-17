#include <cmath>
#include <vector>

#include <gtest/gtest.h>

#include "tournament/stats.hpp"

namespace tempo::tournament {
namespace {

CompletedGame makeCompletedGame(
    int white,
    int black,
    tempo::match::GameOutcome outcome,
    int id,
    int matchId = 0) {
    CompletedGame game;
    game.spec.id = id;
    game.spec.matchId = matchId;
    game.whiteParticipantIndex = white;
    game.blackParticipantIndex = black;
    game.result.outcome = outcome;
    return game;
}

TournamentConfig makeConfig(int participants) {
    TournamentConfig config;
    for (int index = 0; index < participants; ++index) {
        TournamentParticipant participant;
        participant.name = "Engine " + std::to_string(index + 1);
        config.participants.push_back(participant);
    }
    return config;
}

TEST(StatsTest, MatchStatisticsReportScoreEloLosAndDrawRatio) {
    const std::vector<CompletedGame> games = {
        makeCompletedGame(0, 1, tempo::match::GameOutcome::WhiteWin, 0),
        makeCompletedGame(1, 0, tempo::match::GameOutcome::Draw, 1),
        makeCompletedGame(0, 1, tempo::match::GameOutcome::BlackWin, 2),
        makeCompletedGame(1, 0, tempo::match::GameOutcome::BlackWin, 3),
    };

    const MatchStatistics stats = computeMatchStatistics(games, 0, 1);
    EXPECT_EQ(stats.wins, 2);
    EXPECT_EQ(stats.losses, 1);
    EXPECT_EQ(stats.draws, 1);
    EXPECT_EQ(stats.totalGames, 4);
    EXPECT_NEAR(stats.score, 0.625, 1e-9);
    EXPECT_NEAR(stats.scorePercent, 62.5, 1e-9);
    EXPECT_NEAR(stats.drawRatio, 0.25, 1e-9);
    EXPECT_GT(stats.eloDifference, 0.0);
    EXPECT_GT(stats.eloError95, 0.0);
    EXPECT_GT(stats.los, 0.5);
}

TEST(StatsTest, SprtStatusCrossesConfiguredBounds) {
    std::vector<CompletedGame> games;
    for (int index = 0; index < 12; ++index) {
        games.push_back(makeCompletedGame(0, 1, tempo::match::GameOutcome::WhiteWin, index, index / 2));
    }

    SprtConfig config;
    config.enabled = true;
    config.elo0 = 0.0;
    config.elo1 = 5.0;
    config.alpha = 0.05;
    config.beta = 0.05;

    const SprtStatus status = computeSprtStatus(games, 0, 1, config);
    EXPECT_TRUE(status.enabled);
    EXPECT_GT(status.upperBound, 0.0);
    EXPECT_LT(status.lowerBound, 0.0);
    EXPECT_EQ(status.decision, SprtDecision::AcceptH1);
}

TEST(StatsTest, PentanomialSprtCountsReversedPairs) {
    const std::vector<CompletedGame> games = {
        makeCompletedGame(0, 1, tempo::match::GameOutcome::WhiteWin, 0, 10),
        makeCompletedGame(1, 0, tempo::match::GameOutcome::Draw, 1, 10),
        makeCompletedGame(0, 1, tempo::match::GameOutcome::Draw, 2, 11),
        makeCompletedGame(1, 0, tempo::match::GameOutcome::BlackWin, 3, 11),
    };

    SprtConfig config;
    config.enabled = true;
    config.usePentanomial = true;

    const SprtStatus status = computeSprtStatus(games, 0, 1, config);
    EXPECT_EQ(status.pentanomial.wd, 2);
    EXPECT_EQ(status.pentanomial.split, 0);
}

TEST(StatsTest, StandingsAndCrosstableAggregateTournamentResults) {
    TournamentConfig config = makeConfig(3);
    const std::vector<CompletedGame> games = {
        makeCompletedGame(0, 1, tempo::match::GameOutcome::WhiteWin, 0),
        makeCompletedGame(1, 2, tempo::match::GameOutcome::Draw, 1),
        makeCompletedGame(2, 0, tempo::match::GameOutcome::BlackWin, 2),
    };

    const auto standings = computeStandings(config, games);
    ASSERT_EQ(standings.size(), 3U);
    EXPECT_EQ(standings.front().participantIndex, 0);
    EXPECT_NEAR(standings.front().points, 2.0, 1e-9);

    const auto table = computeCrosstable(config, games);
    ASSERT_EQ(table.size(), 3U);
    EXPECT_EQ(table[0][1].wins, 1);
    EXPECT_EQ(table[1][2].draws, 1);
    EXPECT_EQ(table[2][0].losses, 1);
}

}  // namespace
}  // namespace tempo::tournament
