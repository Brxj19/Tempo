#pragma once

#include <cstdint>

#include "core/types.hpp"

namespace tempo::core::zobrist {

[[nodiscard]] uint64_t pieceSquare(Piece piece, Square square);
[[nodiscard]] uint64_t castling(CastlingRights rights);
[[nodiscard]] uint64_t enPassantFile(Square square);
[[nodiscard]] uint64_t sideToMove();

}  // namespace tempo::core::zobrist
