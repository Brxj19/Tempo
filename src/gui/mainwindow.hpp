#pragma once

#include <optional>
#include <vector>

#include <QMainWindow>

#include "core/board.hpp"
#include "engine/option.hpp"
#include "gui/settings.hpp"
#include "gui/sound_player.hpp"
#include "gui/types.hpp"

class QLabel;
class QDockWidget;
class QSettings;
class QThread;
class QAction;
class QMenu;
class QTextEdit;

namespace tempo::gui {

class AnalysisWorker;
class BoardStage;
class BoardWidget;
class EngineOutputPanel;
class GameWorker;
class MoveListPanel;
class TournamentPanel;
class TournamentWorker;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void updateIcons();
    void createDocks();
    void createWorkers();
    void restoreWindowState();
    void saveWindowState();
    /// Gives the side panels the width that the board can't use.
    void fitSidePanels();
    void resetSidePanels();
    void applyPreferences();
    void showShortcutsOverlay();
    void loadEngineRegistry();
    void saveEngineRegistry();
    void launchNewGameDialog();
    void launchNewTournamentDialog();
    void startGame(const tempo::gui::GameStartRequest& request);
    void enterIdleBoardDemo(const tempo::core::Board& board);
    void applyDemoMove(const tempo::core::Move& move);
    void applyOptimisticManagedMove(const tempo::core::Move& move);
    void resignCurrentSide();
    void startAnalysis();
    void stopAnalysis();
    void pushAnalysisPosition();
    void handleGameState(const tempo::gui::GameStateUpdate& update);
    void handleTournamentSnapshot(const tempo::tournament::TournamentSnapshot& snapshot);
    void showCompletedTournamentGame(int index);
    void appendEngineTranscript(const QString& line);
    void refreshView();
    void updatePlayerStrips(const tempo::core::Board& board);
    void rebuildHistory();
    void navigateToPly(int ply);
    void updateStatus(const QString& lastError = {});
    void exportPgn();
    void copyEpd();
    [[nodiscard]] tempo::core::Board displayedBoard() const;
    [[nodiscard]] std::vector<tempo::core::Move> displayedHistory() const;
    [[nodiscard]] bool currentGameHasSingleHuman(tempo::core::Color* humanSide = nullptr) const;
    [[nodiscard]] bool currentGameIsHotseat() const;
    [[nodiscard]] bool latestPlySelected() const;

    QSettings* settings_ = nullptr;
    GuiPreferences preferences_;
    std::vector<tempo::engine::EngineDefinition> engines_;
    tempo::gui::GameStartRequest currentRequest_{};
    tempo::gui::GameStateUpdate latestGameState_{};
    tempo::tournament::TournamentSnapshot latestTournamentSnapshot_{};
    std::vector<tempo::core::Board> history_;
    int currentPly_ = 0;
    int selectedTournamentGameIndex_ = -1;
    bool analysisActive_ = false;
    bool currentBoardFlipped_ = false;
    bool tournamentMode_ = false;
    bool managedGameActive_ = false;
    bool suppressNextBoardAnimation_ = false;
    int lastObservedMoveCount_ = 0;
    bool whiteLowTimeAlerted_ = false;
    bool blackLowTimeAlerted_ = false;
    bool gameEndPromptShown_ = false;
    bool resetSidePanelsOnShow_ = false;
    /// The user dragged the edge between the board and the panels, so their width stays as it is.
    bool sideWidthChosen_ = false;
    int fittedSideWidth_ = 0;
    QSize fittedWindowSize_;
    QByteArray defaultLayout_;

    QThread* gameThread_ = nullptr;
    GameWorker* gameWorker_ = nullptr;
    QThread* tournamentThread_ = nullptr;
    TournamentWorker* tournamentWorker_ = nullptr;
    QThread* analysisThread_ = nullptr;
    AnalysisWorker* analysisWorker_ = nullptr;

    BoardStage* boardStage_ = nullptr;
    BoardWidget* boardWidget_ = nullptr;
    MoveListPanel* moveListPanel_ = nullptr;
    EngineOutputPanel* engineOutputPanel_ = nullptr;
    TournamentPanel* tournamentPanel_ = nullptr;
    QDockWidget* moveDock_ = nullptr;
    QDockWidget* tournamentDock_ = nullptr;
    QTextEdit* transcriptPanel_ = nullptr;
    QLabel* modeLabel_ = nullptr;
    QLabel* stateLabel_ = nullptr;

    QAction* newGameAction_ = nullptr;
    QAction* newTournamentAction_ = nullptr;
    QAction* stopTournamentAction_ = nullptr;
    QAction* exportPgnAction_ = nullptr;
    QAction* copyFenAction_ = nullptr;
    QAction* copyEpdAction_ = nullptr;
    QAction* positionEditorAction_ = nullptr;
    QAction* preferencesAction_ = nullptr;
    QAction* engineManagerAction_ = nullptr;
    QAction* startAnalysisAction_ = nullptr;
    QAction* stopAnalysisAction_ = nullptr;
    QAction* resignAction_ = nullptr;
    QAction* flipBoardAction_ = nullptr;
    QAction* resetLayoutAction_ = nullptr;
    QAction* shortcutsAction_ = nullptr;
    QAction* firstMoveAction_ = nullptr;
    QAction* previousMoveAction_ = nullptr;
    QAction* nextMoveAction_ = nullptr;
    QAction* lastMoveAction_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    SoundPlayer soundPlayer_;
};

}  // namespace tempo::gui
