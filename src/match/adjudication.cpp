#include "match/adjudication.hpp"

#include <cstdlib>

#include "core/types.hpp"

namespace tempo::match {

namespace {

std::string tablebaseReason(TablebaseWdl wdl, tempo::core::Color sideToMove) {
    const bool whiteToMove = sideToMove == tempo::core::Color::White;
    switch (wdl) {
    case TablebaseWdl::Draw:
        return "Draw adjudicated by Syzygy tablebase";
    case TablebaseWdl::Win:
    case TablebaseWdl::CursedWin:
        return whiteToMove
            ? "White win adjudicated by Syzygy tablebase"
            : "Black win adjudicated by Syzygy tablebase";
    case TablebaseWdl::Loss:
    case TablebaseWdl::BlessedLoss:
        return whiteToMove
            ? "Black win adjudicated by Syzygy tablebase"
            : "White win adjudicated by Syzygy tablebase";
    }

    return "Tablebase adjudication";
}

}  // namespace

Adjudicator::Adjudicator(AdjudicationConfig config) : config_(std::move(config)) {}

const AdjudicationConfig& Adjudicator::config() const {
    return config_;
}

std::optional<AdjudicationResult> Adjudicator::probeTablebase(const tempo::core::Board& board) const {
    if (config_.tablebase.prober == nullptr ||
        config_.tablebase.pieceLimit <= 0 ||
        countPieces(board) > config_.tablebase.pieceLimit) {
        return std::nullopt;
    }

    const auto wdl = config_.tablebase.prober->probeWdl(board);
    if (!wdl.has_value()) {
        return std::nullopt;
    }

    switch (*wdl) {
    case TablebaseWdl::Draw:
        return AdjudicationResult{
            AdjudicationResultKind::DrawByTablebase,
            std::nullopt,
            tablebaseReason(*wdl, board.sideToMove())};
    case TablebaseWdl::Win:
    case TablebaseWdl::CursedWin:
        return AdjudicationResult{
            AdjudicationResultKind::WinByTablebase,
            board.sideToMove(),
            tablebaseReason(*wdl, board.sideToMove())};
    case TablebaseWdl::Loss:
    case TablebaseWdl::BlessedLoss:
        return AdjudicationResult{
            AdjudicationResultKind::WinByTablebase,
            tempo::core::oppositeColor(board.sideToMove()),
            tablebaseReason(*wdl, board.sideToMove())};
    }

    return std::nullopt;
}

std::optional<AdjudicationResult> Adjudicator::observe(
    int completedFullMoves,
    const tempo::core::Board& board,
    std::optional<int> whiteScoreCp) {
    if (const auto tablebase = probeTablebase(board); tablebase.has_value()) {
        return tablebase;
    }

    if (config_.maxMoves.has_value() && completedFullMoves >= *config_.maxMoves) {
        return AdjudicationResult{
            AdjudicationResultKind::DrawByMaxMoves,
            std::nullopt,
            "Draw adjudicated by maximum move limit"};
    }

    if (!whiteScoreCp.has_value()) {
        return std::nullopt;
    }

    if (config_.drawScoreThresholdCp.has_value() &&
        completedFullMoves >= config_.drawMinimumFullMoves &&
        std::abs(*whiteScoreCp) <= *config_.drawScoreThresholdCp) {
        ++drawStreak_;
    } else {
        drawStreak_ = 0;
    }

    if (config_.drawScoreMoves > 0 && drawStreak_ >= config_.drawScoreMoves) {
        return AdjudicationResult{
            AdjudicationResultKind::DrawByScore,
            std::nullopt,
            "Draw adjudicated by score threshold"};
    }

    if (config_.resignScoreThresholdCp.has_value() &&
        *whiteScoreCp >= *config_.resignScoreThresholdCp) {
        ++whiteWinStreak_;
        blackWinStreak_ = 0;
    } else if (config_.resignScoreThresholdCp.has_value() &&
               *whiteScoreCp <= -*config_.resignScoreThresholdCp) {
        ++blackWinStreak_;
        whiteWinStreak_ = 0;
    } else {
        whiteWinStreak_ = 0;
        blackWinStreak_ = 0;
    }

    if (config_.resignScoreMoves > 0 && whiteWinStreak_ >= config_.resignScoreMoves) {
        return AdjudicationResult{
            AdjudicationResultKind::WinByScore,
            tempo::core::Color::White,
            "White win adjudicated by score threshold"};
    }

    if (config_.resignScoreMoves > 0 && blackWinStreak_ >= config_.resignScoreMoves) {
        return AdjudicationResult{
            AdjudicationResultKind::WinByScore,
            tempo::core::Color::Black,
            "Black win adjudicated by score threshold"};
    }

    return std::nullopt;
}

}  // namespace tempo::match
