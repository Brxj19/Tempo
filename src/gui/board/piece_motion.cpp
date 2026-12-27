#include "gui/board/piece_motion.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include <QEasingCurve>

namespace tempo::gui {
namespace {

// Two castlings touch eight squares; more is not a move but another position
constexpr int kMostChangedSquares = 8;
constexpr double kShortestGlideMs = 200.0;
constexpr double kGlideMsPerSquare = 18.0;
constexpr double kLongestGlideMs = 320.0;
// A captured piece stays until the other one is nearly there
constexpr double kVanishStart = 0.45;
constexpr double kVanishEnd = 0.85;

struct Place {
    tempo::core::Square square = tempo::core::Square::None;
    tempo::core::Piece piece;
};

double distance(QPointF from, QPointF to) {
    return std::hypot(to.x() - from.x(), to.y() - from.y());
}

/// Takes the nearest place whose piece fits out of the list.
template <typename Fits>
std::optional<Place> takeNearest(std::vector<Place>& places, tempo::core::Square target, Fits fits) {
    auto best = places.end();
    for (auto place = places.begin(); place != places.end(); ++place) {
        if (fits(place->piece) &&
            (best == places.end() || distance(squareMiddle(place->square), squareMiddle(target)) <
                                         distance(squareMiddle(best->square), squareMiddle(target)))) {
            best = place;
        }
    }
    if (best == places.end()) {
        return std::nullopt;
    }
    const Place found = *best;
    places.erase(best);
    return found;
}

double progressAt(int elapsedMs, int durationMs) {
    return durationMs <= 0 ? 1.0 : std::clamp(static_cast<double>(elapsedMs) / durationMs, 0.0, 1.0);
}

}  // namespace

QPointF PieceMotion::placeAt(int elapsedMs) const {
    const QEasingCurve easing(kind == Kind::Settle ? QEasingCurve::OutCubic : QEasingCurve::InOutCubic);
    return from + (to - from) * easing.valueForProgress(progressAt(elapsedMs, durationMs));
}

double PieceMotion::opacityAt(int elapsedMs) const {
    const double progress = progressAt(elapsedMs, durationMs);
    if (kind == Kind::Vanish) {
        return std::clamp((kVanishEnd - progress) / (kVanishEnd - kVanishStart), 0.0, 1.0);
    }
    return kind == Kind::Appear ? progress : 1.0;
}

QPointF squareMiddle(tempo::core::Square square) {
    return {tempo::core::fileOf(square) + 0.5, tempo::core::rankOf(square) + 0.5};
}

int glideDurationMs(QPointF from, QPointF to) {
    return static_cast<int>(
        std::min(kLongestGlideMs, kShortestGlideMs + kGlideMsPerSquare * std::max(0.0, distance(from, to) - 1.0)));
}

std::vector<PieceMotion> planMotions(const PieceArray& before, const PieceArray& after) {
    std::vector<Place> gone;
    std::vector<Place> arrived;
    int changedSquares = 0;
    for (std::size_t index = 0; index < before.size(); ++index) {
        if (before[index] == after[index]) {
            continue;
        }
        ++changedSquares;
        const auto square = static_cast<tempo::core::Square>(index);
        if (!before[index].isNone()) {
            gone.push_back({square, before[index]});
        }
        if (!after[index].isNone()) {
            arrived.push_back({square, after[index]});
        }
    }
    if (changedSquares > kMostChangedSquares) {
        return {};
    }

    std::vector<PieceMotion> motions;
    int longest = 0;
    const auto glide = [&](tempo::core::Piece piece, tempo::core::Square from, tempo::core::Square to) {
        PieceMotion motion;
        motion.piece = piece;
        motion.from = squareMiddle(from);
        motion.to = squareMiddle(to);
        motion.square = to;
        motion.durationMs = glideDurationMs(motion.from, motion.to);
        longest = std::max(longest, motion.durationMs);
        motions.push_back(motion);
    };

    std::vector<Place> unexplained;
    for (const Place& place : arrived) {
        if (const auto origin =
                takeNearest(gone, place.square, [&](tempo::core::Piece piece) { return piece == place.piece; })) {
            glide(place.piece, origin->square, place.square);
        } else {
            unexplained.push_back(place);
        }
    }
    std::vector<Place> appearing;
    for (const Place& place : unexplained) {
        // A promotion, or one that is taken back: the pawn travels, and changes where it arrives
        const tempo::core::Piece pawn{tempo::core::PieceType::Pawn, place.piece.color};
        const auto origin = takeNearest(gone, place.square, [&](tempo::core::Piece piece) {
            return piece.color == place.piece.color && (piece == pawn || place.piece == pawn);
        });
        if (origin.has_value()) {
            glide(pawn, origin->square, place.square);
        } else {
            appearing.push_back(place);
        }
    }

    const int restMs = longest > 0 ? longest : static_cast<int>(kShortestGlideMs);
    const auto stay = [&](const Place& place, tempo::core::Square square, PieceMotion::Kind kind) {
        const QPointF middle = squareMiddle(place.square);
        motions.push_back({place.piece, middle, middle, square, kind, restMs});
    };
    for (const Place& place : gone) {
        stay(place, tempo::core::Square::None, PieceMotion::Kind::Vanish);
    }
    for (const Place& place : appearing) {
        stay(place, place.square, PieceMotion::Kind::Appear);
    }
    return motions;
}

}  // namespace tempo::gui
