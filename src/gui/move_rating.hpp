#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "engine/engine.hpp"

namespace tempo::gui {

/// How good a move is. The first ones come from an engine; a user can also call a move interesting.
enum class MoveRating : std::uint8_t {
    None,
    Brilliant,
    Great,
    Best,
    Excellent,
    Good,
    Book,
    Forced,
    Inaccuracy,
    Mistake,
    Blunder,
    Interesting
};

/// The ratings that an engine gives, in the order in which they are shown.
constexpr MoveRating kEngineRatings[] = {
    MoveRating::Brilliant, MoveRating::Great, MoveRating::Best, MoveRating::Excellent, MoveRating::Good,
    MoveRating::Book, MoveRating::Forced, MoveRating::Inaccuracy, MoveRating::Mistake, MoveRating::Blunder};

/// The marks that a user gives with the keys 1 to 6.
constexpr MoveRating kUserMarks[] = {
    MoveRating::Brilliant, MoveRating::Great, MoveRating::Interesting,
    MoveRating::Inaccuracy, MoveRating::Mistake, MoveRating::Blunder};

/// What the engine says about one position of a game.
struct ReviewedPosition {
    tempo::engine::SearchScore scoreForWhite;
    /// Empty when the game ended here.
    std::vector<tempo::core::Move> bestLine;
    /// The score of the second best move, from engines that can tell. It shows whether the best one was the only one.
    std::optional<tempo::engine::SearchScore> secondForWhite;
};

/// A move with what the engine says about the positions before and after it.
struct MoveToRate {
    const tempo::core::Board& before;
    tempo::core::Move move;
    const ReviewedPosition& positionBefore;
    const ReviewedPosition& positionAfter;
    /// The move before this one, with the position that it was played in.
    const tempo::core::Board* boardBeforeLast = nullptr;
    std::optional<tempo::core::Move> lastMove;
};

/// Winning chances that the move cost its player, from 0 to 1.
[[nodiscard]] double lostChances(const MoveToRate& played);
[[nodiscard]] MoveRating rateMove(const MoveToRate& played);
/// Only by the score, for a move that is not looked at more closely: a bad rating or none.
[[nodiscard]] MoveRating ratingFor(
    const tempo::engine::SearchScore& before,
    const tempo::engine::SearchScore& after,
    tempo::core::Color mover);
/// The move leaves a piece where it can be taken for less than it is worth, although another move would have kept it.
[[nodiscard]] bool isSacrifice(const tempo::core::Board& before, const tempo::core::Move& move);

/// An inaccuracy, a mistake or a blunder.
[[nodiscard]] bool isBad(MoveRating rating);
/// "Mistake"
[[nodiscard]] QString ratingName(MoveRating rating);
/// "Good" for "!" and "Doubtful" for "?!", as chess books call the marks that a person gives.
[[nodiscard]] QString markName(MoveRating mark);
/// "?!", "?", "??", "!" or "!!", or nothing for a rating without a sign of its own.
[[nodiscard]] QString ratingMark(MoveRating rating);

/// The mark of a PGN file, such as $4 for a blunder. Nothing for other numbers.
[[nodiscard]] MoveRating ratingFromNag(int nag);
[[nodiscard]] int nagFor(MoveRating mark);

}  // namespace tempo::gui
