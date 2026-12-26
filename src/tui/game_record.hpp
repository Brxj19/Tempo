// A game that can be walked through, on top of the rules in tempo_core.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/board.hpp"
#include "core/expected.hpp"
#include "core/move.hpp"

namespace tempo::tui {

// Accepts what people type: "Nf3", "nf3", "exd5", "ed5", "0-0", "e8=Q", "e8q", "g1f3" ...
[[nodiscard]] std::optional<tempo::core::Move> parseTypedMove(
    const tempo::core::Board& board, std::string_view text);

// Moves in SAN; stops at the first one that is not legal
[[nodiscard]] std::string lineToSan(
    tempo::core::Board board, const std::vector<tempo::core::Move>& moves, std::size_t limit);

class GameRecord {
public:
    GameRecord();
    explicit GameRecord(tempo::core::Board start);

    std::string white = "White";
    std::string black = "Black";
    std::string resultOverride;  // "1-0", "0-1" or "1/2-1/2" after resigning, or from a file

    [[nodiscard]] int length() const { return static_cast<int>(moves_.size()); }
    [[nodiscard]] const tempo::core::Board& at(int ply) const { return *boards_[static_cast<std::size_t>(ply)]; }
    [[nodiscard]] const tempo::core::Board& last() const { return *boards_.back(); }
    [[nodiscard]] const tempo::core::Move& move(int ply) const { return moves_[static_cast<std::size_t>(ply)]; }
    [[nodiscard]] const std::string& san(int ply) const { return sans_[static_cast<std::size_t>(ply)]; }
    [[nodiscard]] std::vector<tempo::core::Move> movesUntil(int ply) const;

    void play(const tempo::core::Move& move);  // the move has to be legal
    void truncate(int length);

    // Why the game is over at this ply ("White wins by checkmate"), empty while it goes on
    [[nodiscard]] std::string ending(int ply) const;
    [[nodiscard]] std::string result() const;  // PGN result, "*" for an unfinished game

    [[nodiscard]] std::string toPgn() const;
    // The first game of a file, without its variations and comments
    [[nodiscard]] static tempo::core::Expected<GameRecord, std::string> fromPgn(std::string_view text);

private:
    // A board carries its whole history, so copies of a game share them
    std::vector<std::shared_ptr<const tempo::core::Board>> boards_;
    std::vector<tempo::core::Move> moves_;
    std::vector<std::string> sans_;
};

}  // namespace tempo::tui
