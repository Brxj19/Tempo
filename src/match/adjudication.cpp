#include "match/adjudication.hpp"

#include <cstdlib>

#include "core/types.hpp"

namespace tempo::match {

Adjudicator::Adjudicator(AdjudicationConfig config) : config_(std::move(config)) {}

const AdjudicationConfig& Adjudicator::config() const {
    return config_;
}

std::optional<AdjudicationResult> Adjudicator::observe(
    int completedFullMoves,
    std::optional<int> whiteScoreCp) {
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
