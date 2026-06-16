#include "core/move.hpp"

namespace tempo::core {

bool operator==(const Move& lhs, const Move& rhs) {
    return lhs.from == rhs.from &&
        lhs.to == rhs.to &&
        lhs.promotion == rhs.promotion &&
        lhs.type == rhs.type;
}

bool operator!=(const Move& lhs, const Move& rhs) {
    return !(lhs == rhs);
}

bool isPromotionMove(const Move& move) {
    return move.type == MoveType::Promotion || move.type == MoveType::PromotionCapture;
}

bool isCaptureMove(const Move& move) {
    return move.type == MoveType::Capture ||
        move.type == MoveType::EnPassant ||
        move.type == MoveType::PromotionCapture;
}

}  // namespace tempo::core
