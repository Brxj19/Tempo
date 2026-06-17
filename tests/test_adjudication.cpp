#include <gtest/gtest.h>

#include "match/adjudication.hpp"
#include "core/variant.hpp"

namespace tempo::match {
namespace {

class MockTablebaseProber final : public TablebaseProber {
public:
    explicit MockTablebaseProber(std::optional<TablebaseWdl> result)
        : result_(result) {}

    [[nodiscard]] std::optional<TablebaseWdl> probeWdl(
        const tempo::core::Board& /*board*/) const override {
        return result_;
    }

private:
    std::optional<TablebaseWdl> result_;
};

TEST(AdjudicationTest, DrawByScoreThresholdTriggersAfterConfiguredStreak) {
    AdjudicationConfig config;
    config.drawScoreThresholdCp = 20;
    config.drawScoreMoves = 3;
    config.drawMinimumFullMoves = 2;
    Adjudicator adjudicator(config);
    const auto board = tempo::core::standardRules().initialBoard();

    EXPECT_FALSE(adjudicator.observe(1, board, 5).has_value());
    EXPECT_FALSE(adjudicator.observe(2, board, 10).has_value());
    EXPECT_FALSE(adjudicator.observe(3, board, -15).has_value());

    auto result = adjudicator.observe(4, board, 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::DrawByScore);
}

TEST(AdjudicationTest, WinByScoreTriggersForEitherSide) {
    AdjudicationConfig config;
    config.resignScoreThresholdCp = 300;
    config.resignScoreMoves = 2;

    Adjudicator whiteWin(config);
    const auto board = tempo::core::standardRules().initialBoard();
    EXPECT_FALSE(whiteWin.observe(1, board, 320).has_value());
    auto whiteResult = whiteWin.observe(2, board, 400);
    ASSERT_TRUE(whiteResult.has_value());
    EXPECT_EQ(whiteResult->winner, tempo::core::Color::White);

    Adjudicator blackWin(config);
    EXPECT_FALSE(blackWin.observe(1, board, -320).has_value());
    auto blackResult = blackWin.observe(2, board, -400);
    ASSERT_TRUE(blackResult.has_value());
    EXPECT_EQ(blackResult->winner, tempo::core::Color::Black);
}

TEST(AdjudicationTest, MaxMovesTriggersDraw) {
    AdjudicationConfig config;
    config.maxMoves = 5;
    Adjudicator adjudicator(config);
    const auto board = tempo::core::standardRules().initialBoard();

    auto result = adjudicator.observe(5, board, std::nullopt);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::DrawByMaxMoves);
}

TEST(AdjudicationTest, TablebaseDrawOverridesScoreHeuristicsWithReason) {
    AdjudicationConfig config;
    config.drawScoreThresholdCp = 20;
    config.drawScoreMoves = 2;
    config.tablebase.prober = std::make_shared<MockTablebaseProber>(TablebaseWdl::Draw);
    config.tablebase.pieceLimit = 32;

    Adjudicator adjudicator(config);
    const auto board = tempo::core::standardRules().initialBoard();
    auto result = adjudicator.observe(10, board, 0);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::DrawByTablebase);
    EXPECT_EQ(result->reason, "Draw adjudicated by Syzygy tablebase");
}

TEST(AdjudicationTest, TablebaseWinMapsWinnerRelativeToSideToMove) {
    AdjudicationConfig config;
    config.tablebase.prober = std::make_shared<MockTablebaseProber>(TablebaseWdl::Loss);
    config.tablebase.pieceLimit = 32;
    Adjudicator adjudicator(config);

    auto board = tempo::core::Board::fromFen("8/8/8/8/8/8/4k3/6K1 b - - 0 1");
    ASSERT_TRUE(board.hasValue());
    auto result = adjudicator.observe(0, board.value(), std::nullopt);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->kind, AdjudicationResultKind::WinByTablebase);
    EXPECT_EQ(result->winner, tempo::core::Color::White);
}

}  // namespace
}  // namespace tempo::match
