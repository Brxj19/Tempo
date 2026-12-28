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
    game.spec.pairId = matchId;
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

std::vector<CompletedGame> makeMatch(int wins, int draws, int losses) {
    std::vector<CompletedGame> games;
    const auto add = [&](int count, tempo::match::GameOutcome outcome) {
        for (int index = 0; index < count; ++index) {
            const int id = static_cast<int>(games.size());
            games.push_back(makeCompletedGame(0, 1, outcome, id, id / 2));
        }
    };
    add(wins, tempo::match::GameOutcome::WhiteWin);
    add(draws, tempo::match::GameOutcome::Draw);
    add(losses, tempo::match::GameOutcome::BlackWin);
    return games;
}

TEST(StatsTest, SprtStatusCrossesConfiguredBounds) {
    SprtConfig config;
    config.enabled = true;

    const SprtStatus better = computeSprtStatus(makeMatch(1200, 1800, 1000), 0, 1, config);
    EXPECT_TRUE(better.enabled);
    EXPECT_NEAR(better.upperBound, 2.944, 0.001);
    EXPECT_NEAR(better.lowerBound, -2.944, 0.001);
    // For many games it must agree with the normal approximation N (m1 - m0) (2 mean - m0 - m1) / (2 variance)
    EXPECT_NEAR(better.llr, 4.50, 0.05);
    EXPECT_EQ(better.decision, SprtDecision::AcceptH1);
    const SprtStatus worse = computeSprtStatus(makeMatch(1000, 1800, 1200), 0, 1, config);
    EXPECT_EQ(worse.decision, SprtDecision::AcceptH0);
    const SprtStatus open = computeSprtStatus(makeMatch(510, 900, 500), 0, 1, config);
    EXPECT_EQ(open.decision, SprtDecision::Continue);
}

TEST(StatsTest, SprtNeedsManyGamesEvenWhenTheyAllEndTheSame) {
    SprtConfig config;
    config.enabled = true;
    // A win is worth log(P(win | +5 Elo) / P(win | 0 Elo)) = 0.0143, so that 2 wins prove nothing
    for (const bool pairs : {false, true}) {
        config.usePentanomial = pairs;
        const SprtStatus wins = computeSprtStatus(makeMatch(4, 0, 0), 0, 1, config);
        EXPECT_NEAR(wins.llr, (pairs ? 2 : 4) * 0.0143, 0.002);
        EXPECT_EQ(wins.decision, SprtDecision::Continue);
        EXPECT_EQ(computeSprtStatus(makeMatch(0, 4, 0), 0, 1, config).decision, SprtDecision::Continue);
        EXPECT_EQ(computeSprtStatus(makeMatch(0, 0, 4), 0, 1, config).decision, SprtDecision::Continue);
    }
    config.usePentanomial = false;
    EXPECT_EQ(computeSprtStatus(makeMatch(250, 0, 0), 0, 1, config).decision, SprtDecision::AcceptH1);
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
