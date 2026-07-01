#include <chrono>

#include <gtest/gtest.h>

#include "cli/run_model.hpp"

namespace tempo::cli {
namespace {

TEST(CliRunModelTest, JsonLinesEscapeStringsAndUseStableEventNames) {
    RunEvent event;
    event.type = RunEventType::Warning;
    event.snapshot.type = RunType::Tournament;
    event.snapshot.state = RunState::Running;
    event.snapshot.modeName = "round-robin";
    event.snapshot.totalGames = 4;
    event.snapshot.completedGames = 1;
    event.message = "bad \"engine\"\nline";

    const std::string line = toJsonLine(event);

    EXPECT_NE(line.find("\"type\":\"warning\""), std::string::npos);
    EXPECT_NE(line.find("\"run_type\":\"tournament\""), std::string::npos);
    EXPECT_NE(line.find("\"message\":\"bad \\\"engine\\\"\\nline\""), std::string::npos);
}

TEST(CliRunModelTest, TournamentSnapshotAdaptsToRunSnapshot) {
    tempo::tournament::TournamentSnapshot tournament;
    tournament.config.concurrency = 2;
    tournament.config.participants.resize(2);
    tournament.config.participants[0].name = "A";
    tournament.config.participants[1].name = "B";
    tournament.scheduledGames = 10;
    tournament.completedGamesCount = 5;
    tournament.runningGames.push_back({{3, 0, 1, 2, 0, -1, false, 0}, 0, 1, "A", "B"});
    tournament.matchStatistics.wins = 2;
    tournament.matchStatistics.losses = 1;
    tournament.matchStatistics.draws = 2;

    const auto snapshot = fromTournamentSnapshot(
        tournament,
        RunType::Match,
        std::chrono::steady_clock::now() - std::chrono::seconds(20));

    EXPECT_EQ(snapshot.type, RunType::Match);
    EXPECT_EQ(snapshot.state, RunState::Running);
    EXPECT_EQ(snapshot.totalGames, 10);
    EXPECT_EQ(snapshot.completedGames, 5);
    EXPECT_EQ(snapshot.runningGames, 1);
    ASSERT_EQ(snapshot.activeGames.size(), 1U);
    EXPECT_EQ(snapshot.activeGames[0].gameNumber, 4);
    EXPECT_EQ(snapshot.activeGames[0].white, "A");
    EXPECT_EQ(snapshot.activeGames[0].black, "B");
    EXPECT_TRUE(snapshot.etaSeconds.has_value());
}

}  // namespace
}  // namespace tempo::cli
