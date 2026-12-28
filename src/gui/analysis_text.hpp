#pragma once

#include <optional>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "engine/engine.hpp"

namespace tempo::gui {

/// "White is slightly better.", for people who don't read engine scores.
[[nodiscard]] QString verdictText(const tempo::engine::SearchScore& scoreForWhite);

/// "+0.3" or "#4", the score with no more digits than a person can use.
[[nodiscard]] QString shortScore(const tempo::engine::SearchScore& scoreForWhite);

/// "12... Nf6 13. O-O", at most `limit` moves.
[[nodiscard]] QString numberedLine(
    const tempo::core::Board& board,
    const std::vector<tempo::core::Move>& moves,
    std::size_t limit);

/// How the game ended on this board, or nothing while there are moves to play.
[[nodiscard]] QString finishedText(const tempo::core::Board& board);

/// The same position with the other side to move, to see what it threatens. There is none in check, or
/// when the other side has no move.
[[nodiscard]] std::optional<tempo::core::Board> boardAfterPass(const tempo::core::Board& board);

}  // namespace tempo::gui
