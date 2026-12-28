#pragma once

#include <optional>
#include <vector>

#include <QList>
#include <QWidget>

#include "gui/game_review.hpp"
#include "match/game.hpp"
#include "pgn/opening_names.hpp"

class QAction;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QTableWidget;

namespace tempo::gui {

class EvalGraph;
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
    void setMoves(const std::vector<tempo::match::MoveRecord>& moves);
    /// The name of the shown position's opening, above the moves.
    void setOpening(const std::optional<tempo::pgn::OpeningName>& opening);
    void setCurrentPly(int ply);
    /// The question about a mistake in place of the moves, or nothing to show the moves again.
    void setPractice(const Practice* practice);
    [[nodiscard]] PracticeCard* practiceCard() const;
    /// An empty review takes the marks away. `offer` shows the button that asks for one.
    void setReview(const GameReview& review, bool running, bool offer);

signals:
    void plySelected(int ply);
    void newGameRequested();
    void reviewRequested();
    void reviewStopped();
    void practiceRequested(tempo::core::Color side);

protected:
    void changeEvent(QEvent* event) override;

private:
    /// A line of the table: two moves, or the note about one.
    struct Row {
        int ply = 0;
        bool note = false;
    };
    void updateRows();
    void fillRow(int index);
    void updateReviewWidgets(bool running, bool offer);
    void updateEmptyState(bool empty);
    [[nodiscard]] QString playerSummary(tempo::core::Color color) const;

    std::vector<QString> sans_;
    std::vector<Row> rows_;
    GameReview review_;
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
    QTableWidget* table_ = nullptr;
    QHBoxLayout* navigationLayout_ = nullptr;
};

}  // namespace tempo::gui
