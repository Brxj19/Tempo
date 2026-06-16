#pragma once

#include <vector>

#include "core/board.hpp"

namespace tempo::core {

[[nodiscard]] std::vector<Move> generatePseudoLegalMoves(const Board& board);
[[nodiscard]] std::vector<Move> generateStandardPseudoLegalMoves(const Board& board);
[[nodiscard]] std::vector<Move> generateChess960PseudoLegalMoves(const Board& board);
[[nodiscard]] std::vector<Move> generateLegalMoves(const Board& board);

}  // namespace tempo::core
