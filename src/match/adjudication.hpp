#pragma once

#include <optional>
#include <string>

#include "core/types.hpp"

namespace tempo::match {

struct AdjudicationConfig {
    std::optional<int> drawScoreThresholdCp;
    int drawScoreMoves = 0;
    int drawMinimumFullMoves = 0;
    std::optional<int> resignScoreThresholdCp;
    int resignScoreMoves = 0;
    std::optional<int> maxMoves;
};

enum class AdjudicationResultKind {
    DrawByScore,
    WinByScore,
    DrawByMaxMoves
};

struct AdjudicationResult {
    AdjudicationResultKind kind = AdjudicationResultKind::DrawByScore;
    std::optional<tempo::core::Color> winner;
    std::string reason;
};

class Adjudicator {
public:
    explicit Adjudicator(AdjudicationConfig config);

    [[nodiscard]] const AdjudicationConfig& config() const;
    [[nodiscard]] std::optional<AdjudicationResult> observe(
        int completedFullMoves,
        std::optional<int> whiteScoreCp);

private:
    AdjudicationConfig config_;
    int drawStreak_ = 0;
    int whiteWinStreak_ = 0;
    int blackWinStreak_ = 0;
};

}  // namespace tempo::match
