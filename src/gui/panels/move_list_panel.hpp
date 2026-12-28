#pragma once

#include <map>

#include <QWidget>

#include "gui/game_review.hpp"
#include "gui/panels/review_panel.hpp"
#include "pgn/game_tree.hpp"

class QFrame;
class QLabel;
class QPushButton;

namespace tempo::gui {

class EvalGraph;
class MoveText;
class Practice;
class PracticeCard;

/// The moves of the game with their ratings, a note under each bad move and a graph after a review.
class MoveListPanel : public QWidget {
    Q_OBJECT

public:
    explicit MoveListPanel(QWidget* parent = nullptr);

    /// `node` is the shown position. A review marks the moves of the game; an empty one has no marks.
    /// `ratings` are those of other moves, by the position after them. The user's own marks go before both.
    /// `offer` shows the button that asks for a review.
    void setGame(const tempo::pgn::GameTree& game, int node, const GameReview& review, const ReviewProgress& progress,
        bool offer, const std::map<int, MoveRating>& ratings = {});
    /// Whether a variation can take the place of the game.
    void setGameChangeable(bool changeable);
    /// The question about a mistake in place of the moves, or nothing to show the moves again.
    void setPractice(const Practice* practice);
    [[nodiscard]] PracticeCard* practiceCard() const;

signals:
    /// A position of the game, by its number of moves.
    void plySelected(int ply);
    void nodeSelected(int node);
    void backToGameRequested();
    /// Take this move away with everything after it.
    void removalRequested(int node);
    /// Make the line through this move the game.
    void promotionRequested(int node);
    void newGameRequested();
    void reviewRequested();
    void reviewStopped();

private:
    void showMenu(int node, const QPoint& position);

    /// The first move of each variation by its moves, for the menu.
    std::map<int, int> variationStarts_;
    bool changeable_ = false;
    EvalGraph* graph_ = nullptr;
    PracticeCard* practiceCard_ = nullptr;
    ReviewStarter* starter_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    QPushButton* emptyActionButton_ = nullptr;
    QFrame* card_ = nullptr;
    MoveText* moveText_ = nullptr;
};

}  // namespace tempo::gui
