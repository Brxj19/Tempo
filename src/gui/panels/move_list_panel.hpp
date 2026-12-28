#pragma once

#include <map>

#include <QList>
#include <QWidget>

#include "gui/game_review.hpp"
#include "pgn/game_tree.hpp"

class QAction;
class QHBoxLayout;
class QLabel;
class QPushButton;

namespace tempo::gui {

class EvalGraph;
class MoveText;
class OpeningLabel;
class Practice;
class PracticeCard;

/// The moves of the game. After a review it also has their scores, a note under each bad move, a graph
/// and how well both sides played.
class MoveListPanel : public QWidget {
    Q_OBJECT

public:
    explicit MoveListPanel(QWidget* parent = nullptr);

    /// The buttons under the list that step through the game.
    void setNavigationActions(const QList<QAction*>& actions);
    /// `node` is the shown position. A review marks the bad moves; an empty one has no marks.
    /// `offer` shows the button that asks for a review.
    void setGame(const tempo::pgn::GameTree& game, int node, const GameReview& review, bool running, bool offer);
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
    void practiceRequested(tempo::core::Color side);

protected:
    void changeEvent(QEvent* event) override;

private:
    void updateReviewWidgets(bool running, bool offer);
    void updateEmptyState(bool empty);
    [[nodiscard]] QString playerSummary(tempo::core::Color color) const;

    void showMenu(int node, const QPoint& position);

    GameReview review_;
    /// The first move of each variation by its moves, for the menu.
    std::map<int, int> variationStarts_;
    bool changeable_ = false;
    QWidget* reviewWidget_ = nullptr;
    EvalGraph* graph_ = nullptr;
    PracticeCard* practiceCard_ = nullptr;
    QPushButton* whitePractice_ = nullptr;
    QPushButton* blackPractice_ = nullptr;
    QLabel* whiteSummary_ = nullptr;
    QLabel* blackSummary_ = nullptr;
    QPushButton* reviewButton_ = nullptr;
    QWidget* progressWidget_ = nullptr;
    QLabel* progressLabel_ = nullptr;

    QLabel* emptyLabel_ = nullptr;
    QPushButton* emptyActionButton_ = nullptr;
    OpeningLabel* openingLabel_ = nullptr;
    MoveText* moveText_ = nullptr;
    QHBoxLayout* navigationLayout_ = nullptr;
};

}  // namespace tempo::gui
