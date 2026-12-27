#pragma once

#include <array>
#include <vector>

#include <QPointF>

#include "core/types.hpp"

namespace tempo::gui {

using PieceArray = std::array<tempo::core::Piece, 64>;

/// How one piece gets from the old position to the new one. Places are in squares from the corner of a1,
/// so (4.5, 0.5) is the middle of e1. They stay right when the board is flipped or gets another size.
struct PieceMotion {
    tempo::core::Piece piece;
    QPointF from;
    QPointF to;
    /// The square whose piece this motion stands for, or None for a piece that is taken away.
    tempo::core::Square square = tempo::core::Square::None;
    enum class Kind {
        Glide,  ///< starts and ends slowly
        Settle, ///< already in motion, so it only ends slowly
        Vanish,
        Appear
    } kind = Kind::Glide;
    int durationMs = 0;

    [[nodiscard]] QPointF placeAt(int elapsedMs) const;
    [[nodiscard]] double opacityAt(int elapsedMs) const;
};

[[nodiscard]] QPointF squareMiddle(tempo::core::Square square);

/// A piece that is dropped or runs back needs less time than one that travels by itself.
[[nodiscard]] int glideDurationMs(QPointF from, QPointF to);
inline constexpr int kSettleMs = 130;

/// The motions between two positions, for a move, a move that is taken back, or an answer right after a
/// move. Empty when so much is different that the board should simply show the new position.
[[nodiscard]] std::vector<PieceMotion> planMotions(const PieceArray& before, const PieceArray& after);

}  // namespace tempo::gui
