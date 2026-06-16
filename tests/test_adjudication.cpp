#include <gtest/gtest.h>

#include "match/adjudication.hpp"

namespace tempo::match {
namespace {

TEST(AdjudicationTest, DrawByScoreThresholdTriggersAfterConfiguredStreak) {
    AdjudicationConfig config;
    config.drawScoreThresholdCp = 20;
    config.drawScoreMoves = 3;
    config.drawMinimumFullMoves = 2;
    Adjudicator adjudicator(config);

    EXPECT_FALSE(adjudicator.observe(1, 5).has_value());
    EXPECT_FALSE(adjudicator.observe(2, 10).has_value());
    EXPECT_FALSE(adjudicator.observe(3, -15).has_value());

    auto result = adjudicator.observe(4, 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::DrawByScore);
}

TEST(AdjudicationTest, WinByScoreTriggersForEitherSide) {
    AdjudicationConfig config;
    config.resignScoreThresholdCp = 300;
    config.resignScoreMoves = 2;

    Adjudicator whiteWin(config);
    EXPECT_FALSE(whiteWin.observe(1, 320).has_value());
    auto whiteResult = whiteWin.observe(2, 400);
    ASSERT_TRUE(whiteResult.has_value());
    EXPECT_EQ(whiteResult->winner, tempo::core::Color::White);

    Adjudicator blackWin(config);
    EXPECT_FALSE(blackWin.observe(1, -320).has_value());
    auto blackResult = blackWin.observe(2, -400);
    ASSERT_TRUE(blackResult.has_value());
    EXPECT_EQ(blackResult->winner, tempo::core::Color::Black);
}

TEST(AdjudicationTest, MaxMovesTriggersDraw) {
    AdjudicationConfig config;
    config.maxMoves = 5;
    Adjudicator adjudicator(config);

    auto result = adjudicator.observe(5, std::nullopt);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::DrawByMaxMoves);
}

}  // namespace
}  // namespace tempo::match
