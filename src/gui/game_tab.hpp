#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include <QString>

#include "core/board.hpp"
#include "gui/game_review.hpp"
#include "gui/panels/review_panel.hpp"
#include "gui/practice.hpp"
#include "gui/types.hpp"
#include "pgn/game_tree.hpp"
#include "pgn/pgn.hpp"

class QTextDocument;
class QThread;

namespace tempo::gui {

class GameWorker;
class ReviewWorker;

/// How a game that was played in Tempo is written down, until the user changes it.
inline constexpr const char* kDefaultEvent = "Casual Game";
inline constexpr const char* kDefaultSite = "Tempo";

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
    /// The day on which the game started, as in a PGN file.
    std::string date;
    /// What the user changed about the game, such as its event or date.
    std::vector<tempo::pgn::TagPair> editedTags;
    /// The game in the database, if it is there. Later changes are saved to it.
    std::optional<std::int64_t> databaseId;
    bool unsaved = false;
    /// What the user drew in this game, by the number of moves and the position after them.
    std::map<std::pair<int, std::uint64_t>, std::vector<tempo::pgn::Drawing>> drawings;
    bool boardFlipped = false;
    /// The user switched the engine off, so it doesn't start by itself any more.
    bool analysisDeclined = false;

    GameReview review;
    quint64 reviewId = 0;
    bool reviewRunning = false;
    /// Moves outside the game that the review still has to look at.
    int variationsToReview = 0;
    int variationsReviewed = 0;
    /// What an engine said about positions that no review covers: variations, and moves seen with the analysis on.
    struct Evaluation {
        std::uint64_t zobrist = 0;
        ReviewedPosition position;
        MoveRating rating = MoveRating::None;
    };
    std::map<int, Evaluation> evaluations;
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
    /// The mark that the user gave this move, or none.
    [[nodiscard]] MoveRating markAt(int marked) const;
    void setMark(int marked, MoveRating mark);
    /// "Event", "Date" and so on, as they are written to a PGN file. Empty when nobody knows.
    [[nodiscard]] QString tag(const char* name) const;
    void setTag(const char* name, const QString& value);
    void setEvaluation(int evaluated, const ReviewedPosition& position);
    [[nodiscard]] const ReviewedPosition* evaluationAt(int evaluated) const;
    /// The engine's rating of the move that leads to this position.
    [[nodiscard]] MoveRating ratingAt(int rated) const;
    /// The mark that the user gave this move, or else the engine's rating.
    [[nodiscard]] MoveRating shownRatingAt(int rated) const;
    /// The ratings that don't come from the review of the game.
    [[nodiscard]] std::map<int, MoveRating> ratings() const;
    [[nodiscard]] ReviewProgress reviewProgress() const;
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
