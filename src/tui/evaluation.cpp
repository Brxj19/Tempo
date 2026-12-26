#include "tui/evaluation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace tempo::tui {
namespace {

// So far beyond any normal score that it is always shown as winning
constexpr int kCheckmateOnBoard = 10000;

}  // namespace

const std::vector<Level> kLevels = {
    {"1  thinks 1 move ahead", 1, 0},
    {"2  thinks 2 moves ahead", 2, 0},
    {"3  thinks 4 moves ahead", 4, 0},
    {"4  thinks 6 moves ahead", 6, 0},
    {"5  thinks for 0.5 seconds", 0, 500},
    {"6  thinks for 2 seconds", 0, 2000},
    {"7  thinks for 5 seconds", 0, 5000},
};

tempo::engine::SearchLimits Level::limits() const {
    tempo::engine::SearchLimits limits;
    if (depth > 0) {
        limits.depth = depth;
    } else {
        limits.moveTimeMs = moveTimeMs;
    }
    return limits;
}

std::string Score::text() const {
    if (!known) {
        return "-";
    }
    if (!mate && std::abs(value) >= kCheckmateOnBoard) {
        return value > 0 ? "1-0" : "0-1";
    }
    char buffer[32];
    if (mate) {
        std::snprintf(buffer, sizeof(buffer), "%sM%d", value < 0 ? "-" : "", std::abs(value));
    } else {
        std::snprintf(buffer, sizeof(buffer), "%+.2f", value / 100.0);
    }
    return buffer;
}

int Score::centipawns() const {
    if (mate) {
        return value < 0 ? -1000 : 1000;
    }
    return std::clamp(value, -1000, 1000);
}

double Score::whiteShare() const {
    if (!known) {
        return 0.5;
    }
    if (mate) {
        return value < 0 ? 0.0 : 1.0;
    }
    return 1.0 / (1.0 + std::exp(-value / 250.0));
}

Score scoreFromEngine(const tempo::engine::SearchScore& score, tempo::core::Color sideToMove) {
    Score result;
    result.known = true;
    result.mate = score.kind == tempo::engine::SearchScoreKind::Mate;
    // engines may send anything, and negating the smallest number would overflow
    const int value = std::clamp(score.value, -1000000, 1000000);
    result.value = sideToMove == tempo::core::Color::White ? value : -value;
    return result;
}

Score scoreOfEnding(const GameRecord& game, int ply) {
    Score score;
    switch (game.at(ply).result()) {
    case tempo::core::GameResult::Ongoing:
        return score;  // resigning ends a game but says nothing about the position
    case tempo::core::GameResult::WhiteWinsCheckmate:
        score.value = kCheckmateOnBoard;
        break;
    case tempo::core::GameResult::BlackWinsCheckmate:
        score.value = -kCheckmateOnBoard;
        break;
    default:
        break;
    }
    score.known = true;
    return score;
}

std::string moveMark(const Score& before, const Score& after, bool whiteMoved, bool bestMove) {
    if (bestMove || !before.known || !after.known) {
        return "";
    }
    const int change = after.centipawns() - before.centipawns();
    const int loss = whiteMoved ? -change : change;
    return loss >= 300 ? "??" : loss >= 100 ? "?" : loss >= 50 ? "?!" : "";
}

}  // namespace tempo::tui
