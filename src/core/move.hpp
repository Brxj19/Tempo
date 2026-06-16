#pragma once

#include "core/types.hpp"

namespace tempo::core {

enum class MoveType : std::uint8_t {
    Quiet,
    Capture,
    DoublePawnPush,
    EnPassant,
    CastleKingSide,
    CastleQueenSide,
    Promotion,
    PromotionCapture
};

struct Move {
    Square from = Square::None;
    Square to = Square::None;
    PieceType promotion = PieceType::None;
    MoveType type = MoveType::Quiet;
};

[[nodiscard]] bool operator==(const Move& lhs, const Move& rhs);
[[nodiscard]] bool operator!=(const Move& lhs, const Move& rhs);
[[nodiscard]] bool isPromotionMove(const Move& move);
[[nodiscard]] bool isCaptureMove(const Move& move);

}  // namespace tempo::core
