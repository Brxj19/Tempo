#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "gui/game_review.hpp"
#include "gui/practice.hpp"
#include "gui/types.hpp"
#include "pgn/game_tree.hpp"
#include "pgn/pgn.hpp"

class QTextDocument;
class QThread;

namespace tempo::gui {

class GameWorker;
class ReviewWorker;

/// Everything that belongs to one game of the window. The window shows one tab at a time, and the games of
/// the others go on: each one has its own worker with its own engines and clocks.
struct GameTab {
    int id = 0;
    GameStartRequest request{};
    GameStateUpdate state{};
    /// The game of the state with everything that was tried in it. syncTree() brings it up to date.
    tempo::pgn::GameTree tree;
    /// The position of the tree that is shown.
    int node = tempo::pgn::GameTree::kStart;
    int knownMoveCount = 0;
    /// A game with a worker. Else the board can be used freely.
    bool managed = false;
    /// From the worker, 0 before the first game.
    quint64 gameId = 0;
    std::optional<tempo::pgn::ImportedGame> importedGame;
    /// What the user drew in this game, by the number of moves and the position after them.
    std::map<std::pair<int, std::uint64_t>, std::vector<tempo::pgn::Drawing>> drawings;
    bool boardFlipped = false;
    /// The user switched the engine off, so it doesn't start by itself any more.
    bool analysisDeclined = false;

    GameReview review;
    quint64 reviewId = 0;
    bool reviewRunning = false;
    std::optional<Practice> practice;
    bool flippedBeforePractice = false;

    bool whiteLowTimeAlerted = false;
    bool blackLowTimeAlerted = false;
    /// The game ended while another tab was shown.
    bool endUnseen = false;

    /// The newest line of each variation of the engines that play here.
    std::vector<EngineOutputLine> engineLines;
    /// Owned by the window, like the threads. A thread is started when the tab first needs it.
    QTextDocument* transcript = nullptr;
    QThread* gameThread = nullptr;
    GameWorker* gameWorker = nullptr;
    QThread* reviewThread = nullptr;
    ReviewWorker* reviewWorker = nullptr;

    void syncTree();
    /// The last position of the game is shown.
    [[nodiscard]] bool atGameEnd() const;
    /// The moves are a record of a game that was played, so new ones are variations of it.
    [[nodiscard]] bool isRecord() const;
    [[nodiscard]] bool isRunning() const;
    /// The side of the person who plays against an engine.
    [[nodiscard]] std::optional<tempo::core::Color> humanSide() const;
    [[nodiscard]] bool isHotseat() const;
    /// A running game against an engine that waits for the person.
    [[nodiscard]] bool isYourTurn() const;
    /// Nothing would be lost if another game took its place.
    [[nodiscard]] bool isUntouched() const;
    /// "vs TOTO", "Anna - Ben" or "Free board", with the result of a finished game.
    [[nodiscard]] QString title() const;
};

}  // namespace tempo::gui
