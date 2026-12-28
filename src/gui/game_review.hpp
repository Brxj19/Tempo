#pragma once

#include <array>
#include <optional>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "gui/move_rating.hpp"

namespace tempo::gui {

/// How one side played.
struct PlayerReview {
    /// The number of moves with each rating.
    std::array<int, static_cast<std::size_t>(MoveRating::Interesting) + 1U> counts{};
    /// From 0 to 100. Not there for a side that has not moved. Forced moves say nothing about the player.
    std::optional<double> accuracy;

    [[nodiscard]] int count(MoveRating rating) const { return counts[static_cast<std::size_t>(rating)]; }
};

/// A game with the engine's view of each position. Positions that are not checked yet are empty.
class GameReview {
public:
    GameReview() = default;
    GameReview(const tempo::core::Board& start, const std::vector<tempo::core::Move>& moves);

    void setPosition(int ply, const ReviewedPosition& position);

    /// The positions of the game: the start, then the one after each move.
    [[nodiscard]] const std::vector<tempo::core::Board>& boards() const;
    [[nodiscard]] const std::vector<tempo::core::Move>& moves() const;
    [[nodiscard]] const std::optional<ReviewedPosition>& position(int ply) const;
    [[nodiscard]] bool isEmpty() const;
    [[nodiscard]] int checkedPositions() const;
    [[nodiscard]] bool isComplete() const;

    /// The rating of the move that leads to this position. It looks at the winning chances that the
    /// move gave away, because a pawn matters in an equal game and hardly when one side wins anyway.
    [[nodiscard]] MoveRating rating(int ply) const;
    /// "Mistake. Nd3 was best.", or nothing for a move that was not bad.
    [[nodiscard]] QString note(int ply) const;
    /// The better line that belongs to the note.
    [[nodiscard]] QString betterLine(int ply) const;
    [[nodiscard]] PlayerReview player(tempo::core::Color color) const;

private:
    /// The move that leads to this position, once both of its positions are known.
    [[nodiscard]] std::optional<MoveToRate> played(int ply) const;
    void rate(int ply);

    std::vector<tempo::core::Board> boards_;
    std::vector<tempo::core::Move> moves_;
    std::vector<std::optional<ReviewedPosition>> positions_;
    std::vector<MoveRating> ratings_;
};

}  // namespace tempo::gui
