#pragma once

#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QHash>
#include <QMainWindow>
#include <QTimer>

#include "core/board.hpp"
#include "db/game_database.hpp"
#include "engine/option.hpp"
#include "gui/dialogs/game_details_dialog.hpp"
#include "gui/game_tab.hpp"
#include "gui/settings.hpp"
#include "gui/sound_player.hpp"
#include "gui/types.hpp"
#include "pgn/pgn.hpp"

class QLabel;
class QDockWidget;
class QSettings;
class QThread;
class QToolBar;
class QTimer;
class QAction;
class QMenu;
class QTextEdit;

namespace tempo::gui {

class AnalysisPanel;
class AnalysisWorker;
class BoardStage;
class BoardWidget;
class DatabaseDialog;
class EngineOutputPanel;
class GameTabBar;
class GameWorker;
class MoveListPanel;
class ReviewWorker;
class TournamentPanel;
class TournamentWorker;

/// The result of a position that ends the game by the rules.
[[nodiscard]] tempo::match::GameResult mapBoardResult(tempo::core::GameResult result);
/// The result of a PGN file, such as "1-0".
[[nodiscard]] tempo::match::GameResult resultFromToken(const std::string& token);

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
    void fitToolBar();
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
    GameTab& addTab();
    /// Nothing when the tab was closed.
    [[nodiscard]] GameTab* findTab(int id) const;
    /// Shows a new tab, unless nothing happened yet in the shown one.
    void openTabForNewGame();
    void openFreeBoard();
    void showTab(GameTab& tab);
    void showNeighbourTab(int step);
    /// Asks first when a game runs there. The last tab turns into a free board.
    void closeTab(int id);
    void refreshTabBar();
    /// The workers of a tab, started when they are first needed.
    GameWorker& gameWorkerOf(GameTab& tab);
    ReviewWorker& reviewWorkerOf(GameTab& tab);
    static void stopWorkers(GameTab& tab);
    [[nodiscard]] int runningGames() const;
    /// Ends the game, the tournament or the analysis that runs in the shown tab.
    void emptyTab();
    void turnBoard(bool flipped);
    void startGame(const tempo::gui::GameStartRequest& request);
    void enterIdleBoardDemo(const tempo::core::Board& board);
    void applyDemoMove(const tempo::core::Move& move);
    void applyOptimisticManagedMove(const tempo::core::Move& move);
    void resignCurrentSide();
    void stopGame();
    void takeBack();
    void showGameEnd(int tabId);
    [[nodiscard]] bool gameIsRunning() const;
    [[nodiscard]] bool confirm(const QString& title, const QString& question, const QString& action);
    [[nodiscard]] QStringList engineNames() const;
    void startAnalysis();
    void stopAnalysis();
    void changeAnalysis(int engine, int lines);
    /// Analyses the shown position, or what the other side threatens in it.
    void pushAnalysisPosition(bool threat = false);
    /// Lets an engine check every move of the shown game.
    void startReview();
    /// Ends the review and takes its marks away.
    void stopReview();
    void clearReview(GameTab& tab);
    void addReviewedPosition(GameTab& tab, int ply, const tempo::gui::ReviewedPosition& position);
    void addReviewedVariation(GameTab& tab, int node, const tempo::gui::ReviewedPosition& position);
    /// Goes on when the last position of a review is done.
    void checkReviewEnd(GameTab& tab);
    /// Rates the shown move with what the analysis finds.
    void rememberEvaluation(const EngineOutputLine& line);
    /// A review belongs to its moves. When they change, it goes.
    void dropOutdatedReview();
    void refreshReview();
    /// True when the game is over on this board, so that the evaluation bar shows the result.
    bool showEnding(const tempo::core::Board& board);
    [[nodiscard]] const tempo::engine::EngineDefinition& reviewEngine() const;
    /// Asks for better moves in the place of the mistakes of one side.
    void startPractice(tempo::core::Color side);
    void showPractice();
    void endPractice(GameTab& tab);
    void tryPracticeMove(const tempo::core::Move& move);
    void refreshPractice();
    void handleGameState(GameTab& tab, const tempo::gui::GameStateUpdate& update);
    void handleTournamentSnapshot(quint64 tournamentId, const tempo::tournament::TournamentSnapshot& snapshot);
    void handleLiveTournamentGame(quint64 tournamentId, const tempo::tournament::LiveGame& game);
    void showCompletedTournamentGame(int index);
    void followTournamentGame(int gameId);
    void showLiveTournamentGame();
    void leaveTournament();
    [[nodiscard]] bool tournamentShown() const;
    [[nodiscard]] bool tournamentRuns() const;
    void refreshTournamentView();
    void showTournamentPlayers(const tempo::tournament::GameSpec& spec);
    void appendEngineTranscript(GameTab& tab, const QString& line);
    void refreshView();
    void updatePlayerStrips(const tempo::core::Board& board);
    void updateClocks();
    /// Goes to a position of the game or of a variation.
    void showNode(int node);
    /// New moves at the shown position are variations, and the game stays as it is.
    [[nodiscard]] bool canExplore() const;
    void explore(const tempo::core::Move& move);
    void removeVariation(int node);
    void makeMainLine(int node);
    void updateStatus(const QString& message = {});
    void showError(const QString& message);
    void openPgn();
    void showImportedGame(const tempo::pgn::ImportedGame& game);
    void exportPgn();
    /// The game with everything that was tried, written and drawn in it.
    [[nodiscard]] tempo::pgn::ImportedGame gameOf(const GameTab& tab) const;
    void rememberDrawings();
    [[nodiscard]] static std::vector<tempo::pgn::Drawing> drawingsAt(const GameTab& tab, int node);
    [[nodiscard]] bool canWriteNotes() const;
    void writeNote(int node, const QString& words);
    /// Gives the shown move this mark, or takes it away when the move has it.
    void toggleMark(MoveRating mark);
    void editGameDetails();
    [[nodiscard]] GameDetails gameDetails() const;
    void refreshNotes();
    void createOpeningScores();
    /// The moves from the shown position, when their tab is open.
    void refreshOpenings();
    /// Lets an engine look at the moves of the list, one after the other.
    void scoreOpenings();
    void openDatabase();
    /// Saves a game that was played here, or the changes to a game that is in the database.
    void storeGame(GameTab& tab);
    /// Saves the changes to a game of the database a moment later, together with the ones that follow.
    void noteChange(GameTab& tab);
    void storeChanges();
    void saveToDatabase();
    void showDatabase(const std::optional<tempo::core::Board>& position = {});
    void openStoredGame(qint64 id);
    void importPgnFiles();
    void copyEpd();
    [[nodiscard]] tempo::core::Board displayedBoard() const;
    [[nodiscard]] std::vector<tempo::core::Move> displayedHistory() const;

    std::unique_ptr<QSettings> settings_;
    /// Not open when its file can't be used. Then games are only kept in their tabs.
    std::unique_ptr<tempo::db::GameDatabase> database_;
    /// What the list of openings shows, so that it is only read again when something changed.
    QString openingState_;
    /// The positions after its moves, in the same order.
    std::vector<std::uint64_t> openingKeys_;
    /// Scores that one engine gave these positions.
    QHash<quint64, tempo::engine::SearchScore> openingScores_;
    QString openingEngine_;
    QThread* openingThread_ = nullptr;
    ReviewWorker* openingWorker_ = nullptr;
    quint64 openingSearchId_ = 0;
    QTimer openingTimer_;
    QTimer* saveTimer_ = nullptr;
    DatabaseDialog* databaseDialog_ = nullptr;
    GuiPreferences preferences_;
    std::vector<tempo::engine::EngineDefinition> engines_;
    std::vector<std::unique_ptr<GameTab>> tabs_;
    /// The tab that is shown.
    GameTab* tab_ = nullptr;
    /// The tab with the tournament, if there is one.
    GameTab* tournamentTab_ = nullptr;
    int lastTabId_ = 0;
    tempo::tournament::TournamentSnapshot latestTournamentSnapshot_{};
    int selectedTournamentGameIndex_ = -1;
    /// The newest positions of the games that run, by game number.
    std::map<int, tempo::tournament::LiveGame> liveTournamentGames_;
    int followedGameId_ = -1;
    quint64 tournamentId_ = 0;
    quint64 analysisSearchId_ = 0;
    bool analysisActive_ = false;
    /// The position that the analysis looks at, and what it found there.
    int analysedNode_ = 0;
    ReviewedPosition newestEvaluation_;
    bool threatShown_ = false;
    bool resetSidePanelsOnShow_ = false;
    /// The user dragged the edge between the board and the panels, so their width stays as it is.
    bool sideWidthChosen_ = false;
    int fittedSideWidth_ = 0;
    QSize fittedWindowSize_;
    QByteArray defaultLayout_;

    QTimer* clockTimer_ = nullptr;
    QThread* tournamentThread_ = nullptr;
    TournamentWorker* tournamentWorker_ = nullptr;
    QToolBar* toolBar_ = nullptr;
    QThread* analysisThread_ = nullptr;
    AnalysisWorker* analysisWorker_ = nullptr;

    GameTabBar* tabBar_ = nullptr;
    BoardStage* boardStage_ = nullptr;
    BoardWidget* boardWidget_ = nullptr;
    AnalysisPanel* analysisPanel_ = nullptr;
    /// The next two are parts of the analysis panel.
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
    QAction* openPgnAction_ = nullptr;
    QAction* exportPgnAction_ = nullptr;
    QAction* databaseAction_ = nullptr;
    QAction* saveToDatabaseAction_ = nullptr;
    QAction* takeBackAction_ = nullptr;
    QAction* stopGameAction_ = nullptr;
    QAction* copyFenAction_ = nullptr;
    QAction* copyEpdAction_ = nullptr;
    QAction* positionEditorAction_ = nullptr;
    QAction* preferencesAction_ = nullptr;
    QAction* engineManagerAction_ = nullptr;
    QAction* startAnalysisAction_ = nullptr;
    QAction* stopAnalysisAction_ = nullptr;
    QAction* reviewAction_ = nullptr;
    QAction* resignAction_ = nullptr;
    QAction* flipBoardAction_ = nullptr;
    QAction* resetLayoutAction_ = nullptr;
    QAction* shortcutsAction_ = nullptr;
    QAction* firstMoveAction_ = nullptr;
    QAction* previousMoveAction_ = nullptr;
    QAction* nextMoveAction_ = nullptr;
    QAction* lastMoveAction_ = nullptr;
    QAction* newBoardAction_ = nullptr;
    QAction* closeTabAction_ = nullptr;
    QAction* nextTabAction_ = nullptr;
    QAction* previousTabAction_ = nullptr;
    /// One for each of the user's marks, with the keys 1 to 6.
    std::vector<QAction*> markActions_;
    QMenu* viewMenu_ = nullptr;
    SoundPlayer soundPlayer_;
};

}  // namespace tempo::gui
