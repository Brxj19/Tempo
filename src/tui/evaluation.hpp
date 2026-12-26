// Scores as people read them, playing levels and the marks of a game review.
#pragma once

#include <string>
#include <vector>

#include "engine/engine.hpp"
#include "tui/game_record.hpp"

namespace tempo::tui {

// How good a position is, always seen from White's side
struct Score {
    bool known = false;
    bool mate = false;
    int value = 0;  // hundredths of a pawn, or moves until checkmate (negative: Black mates)

    [[nodiscard]] std::string text() const;    // "+0.35", "-1.20", "M3", "-M3"
    [[nodiscard]] int centipawns() const;      // clamped to +-1000, so that lost positions compare sensibly
    [[nodiscard]] double whiteShare() const;   // 0 = Black wins, 0.5 = equal, 1 = White wins
};

// Engines report scores from the side to move
[[nodiscard]] Score scoreFromEngine(const tempo::engine::SearchScore& score, tempo::core::Color sideToMove);

// The score of a finished position. Not known while the game goes on.
[[nodiscard]] Score scoreOfEnding(const GameRecord& game, int ply);

struct Level {
    const char* name;
    int depth;
    int moveTimeMs;  // used when depth is 0

    [[nodiscard]] tempo::engine::SearchLimits limits() const;
};
extern const std::vector<Level> kLevels;
constexpr int kDefaultLevel = 4;  // index, shown to people as 5

// How much worse a move made the game: "", "?!", "?" or "??"
[[nodiscard]] std::string moveMark(const Score& before, const Score& after, bool whiteMoved, bool bestMove);

}  // namespace tempo::tui
