#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "engine/engine.hpp"

namespace tempo::gui {

enum class MoveVerdict : std::uint8_t {
    Fine,
    Inaccuracy,
    Mistake,
    Blunder
};

/// What the engine says about one position of a game.
struct ReviewedPosition {
    tempo::engine::SearchScore scoreForWhite;
    /// Empty when the game ended here.
    std::vector<tempo::core::Move> bestLine;
};

/// How one side played.
struct PlayerReview {
    int inaccuracies = 0;
    int mistakes = 0;
    int blunders = 0;
    /// From 0 to 100. Not there for a side that has not moved.
    std::optional<double> accuracy;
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

    /// The verdict on the move that leads to this position. It looks at the winning chances that the
    /// move gave away, because a pawn matters in an equal game and hardly when one side wins anyway.
    [[nodiscard]] MoveVerdict verdict(int ply) const;
    /// "Mistake. Nd3 was best.", or nothing for a fine move.
    [[nodiscard]] QString note(int ply) const;
    /// The better line that belongs to the note.
    [[nodiscard]] QString betterLine(int ply) const;
    [[nodiscard]] PlayerReview player(tempo::core::Color color) const;

private:
    /// Winning chances that the move cost its player, from 0 to 1.
    [[nodiscard]] std::optional<double> lostChances(int ply) const;

    std::vector<tempo::core::Board> boards_;
    std::vector<tempo::core::Move> moves_;
    std::vector<std::optional<ReviewedPosition>> positions_;
};

/// The verdict on a move that changed the score from the first to the second.
[[nodiscard]] MoveVerdict verdictFor(
    const tempo::engine::SearchScore& before,
    const tempo::engine::SearchScore& after,
    tempo::core::Color mover);

/// "?!", "?" or "??".
[[nodiscard]] QString verdictMark(MoveVerdict verdict);

}  // namespace tempo::gui
