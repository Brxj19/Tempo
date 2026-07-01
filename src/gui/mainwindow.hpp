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
class QFrame;
class QSettings;
class QThread;
class QAction;
class QMenu;
class QTextEdit;

namespace tempo::gui {

class AnalysisWorker;
class BoardWidget;
class ClockPanel;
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

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createDocks();
    void createWorkers();
    void restoreWindowState();
    void saveWindowState();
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
    void updateBoardPlayerCards(const tempo::core::Board& board);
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

    QThread* gameThread_ = nullptr;
    GameWorker* gameWorker_ = nullptr;
    QThread* tournamentThread_ = nullptr;
    TournamentWorker* tournamentWorker_ = nullptr;
    QThread* analysisThread_ = nullptr;
    AnalysisWorker* analysisWorker_ = nullptr;

    QWidget* boardShell_ = nullptr;
    QFrame* topPlayerCard_ = nullptr;
    QLabel* topPlayerNameLabel_ = nullptr;
    QLabel* topPlayerMaterialLabel_ = nullptr;
    QFrame* bottomPlayerCard_ = nullptr;
    QLabel* bottomPlayerNameLabel_ = nullptr;
    QLabel* bottomPlayerMaterialLabel_ = nullptr;
    BoardWidget* boardWidget_ = nullptr;
    MoveListPanel* moveListPanel_ = nullptr;
    ClockPanel* clockPanel_ = nullptr;
    EngineOutputPanel* engineOutputPanel_ = nullptr;
    TournamentPanel* tournamentPanel_ = nullptr;
    QTextEdit* transcriptPanel_ = nullptr;
    QLabel* modeLabel_ = nullptr;
    QLabel* stateLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;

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
