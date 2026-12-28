#pragma once

#include <QList>
#include <QWidget>

#include "pgn/game_tree.hpp"

class QAction;
class QFrame;
class QHBoxLayout;
class QStackedWidget;
class QTabBar;
class QVBoxLayout;

namespace tempo::gui {

class EngineOutputPanel;
class MoveListPanel;
class NotesPanel;
class OpeningLabel;
class OpeningsPanel;
class ReviewPanel;

/// Everything beside the board: the opening, the tabs for exploring a game and the buttons that step through it.
/// While a game runs there are no tabs, only its moves with the thoughts of the engines below.
class AnalysisPanel : public QWidget {
    Q_OBJECT

public:
    enum class Tab { Analysis, Review, Openings, Notes };

    explicit AnalysisPanel(QWidget* parent = nullptr);

    [[nodiscard]] EngineOutputPanel* engine() const;
    [[nodiscard]] MoveListPanel* moves() const;
    [[nodiscard]] ReviewPanel* review() const;
    [[nodiscard]] OpeningsPanel* openings() const;
    [[nodiscard]] NotesPanel* notes() const;

    void setNavigationActions(const QList<QAction*>& actions);
    /// `node` is the shown position.
    void setGame(const tempo::pgn::GameTree& game, int node);
    /// A game is played now, so nothing here helps the players.
    void setPlaying(bool playing);
    [[nodiscard]] bool isPlaying() const;
    void showTab(Tab tab);
    [[nodiscard]] Tab currentTab() const;

signals:
    void tabChanged();

private:
    void arrangeGamePage();

    bool playing_ = false;
    OpeningLabel* opening_ = nullptr;
    QTabBar* tabs_ = nullptr;
    QFrame* tabsLine_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QVBoxLayout* gameLayout_ = nullptr;
    EngineOutputPanel* engine_ = nullptr;
    MoveListPanel* moves_ = nullptr;
    ReviewPanel* review_ = nullptr;
    OpeningsPanel* openings_ = nullptr;
    NotesPanel* notes_ = nullptr;
    QHBoxLayout* navigation_ = nullptr;
};

}  // namespace tempo::gui
