#pragma once

#include <optional>
#include <vector>

#include <QMainWindow>

#include "core/board.hpp"
#include "gui/settings.hpp"
#include "match/game.hpp"

class QLabel;
class QSettings;
class QTimer;
class QAction;

namespace tempo::gui {

class BoardWidget;
class MoveListPanel;
class ClockPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createDocks();
    void connectGameSignals();
    void restoreWindowState();
    void saveWindowState();
    void applyPreferences();
    void startNewGame(const tempo::match::StartPosition& startPosition, const tempo::match::TimeControl& timeControl);
    void refreshView();
    void rebuildHistory();
    void navigateToPly(int ply);
    void updateStatus(const QString& lastError = {});
    void exportPgn();
    void copyEpd();
    [[nodiscard]] tempo::core::Board displayedBoard() const;

    QSettings* settings_ = nullptr;
    GuiPreferences preferences_;
    tempo::match::Game game_;
    std::vector<tempo::core::Board> history_;
    int currentPly_ = 0;

    BoardWidget* boardWidget_ = nullptr;
    MoveListPanel* moveListPanel_ = nullptr;
    ClockPanel* clockPanel_ = nullptr;
    QTimer* clockTimer_ = nullptr;
    QLabel* modeLabel_ = nullptr;
    QLabel* stateLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;

    QAction* newGameAction_ = nullptr;
    QAction* exportPgnAction_ = nullptr;
    QAction* copyFenAction_ = nullptr;
    QAction* copyEpdAction_ = nullptr;
    QAction* positionEditorAction_ = nullptr;
    QAction* preferencesAction_ = nullptr;
    QAction* flipBoardAction_ = nullptr;
    QAction* firstMoveAction_ = nullptr;
    QAction* previousMoveAction_ = nullptr;
    QAction* nextMoveAction_ = nullptr;
    QAction* lastMoveAction_ = nullptr;
};

}  // namespace tempo::gui
