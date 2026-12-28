#include "gui/mainwindow.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDate>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFile>
#include <QFormLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QStyleHints>
#include <QTextEdit>
#include <QTextCursor>
#include <QTextDocument>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/option.hpp"
#include "engine/settings_store.hpp"
#include "gui/analysis_text.hpp"
#include "gui/analysis_worker.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/board/player_strip.hpp"
#include "gui/clock_text.hpp"
#include "gui/dialogs/database_dialog.hpp"
#include "gui/dialogs/engine_manager_dialog.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/dialogs/position_editor_dialog.hpp"
#include "gui/dialogs/preferences_dialog.hpp"
#include "gui/game_worker.hpp"
#include "gui/icons.hpp"
#include "gui/panels/analysis_panel.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/game_tab_bar.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/notes_panel.hpp"
#include "gui/panels/openings_panel.hpp"
#include "gui/review_worker.hpp"
#include "gui/panels/practice_card.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/style_manager.hpp"
#include "gui/tournament_worker.hpp"
#include "gui/types.hpp"

namespace tempo::gui {
namespace {

/// Goes up when the docks change, so an arrangement saved by an older version is not forced on a new one.
constexpr int kLayoutVersion = 4;
constexpr QSize kDefaultWindowSize(1200, 780);
/// The icon of a button in the toolbar with the room around it and its words.
constexpr int kToolButtonFrame = 60;
constexpr int kMinimumSideWidth = 280;
constexpr int kLargestSideWidth = 340;
/// The tabs of an analysis need more room, in a window that has it.
constexpr int kMinimumAnalysisWidth = 340;
constexpr int kLargestAnalysisWidth = 620;
constexpr int kClockIntervalMs = 100;

}  // namespace

tempo::match::GameResult mapBoardResult(tempo::core::GameResult result) {
    using CoreResult = tempo::core::GameResult;
    using MatchOutcome = tempo::match::GameOutcome;
    using MatchTermination = tempo::match::GameTermination;

    switch (result) {
    case CoreResult::WhiteWinsCheckmate:
        return {MatchOutcome::WhiteWin, MatchTermination::Checkmate, "White wins by checkmate"};
    case CoreResult::BlackWinsCheckmate:
        return {MatchOutcome::BlackWin, MatchTermination::Checkmate, "Black wins by checkmate"};
    case CoreResult::DrawStalemate:
        return {MatchOutcome::Draw, MatchTermination::Stalemate, "Draw by stalemate"};
    case CoreResult::DrawInsufficientMaterial:
        return {MatchOutcome::Draw, MatchTermination::InsufficientMaterial, "Draw by insufficient material"};
    case CoreResult::DrawThreefoldRepetition:
    case CoreResult::DrawFivefoldRepetition:
        return {MatchOutcome::Draw, MatchTermination::Repetition, "Draw by repetition"};
    case CoreResult::DrawFiftyMoveRule:
        return {MatchOutcome::Draw, MatchTermination::FiftyMoveRule, "Draw by fifty-move rule"};
    case CoreResult::DrawSeventyFiveMoveRule:
        return {MatchOutcome::Draw, MatchTermination::SeventyFiveMoveRule, "Draw by seventy-five-move rule"};
    case CoreResult::Ongoing:
        break;
    }

    return {};
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      settings_(tempo::engine::openSettings()) {
    registerGuiMetaTypes();
    preferences_ = loadPreferences(*settings_);
    loadEngineRegistry();
    openDatabase();

    boardStage_ = new BoardStage(this);
    boardWidget_ = boardStage_->board();
    boardWidget_->setAccessibleName(QStringLiteral("Main chess board"));
    tabBar_ = new GameTabBar(this);
    auto* center = new QWidget(this);
    auto* centerLayout = new QVBoxLayout(center);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(0);
    centerLayout->addWidget(tabBar_);
    centerLayout->addWidget(boardStage_, 1);
    setCentralWidget(center);

    createActions();
    createMenus();
    createToolBar();
    createDocks();

    modeLabel_ = new QLabel(this);
    modeLabel_->setProperty("tempoRole", "muted");
    stateLabel_ = new QLabel(this);
    stateLabel_->setContentsMargins(8, 0, 0, 0);
    statusBar()->addWidget(stateLabel_, 1);
    statusBar()->addPermanentWidget(modeLabel_);
    statusBar()->setSizeGripEnabled(false);

    createWorkers();
    tab_ = &addTab();
    transcriptPanel_->setDocument(tab_->transcript);
    restoreWindowState();
    applyPreferences();
    connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this]() {
        if (preferences_.appTheme == AppTheme::FollowSystem) {
            applyPreferences();
        }
    });

    setWindowTitle("Tempo");
    enterIdleBoardDemo(tempo::core::standardRules().initialBoard());
}

MainWindow::~MainWindow() {
    // Engines that think are told to stop first, so that no thread keeps the window waiting.
    analysisWorker_->beginNextSearch();
    tournamentWorker_->beginNext();
    for (const auto& tab : tabs_) {
        stopWorkers(*tab);
    }
    openingWorker_->beginNext();
    openingThread_->quit();
    analysisThread_->quit();
    tournamentThread_->quit();
    // Also those of closed tabs, when their engines take their time.
    for (QThread* thread : findChildren<QThread*>()) {
        thread->wait();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    const int running = runningGames();
    if (tournamentRuns() &&
        !confirm("Quit Tempo", "The tournament is still running. Do you want to end it?", "Quit")) {
        event->ignore();
        return;
    }
    if (running > 0 &&
        !confirm("Quit Tempo",
            running == 1 ? QStringLiteral("A game is still running. Do you want to end it without a result?")
                         : QStringLiteral("%1 games are still running. Do you want to end them without a result?").arg(running),
            "Quit")) {
        event->ignore();
        return;
    }
    storeChanges();
    for (const auto& tab : tabs_) {
        if (tab->isRunning()) {
            storeGame(*tab);
        }
    }
    if (databaseDialog_ != nullptr) {
        databaseDialog_->close();
    }
    saveWindowState();
    QMainWindow::closeEvent(event);
}

void MainWindow::createActions() {
    newGameAction_ = new QAction("New Game...", this);
    newTournamentAction_ = new QAction("New Tournament...", this);
    stopTournamentAction_ = new QAction("Stop Tournament", this);
    openPgnAction_ = new QAction("Open PGN...", this);
    exportPgnAction_ = new QAction("Export PGN...", this);
    databaseAction_ = new QAction("Games Database...", this);
    saveToDatabaseAction_ = new QAction("Save to Database", this);
    takeBackAction_ = new QAction("Take Back Move", this);
    stopGameAction_ = new QAction("Stop Game", this);
    copyFenAction_ = new QAction("Copy FEN", this);
    copyEpdAction_ = new QAction("Copy EPD", this);
    positionEditorAction_ = new QAction("Position Editor...", this);
    preferencesAction_ = new QAction("Preferences...", this);
    engineManagerAction_ = new QAction("Engine Manager...", this);
    startAnalysisAction_ = new QAction("Start Analysis", this);
    stopAnalysisAction_ = new QAction("Stop Analysis", this);
    reviewAction_ = new QAction("Review Game", this);
    resignAction_ = new QAction("Resign", this);
    flipBoardAction_ = new QAction("Flip Board", this);
    flipBoardAction_->setCheckable(true);
    resetLayoutAction_ = new QAction("Reset Layout", this);
    shortcutsAction_ = new QAction("Keyboard Shortcuts", this);
    firstMoveAction_ = new QAction("First", this);
    previousMoveAction_ = new QAction("Previous", this);
    nextMoveAction_ = new QAction("Next", this);
    lastMoveAction_ = new QAction("Last", this);
    newBoardAction_ = new QAction("New Free Board", this);
    closeTabAction_ = new QAction("Close Tab", this);
    nextTabAction_ = new QAction("Next Tab", this);
    previousTabAction_ = new QAction("Previous Tab", this);

    newGameAction_->setShortcut(QKeySequence::New);
    preferencesAction_->setShortcut(QKeySequence::Preferences);
    flipBoardAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    startAnalysisAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_A));
    stopAnalysisAction_->setShortcut(QKeySequence(Qt::SHIFT | Qt::CTRL | Qt::Key_A));
    resignAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    positionEditorAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    openPgnAction_->setShortcut(QKeySequence::Open);
    takeBackAction_->setShortcut(QKeySequence::Undo);
    databaseAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    saveToDatabaseAction_->setShortcut(QKeySequence::Save);
    exportPgnAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    copyFenAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
    copyEpdAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    resetLayoutAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    shortcutsAction_->setShortcuts({QKeySequence(Qt::Key_Question), QKeySequence::HelpContents});
    firstMoveAction_->setShortcut(QKeySequence(Qt::Key_Home));
    previousMoveAction_->setShortcut(QKeySequence(Qt::Key_Left));
    nextMoveAction_->setShortcut(QKeySequence(Qt::Key_Right));
    lastMoveAction_->setShortcut(QKeySequence(Qt::Key_End));

    reviewAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    newBoardAction_->setShortcut(QKeySequence::AddTab);
    closeTabAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
    nextTabAction_->setShortcuts(QKeySequence::NextChild);
    previousTabAction_->setShortcuts(QKeySequence::PreviousChild);

    const QList<QAction*> allActions = {
        newGameAction_, newTournamentAction_, stopTournamentAction_, openPgnAction_, exportPgnAction_,
        databaseAction_, saveToDatabaseAction_, takeBackAction_, stopGameAction_,
        copyFenAction_, copyEpdAction_, positionEditorAction_, preferencesAction_,
        engineManagerAction_, startAnalysisAction_, stopAnalysisAction_, reviewAction_, resignAction_, flipBoardAction_,
        resetLayoutAction_, shortcutsAction_, firstMoveAction_, previousMoveAction_,
        nextMoveAction_, lastMoveAction_, newBoardAction_, closeTabAction_, nextTabAction_, previousTabAction_
    };
    for (QAction* action : allActions) {
        const QString shortcut = action->shortcut().isEmpty()
            ? QString{}
            : QStringLiteral(" (%1)").arg(action->shortcut().toString(QKeySequence::NativeText));
        action->setToolTip(action->text() + shortcut);
        action->setStatusTip(action->text() + shortcut);
    }

    // Short names for the toolbar, where there is little room.
    newGameAction_->setIconText(QStringLiteral("New Game"));
    newTournamentAction_->setIconText(QStringLiteral("Tournament"));
    engineManagerAction_->setIconText(QStringLiteral("Engines"));
    databaseAction_->setIconText(QStringLiteral("Games"));
    startAnalysisAction_->setIconText(QStringLiteral("Analyse"));
    stopAnalysisAction_->setIconText(QStringLiteral("Stop Analysis"));
    flipBoardAction_->setIconText(QStringLiteral("Flip"));
    preferencesAction_->setIconText(QStringLiteral("Preferences"));

    connect(newGameAction_, &QAction::triggered, this, &MainWindow::launchNewGameDialog);
    connect(newTournamentAction_, &QAction::triggered, this, &MainWindow::launchNewTournamentDialog);
    connect(stopTournamentAction_, &QAction::triggered, this, [this]() {
        tournamentWorker_->beginNext();
        updateStatus("Stopping the tournament");
    });
    connect(openPgnAction_, &QAction::triggered, this, &MainWindow::openPgn);
    connect(newBoardAction_, &QAction::triggered, this, &MainWindow::openFreeBoard);
    connect(closeTabAction_, &QAction::triggered, this, [this]() { closeTab(tab_->id); });
    connect(nextTabAction_, &QAction::triggered, this, [this]() { showNeighbourTab(1); });
    connect(previousTabAction_, &QAction::triggered, this, [this]() { showNeighbourTab(-1); });
    connect(tabBar_, &GameTabBar::gameChosen, this, [this](int id) { showTab(*findTab(id)); });
    connect(tabBar_, &GameTabBar::closeRequested, this, &MainWindow::closeTab);
    connect(takeBackAction_, &QAction::triggered, this, &MainWindow::takeBack);
    connect(stopGameAction_, &QAction::triggered, this, &MainWindow::stopGame);
    connect(engineManagerAction_, &QAction::triggered, this, [this]() {
        const std::size_t beforeCount = engines_.size();
        EngineManagerDialog dialog(engines_, this);
        dialog.exec();
        engines_ = dialog.engines();
        saveEngineRegistry();
        if (dialog.wasModified()) {
            updateStatus(dialog.lastChangeMessage().isEmpty() ? "Engine registry updated" : dialog.lastChangeMessage());
        } else if (beforeCount != engines_.size()) {
            updateStatus("Engine registry updated");
        }
        refreshView();
    });
    connect(startAnalysisAction_, &QAction::triggered, this, &MainWindow::startAnalysis);
    connect(stopAnalysisAction_, &QAction::triggered, this, [this]() {
        tab_->analysisDeclined = true;
        stopAnalysis();
    });
    connect(reviewAction_, &QAction::triggered, this, &MainWindow::startReview);
    connect(resignAction_, &QAction::triggered, this, &MainWindow::resignCurrentSide);
    connect(exportPgnAction_, &QAction::triggered, this, &MainWindow::exportPgn);
    connect(databaseAction_, &QAction::triggered, this, [this]() { showDatabase(); });
    connect(saveToDatabaseAction_, &QAction::triggered, this, &MainWindow::saveToDatabase);
    connect(copyFenAction_, &QAction::triggered, this, [this]() {
        QApplication::clipboard()->setText(QString::fromStdString(displayedBoard().toFen()));
        updateStatus("Current FEN copied to clipboard");
    });
    connect(copyEpdAction_, &QAction::triggered, this, &MainWindow::copyEpd);
    connect(positionEditorAction_, &QAction::triggered, this, [this]() {
        PositionEditorDialog dialog(displayedBoard(), preferences_, this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        const auto start = dialog.startPosition();
        if (!start.hasValue()) {
            return;
        }
        if (!tab_->managed) {
            // A position without moves is only corrected, so it stays in its tab.
            if (tournamentShown() || !tab_->state.snapshot.moves.empty() || tab_->importedGame.has_value()) {
                openTabForNewGame();
            }
            enterIdleBoardDemo(start.value().board);
            return;
        }
        auto request = tab_->request;
        request.startPosition = start.value();
        startGame(request);
    });
    connect(preferencesAction_, &QAction::triggered, this, [this]() {
        const GuiPreferences originalPreferences = preferences_;
        PreferencesDialog dialog(preferences_, this);
        connect(&dialog, &PreferencesDialog::preferencesChanged, this, [this](const GuiPreferences& livePreferences) {
            preferences_ = livePreferences;
            applyPreferences();
        });
        if (dialog.exec() != QDialog::Accepted) {
            preferences_ = originalPreferences;
            applyPreferences();
            return;
        }
        preferences_ = dialog.preferences();
        savePreferences(*settings_, preferences_);
        applyPreferences();
    });
    connect(flipBoardAction_, &QAction::toggled, this, [this](bool checked) {
        tab_->boardFlipped = checked;
        preferences_.boardFlipped = checked;
        savePreferences(*settings_, preferences_);
        refreshView();
    });
    connect(resetLayoutAction_, &QAction::triggered, this, [this]() {
        restoreState(defaultLayout_, kLayoutVersion);
        resetSidePanels();
        updateStatus("Layout reset");
    });
    connect(shortcutsAction_, &QAction::triggered, this, &MainWindow::showShortcutsOverlay);
    connect(firstMoveAction_, &QAction::triggered, this, [this]() { showNode(tempo::pgn::GameTree::kStart); });
    connect(previousMoveAction_, &QAction::triggered, this, [this]() { showNode(tab_->tree.node(tab_->node).parent); });
    connect(nextMoveAction_, &QAction::triggered, this, [this]() { showNode(tab_->tree.next(tab_->node).value_or(tab_->node)); });
    connect(lastMoveAction_, &QAction::triggered, this, [this]() {
        showNode(tab_->tree.lineEnd(tab_->node));
    });
}

void MainWindow::createMenus() {
    auto* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction(newGameAction_);
    fileMenu->addAction(newTournamentAction_);
    fileMenu->addAction(newBoardAction_);
    fileMenu->addAction(closeTabAction_);
    fileMenu->addSeparator();
    fileMenu->addAction(databaseAction_);
    fileMenu->addAction(saveToDatabaseAction_);
    fileMenu->addSeparator();
    fileMenu->addAction(openPgnAction_);
    fileMenu->addAction(exportPgnAction_);
    fileMenu->addAction(copyFenAction_);
    fileMenu->addAction(copyEpdAction_);
    fileMenu->addSeparator();
    fileMenu->addAction("Quit", this, &QWidget::close);

    auto* gameMenu = menuBar()->addMenu("&Game");
    gameMenu->addAction(takeBackAction_);
    gameMenu->addAction(resignAction_);
    gameMenu->addAction(stopGameAction_);
    gameMenu->addSeparator();
    gameMenu->addAction(stopTournamentAction_);
    gameMenu->addSeparator();
    gameMenu->addAction(reviewAction_);
    auto* markMenu = gameMenu->addMenu("Mark Move");
    for (std::size_t index = 0; index < std::size(kUserMarks); ++index) {
        const MoveRating mark = kUserMarks[index];
        QAction* action = markMenu->addAction(markName(mark) + QStringLiteral("  ") + ratingMark(mark));
        // A key of one letter goes to the text field that has the focus first, so notes can have numbers.
        action->setShortcut(QKeySequence(Qt::Key_1 + static_cast<int>(index)));
        connect(action, &QAction::triggered, this, [this, mark]() { toggleMark(mark); });
        markActions_.push_back(action);
    }

    auto* enginesMenu = menuBar()->addMenu("&Engines");
    enginesMenu->addAction(engineManagerAction_);
    enginesMenu->addAction(startAnalysisAction_);
    enginesMenu->addAction(stopAnalysisAction_);

    viewMenu_ = menuBar()->addMenu("&View");
    viewMenu_->addAction(flipBoardAction_);
    viewMenu_->addAction(resetLayoutAction_);
    viewMenu_->addSeparator();
    viewMenu_->addAction(positionEditorAction_);
    viewMenu_->addAction(preferencesAction_);
    viewMenu_->addSeparator();

    auto* navigateMenu = menuBar()->addMenu("&Navigate");
    navigateMenu->addAction(firstMoveAction_);
    navigateMenu->addAction(previousMoveAction_);
    navigateMenu->addAction(nextMoveAction_);
    navigateMenu->addAction(lastMoveAction_);
    navigateMenu->addSeparator();
    navigateMenu->addAction(nextTabAction_);
    navigateMenu->addAction(previousTabAction_);

    auto* helpMenu = menuBar()->addMenu("&Help");
    helpMenu->addAction(shortcutsAction_);
}

void MainWindow::createToolBar() {
    toolBar_ = addToolBar("Main");
    QToolBar* toolbar = toolBar_;
    toolbar->setObjectName("main_toolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->addAction(newGameAction_);
    toolbar->addAction(newTournamentAction_);
    toolbar->addAction(engineManagerAction_);
    toolbar->addAction(databaseAction_);
    toolbar->addSeparator();
    toolbar->addAction(startAnalysisAction_);
    toolbar->addAction(stopAnalysisAction_);
    toolbar->addAction(resignAction_);

    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addAction(flipBoardAction_);
    toolbar->addAction(preferencesAction_);
    fitToolBar();
}

void MainWindow::fitToolBar() {
    // In a narrow window the buttons lose their words, and not the last ones their place.
    int needed = 30;
    for (const QAction* action : toolBar_->actions()) {
        // Analyse and Stop Analysis are never shown together.
        if (action != startAnalysisAction_ && !action->text().isEmpty()) {
            needed += toolBar_->fontMetrics().horizontalAdvance(action->iconText()) + kToolButtonFrame;
        }
    }
    toolBar_->setToolButtonStyle(needed <= width() ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
}

void MainWindow::updateIcons() {
    const StyleTokens tokens = currentStyleTokens();
    const std::pair<QAction*, UiIcon> icons[] = {
        {newGameAction_, UiIcon::NewGame},
        {newTournamentAction_, UiIcon::Tournament},
        {engineManagerAction_, UiIcon::Engine},
        {databaseAction_, UiIcon::Database},
        {startAnalysisAction_, UiIcon::Analyse},
        {stopAnalysisAction_, UiIcon::Stop},
        {resignAction_, UiIcon::Resign},
        {flipBoardAction_, UiIcon::Flip},
        {preferencesAction_, UiIcon::Preferences},
        {firstMoveAction_, UiIcon::First},
        {previousMoveAction_, UiIcon::Previous},
        {nextMoveAction_, UiIcon::Next},
        {lastMoveAction_, UiIcon::Last},
    };
    for (const auto& [action, icon] : icons) {
        action->setIcon(uiIcon(icon, tokens.textPrimary, tokens.textMuted));
        action->setIconVisibleInMenu(false);
    }
}

void MainWindow::createDocks() {
    auto* moveDock = new QDockWidget("Moves and Analysis", this);
    moveDock->setObjectName("move_list_dock");
    moveDock->installEventFilter(this);
    moveDock_ = moveDock;
    // It has its own headings, so a title would only take room.
    moveDock->setTitleBarWidget(new QWidget(moveDock));
    analysisPanel_ = new AnalysisPanel(moveDock);
    moveListPanel_ = analysisPanel_->moves();
    engineOutputPanel_ = analysisPanel_->engine();
    analysisPanel_->setNavigationActions({firstMoveAction_, previousMoveAction_, nextMoveAction_, lastMoveAction_});
    moveDock->setWidget(analysisPanel_);
    addDockWidget(Qt::RightDockWidgetArea, moveDock);
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(moveDock->toggleViewAction());
    }

    auto* transcriptDock = new QDockWidget("Engine Transcript", this);
    transcriptDock->setObjectName("engine_transcript_dock");
    transcriptPanel_ = new QTextEdit(transcriptDock);
    transcriptPanel_->setReadOnly(true);
    transcriptPanel_->setLineWrapMode(QTextEdit::NoWrap);
    transcriptPanel_->setPlaceholderText("Raw engine stdin/stdout/stderr will appear here while engines run.");
    transcriptDock->setWidget(transcriptPanel_);
    addDockWidget(Qt::RightDockWidgetArea, transcriptDock);
    transcriptDock->hide();
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(transcriptDock->toggleViewAction());
    }

    // Opened by the first tournament, so it takes no room from players who never run one.
    auto* tournamentDock = new QDockWidget("Tournament", this);
    tournamentDock->setObjectName("tournament_dock");
    tournamentPanel_ = new TournamentPanel(tournamentDock);
    tournamentDock->setWidget(tournamentPanel_);
    // Beside the moves, so the board keeps its size.
    addDockWidget(Qt::RightDockWidgetArea, tournamentDock);
    tabifyDockWidget(transcriptDock, tournamentDock);
    tournamentDock->hide();
    tournamentDock_ = tournamentDock;
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(tournamentDock->toggleViewAction());
    }

    connect(moveListPanel_, &MoveListPanel::plySelected, this, [this](int ply) {
        showNode(tab_->tree.gameNode(ply));
    });
    connect(moveListPanel_, &MoveListPanel::nodeSelected, this, &MainWindow::showNode);
    connect(moveListPanel_, &MoveListPanel::backToGameRequested, this, [this]() {
        showNode(tab_->tree.gameNodeBefore(tab_->node));
    });
    connect(moveListPanel_, &MoveListPanel::removalRequested, this, &MainWindow::removeVariation);
    connect(moveListPanel_, &MoveListPanel::promotionRequested, this, &MainWindow::makeMainLine);
    connect(moveListPanel_, &MoveListPanel::reviewRequested, this, &MainWindow::startReview);
    connect(moveListPanel_, &MoveListPanel::reviewStopped, this, &MainWindow::stopReview);
    ReviewPanel* reviewPanel = analysisPanel_->review();
    connect(reviewPanel, &ReviewPanel::plySelected, moveListPanel_, &MoveListPanel::plySelected);
    connect(reviewPanel, &ReviewPanel::reviewRequested, this, &MainWindow::startReview);
    connect(reviewPanel, &ReviewPanel::reviewStopped, this, &MainWindow::stopReview);
    connect(reviewPanel, &ReviewPanel::practiceRequested, this, &MainWindow::startPractice);
    NotesPanel* notes = analysisPanel_->notes();
    connect(notes, &NotesPanel::wordsChanged, this, &MainWindow::writeNote);
    connect(notes, &NotesPanel::markToggled, this, &MainWindow::toggleMark);
    connect(notes, &NotesPanel::nodeSelected, this, &MainWindow::showNode);
    connect(notes, &NotesPanel::drawingsCleared, boardWidget_, &BoardWidget::clearDrawingOverlay);
    connect(notes, &NotesPanel::writingEnded, boardWidget_, qOverload<>(&QWidget::setFocus));
    connect(notes, &NotesPanel::editDetailsRequested, this, &MainWindow::editGameDetails);
    connect(notes, &NotesPanel::saveRequested, saveToDatabaseAction_, &QAction::trigger);
    OpeningsPanel* openings = analysisPanel_->openings();
    connect(analysisPanel_, &AnalysisPanel::tabChanged, this, &MainWindow::refreshOpenings);
    connect(openings, &OpeningsPanel::sourceChanged, this, &MainWindow::refreshOpenings);
    // The same as this move on the board.
    connect(openings, &OpeningsPanel::moveChosen, boardWidget_,
        [this](const tempo::core::Move& move) { emit boardWidget_->moveRequested(move, false); });
    connect(openings, &OpeningsPanel::gameChosen, this, &MainWindow::openStoredGame);
    connect(openings, &OpeningsPanel::allGamesRequested, this, [this]() { showDatabase(displayedBoard()); });
    connect(openings, &OpeningsPanel::importRequested, this, &MainWindow::importPgnFiles);
    PracticeCard* practiceCard = moveListPanel_->practiceCard();
    connect(practiceCard, &PracticeCard::hintRequested, this, [this]() {
        tab_->practice->giveHint();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::answerRequested, this, [this]() {
        tab_->practice->showAnswer();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::nextRequested, this, [this]() {
        tab_->practice->next();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::closeRequested, this, [this]() { showNode(tab_->node); });
    connect(moveListPanel_, &MoveListPanel::newGameRequested, this, &MainWindow::launchNewGameDialog);
    connect(tournamentPanel_, &TournamentPanel::completedGameSelected, this, &MainWindow::showCompletedTournamentGame);
    connect(tournamentPanel_, &TournamentPanel::runningGameSelected, this, &MainWindow::followTournamentGame);
    connect(engineOutputPanel_, &EngineOutputPanel::analysisChanged, this, &MainWindow::changeAnalysis);
    connect(engineOutputPanel_, &EngineOutputPanel::analysisToggled, this, [this](bool on) {
        (on ? startAnalysisAction_ : stopAnalysisAction_)->trigger();
    });
    connect(engineOutputPanel_, &EngineOutputPanel::threatToggled, this, &MainWindow::pushAnalysisPosition);
    connect(engineOutputPanel_, &EngineOutputPanel::detailsToggled, this, [this](bool on) {
        preferences_.analysisDetails = on;
        savePreferences(*settings_, preferences_);
    });
    connect(engineOutputPanel_, &EngineOutputPanel::actionRequested, engineManagerAction_, &QAction::trigger);
    engineOutputPanel_->setDetailsVisible(preferences_.analysisDetails);
    connect(boardWidget_, &BoardWidget::drawingsChanged, this, &MainWindow::rememberDrawings);
    if (!preferences_.drawingHintSeen) {
        engineOutputPanel_->setHint(QStringLiteral(
            "Tip: draw on the board. Right-click a square for a circle, right-drag for an arrow."));
    }
}

void MainWindow::createWorkers() {
    tournamentThread_ = new QThread(this);
    tournamentWorker_ = new TournamentWorker;
    tournamentWorker_->moveToThread(tournamentThread_);
    connect(tournamentThread_, &QThread::finished, tournamentWorker_, &QObject::deleteLater);
    connect(tournamentWorker_, &TournamentWorker::snapshotUpdated, this, &MainWindow::handleTournamentSnapshot, Qt::QueuedConnection);
    connect(tournamentWorker_, &TournamentWorker::gameUpdated, this, &MainWindow::handleLiveTournamentGame, Qt::QueuedConnection);
    connect(tournamentWorker_, &TournamentWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    tournamentThread_->start();

    createOpeningScores();
    analysisThread_ = new QThread(this);
    analysisWorker_ = new AnalysisWorker;
    analysisWorker_->moveToThread(analysisThread_);
    connect(analysisThread_, &QThread::finished, analysisWorker_, &QObject::deleteLater);
    connect(analysisWorker_, &AnalysisWorker::engineOutputUpdated, this, [this](const tempo::gui::EngineOutputLine& line) {
        if (analysisActive_ && line.searchId == analysisSearchId_) {
            engineOutputPanel_->updateLine(line);
            if (line.multiPv == 1 && line.whiteScore.has_value() && !line.pv.empty()) {
                boardWidget_->showEngineMove(line.pv.front(), threatShown_);
                if (!threatShown_) {
                    boardStage_->evalBar()->setScore(*line.whiteScore);
                }
            }
            rememberEvaluation(line);
        }
    }, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::engineTranscriptLine, this, [this](const QString& line) {
        appendEngineTranscript(*tab_, line);
    }, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::severalLinesPossible, engineOutputPanel_,
        &EngineOutputPanel::setSeveralLinesPossible, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::errorMessage, this, [this](const QString& message) {
        stopAnalysis();
        showError(message);
    }, Qt::QueuedConnection);
    analysisThread_->start();

    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(kClockIntervalMs);
    connect(clockTimer_, &QTimer::timeout, this, &MainWindow::updateClocks);
    clockTimer_->start();

    connect(boardWidget_, &BoardWidget::moveRequested, this, [this](const tempo::core::Move& move, bool) {
        if (tab_->practice.has_value()) {
            tryPracticeMove(move);
            return;
        }
        if (canExplore()) {
            explore(move);
            return;
        }
        if (!tab_->atGameEnd()) {
            showError("Go to the latest move to continue the game");
            return;
        }
        if (!tab_->managed) {
            applyDemoMove(move);
            return;
        }
        const bool hotseatGame = tab_->isHotseat();
        if (!tab_->state.interactive && !hotseatGame) {
            showError("The engine is to move");
            return;
        }
        applyOptimisticManagedMove(move);
        QMetaObject::invokeMethod(
            tab_->gameWorker,
            "submitHumanMove",
            Qt::QueuedConnection,
            Q_ARG(tempo::core::Move, move));
    });
}

void MainWindow::restoreWindowState() {
    defaultLayout_ = saveState(kLayoutVersion);
    if (!restoreGeometry(settings_->value("gui/geometry").toByteArray())) {
        const QRect available = screen()->availableGeometry();
        resize(kDefaultWindowSize.boundedTo(available.size() * 0.95));
    }
    sideWidthChosen_ = settings_->value("gui/sideWidthChosen", false).toBool();
    if (!restoreState(settings_->value("gui/state").toByteArray(), kLayoutVersion)) {
        resetSidePanelsOnShow_ = true;
    }
    // It comes with the next tournament.
    tournamentDock_->hide();
}

void MainWindow::saveWindowState() {
    settings_->setValue("gui/geometry", saveGeometry());
    settings_->setValue("gui/state", saveState(kLayoutVersion));
    settings_->setValue("gui/sideWidthChosen", sideWidthChosen_);
    savePreferences(*settings_, preferences_);
}

void MainWindow::showEvent(QShowEvent* event) {
    QMainWindow::showEvent(event);
    if (resetSidePanelsOnShow_) {
        resetSidePanelsOnShow_ = false;
        QTimer::singleShot(0, this, &MainWindow::resetSidePanels);
    }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    fitToolBar();
    if (!sideWidthChosen_) {
        QTimer::singleShot(0, this, &MainWindow::fitSidePanels);
    }
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    // A panel that gets another width in a window of the same size was dragged there.
    if (watched == moveDock_ && event->type() == QEvent::Resize && size() == fittedWindowSize_ &&
        moveDock_->isVisible() && moveDock_->width() != fittedSideWidth_) {
        sideWidthChosen_ = true;
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::fitSidePanels() {
    if (!isVisible() || sideWidthChosen_) {
        return;
    }
    // The board gets the width it can use. The panels stay narrow, also in a wide window.
    const int free = width() - boardStage_->widthForStageHeight(boardStage_->height());
    fittedWindowSize_ = {};
    resizeDocks({moveDock_}, {analysisPanel_->isPlaying() ? std::clamp(free, kMinimumSideWidth, kLargestSideWidth)
                                                   : std::clamp(free, kMinimumAnalysisWidth, kLargestAnalysisWidth)}, Qt::Horizontal);
    QTimer::singleShot(0, this, [this]() {
        fittedSideWidth_ = moveDock_->width();
        fittedWindowSize_ = size();
    });
}

void MainWindow::resetSidePanels() {
    sideWidthChosen_ = false;
    fitSidePanels();
}

void MainWindow::applyPreferences() {
    preferences_.assetRoot = normalizeAssetRoot(preferences_.assetRoot);
    preferences_.boardTheme = resolveBoardThemeId(preferences_.boardTheme, preferences_.assetRoot);
    preferences_.pieceSet = resolvePieceSetId(preferences_.pieceSet, preferences_.assetRoot);
    applyApplicationStyle(preferences_);
    updateIcons();
    boardWidget_->setAssetRoot(preferences_.assetRoot);
    boardWidget_->setBoardTheme(preferences_.boardTheme);
    boardWidget_->setPieceSet(preferences_.pieceSet);
    boardWidget_->setShowCoordinates(preferences_.showCoordinates);
    boardWidget_->setShowMoveHints(preferences_.showMoveHints);
    boardWidget_->setShowSquareHighlights(preferences_.showSquareHighlights);
    boardWidget_->setHighContrastBoard(preferences_.highContrastBoard);
    boardWidget_->setAnimateMoves(preferences_.animateMoves);
    boardStage_->setBoardScalePercent(preferences_.boardScalePercent);
    boardStage_->topStrip()->setPieceSet(preferences_.pieceSet, preferences_.assetRoot);
    boardStage_->bottomStrip()->setPieceSet(preferences_.pieceSet, preferences_.assetRoot);
    soundPlayer_.setAssetRoot(preferences_.assetRoot);
    soundPlayer_.setEnabled(preferences_.soundsEnabled);
    soundPlayer_.setMuted(preferences_.soundsMuted);
    soundPlayer_.setSoundSet(preferences_.soundSet);
    soundPlayer_.setVolume(preferences_.soundVolume);
    if (!tab_->humanSide().has_value()) {
        tab_->boardFlipped = preferences_.boardFlipped;
    }
    flipBoardAction_->setChecked(tab_->boardFlipped);
    boardWidget_->setBoardFlipped(tab_->boardFlipped);

    refreshView();
}

void MainWindow::showShortcutsOverlay() {
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Keyboard Shortcuts");
    dialog->setAccessibleName(QStringLiteral("Keyboard shortcuts"));

    auto* layout = new QVBoxLayout(dialog);
    auto* form = new QFormLayout;
    const QList<QAction*> actions = {
        newGameAction_, newTournamentAction_, startAnalysisAction_, stopAnalysisAction_,
        reviewAction_, positionEditorAction_, preferencesAction_, flipBoardAction_, firstMoveAction_,
        previousMoveAction_, nextMoveAction_, lastMoveAction_, newBoardAction_, closeTabAction_,
        nextTabAction_, previousTabAction_, databaseAction_, saveToDatabaseAction_, exportPgnAction_,
        copyFenAction_, copyEpdAction_, resetLayoutAction_
    };
    for (QAction* action : actions) {
        if (action->shortcut().isEmpty()) {
            continue;
        }
        form->addRow(action->shortcut().toString(QKeySequence::NativeText), new QLabel(action->text(), dialog));
    }
    form->addRow("1 to 6", new QLabel("Mark the shown move, from brilliant to blunder", dialog));
    form->addRow("Shift + Arrow", new QLabel("Move the board keyboard focus square", dialog));
    form->addRow("Enter / Space", new QLabel("Select the focused square or play the focused move", dialog));
    form->addRow("Esc", new QLabel("Clear the current board selection", dialog));
    form->addRow("Right-click", new QLabel("Draw a circle on a square, or remove it", dialog));
    form->addRow("Right-drag", new QLabel("Draw an arrow, or remove it", dialog));
    const QString alt = QKeySequence(Qt::ALT).toString(QKeySequence::NativeText).remove('+');
    form->addRow(QString("Shift, %1, both").arg(alt.isEmpty() ? QStringLiteral("Alt") : alt),
        new QLabel("Hold while drawing for red, blue or yellow", dialog));
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog->setModal(false);
    dialog->show();
}

void MainWindow::loadEngineRegistry() {
    const QString path = engineRegistryPath(*settings_);
    if (!QFile::exists(path)) {
        return;
    }

    auto loaded = tempo::engine::EngineRegistry::load(path.toStdString());
    if (!loaded.hasValue()) {
        showError(QString::fromStdString(loaded.error()));
        return;
    }
    engines_ = loaded.value();
}

void MainWindow::saveEngineRegistry() {
    std::string errorMessage;
    if (!tempo::engine::EngineRegistry::save(engines_, engineRegistryPath(*settings_).toStdString(), &errorMessage)) {
        showError(QString::fromStdString(errorMessage));
    }
}

void MainWindow::launchNewGameDialog() {
    NewGameDialog dialog(preferences_, engines_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto config = dialog.buildConfig();
    if (!config.hasValue()) {
        return;
    }

    tempo::gui::GameStartRequest request;
    request.white = config.value().white;
    request.black = config.value().black;
    request.startPosition = config.value().startPosition;
    request.timeControl = config.value().timeControl;
    request.adjudication = config.value().adjudication;
    startGame(request);
}

void MainWindow::emptyTab() {
    if (tab_->unsaved) {
        storeGame(*tab_);
    }
    endPractice(*tab_);
    clearReview(*tab_);
    stopAnalysis();
    if (tab_->gameWorker != nullptr) {
        tab_->gameId = tab_->gameWorker->beginNextGame();
    }
    if (tab_ == tournamentTab_) {
        leaveTournament();
    }
    tab_->managed = false;
    tab_->state = {};
    tab_->tree = {};
    tab_->evaluations.clear();
    tab_->node = tempo::pgn::GameTree::kStart;
    tab_->analysisDeclined = false;
    tab_->knownMoveCount = 0;
    tab_->importedGame.reset();
    tab_->date = QDate::currentDate().toString(QStringLiteral("yyyy.MM.dd")).toStdString();
    tab_->editedTags.clear();
    tab_->databaseId.reset();
    tab_->unsaved = false;
    tab_->drawings.clear();
    tab_->engineLines.clear();
    tab_->transcript->clear();
    tab_->whiteLowTimeAlerted = false;
    tab_->blackLowTimeAlerted = false;
    tab_->endUnseen = false;
    engineOutputPanel_->clearLines();
}

void MainWindow::startGame(const tempo::gui::GameStartRequest& request) {
    openTabForNewGame();
    emptyTab();
    tab_->managed = true;
    tab_->request = request;
    tab_->gameId = gameWorkerOf(*tab_).beginNextGame();
    tab_->request.id = tab_->gameId;
    tab_->state.snapshot.board = request.startPosition.board;

    const std::optional<tempo::core::Color> humanSide = tab_->humanSide();
    turnBoard(humanSide.has_value() ? *humanSide == tempo::core::Color::Black : preferences_.boardFlipped);

    QMetaObject::invokeMethod(
        &gameWorkerOf(*tab_),
        "startGame",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::GameStartRequest, tab_->request));
    refreshView();
    soundPlayer_.play(SoundCue::GameStart);
}

void MainWindow::turnBoard(bool flipped) {
    // Only the switch of the user changes the preference.
    const QSignalBlocker blocker(flipBoardAction_);
    tab_->boardFlipped = flipped;
    flipBoardAction_->setChecked(flipped);
    boardWidget_->setBoardFlipped(flipped);
}

void MainWindow::enterIdleBoardDemo(const tempo::core::Board& board) {
    emptyTab();
    tab_->request.white = {tempo::match::PlayerKind::Human, "White", std::nullopt};
    tab_->request.black = {tempo::match::PlayerKind::Human, "Black", std::nullopt};
    tab_->request.timeControl = {};
    tab_->request.startPosition.board = board;
    tab_->request.startPosition.history.clear();
    tab_->request.startPosition.openingSource = "Board Demo";
    tab_->state.snapshot.board = board;
    tab_->state.snapshot.openingSource = tab_->request.startPosition.openingSource;
    tab_->state.snapshot.result = mapBoardResult(board.result());
    tab_->state.interactive =
        tab_->state.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    tab_->state.engineTurn = false;
    tab_->state.legalMoves = tab_->state.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    turnBoard(preferences_.boardFlipped);
    refreshView();
}

void MainWindow::applyDemoMove(const tempo::core::Move& move) {
    tempo::core::Board board = displayedBoard();
    if (!board.isLegal(move)) {
        showError("That move is not legal in the current position");
        return;
    }

    tempo::gui::GameStateUpdate update = tab_->state;
    const tempo::core::Color side = board.sideToMove();
    const std::string san = tempo::core::moveToSan(move, board);
    board.makeMove(move);

    tempo::match::MoveRecord record;
    record.side = side;
    record.move = move;
    record.san = san;
    update.snapshot.moves.push_back(record);
    update.snapshot.board = board;
    update.snapshot.result = mapBoardResult(board.result());
    update.snapshot.openingSource = tab_->request.startPosition.openingSource;
    update.interactive = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.engineTurn = false;
    update.legalMoves = update.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    handleGameState(*tab_, update);
    pushAnalysisPosition();
}

void MainWindow::applyOptimisticManagedMove(const tempo::core::Move& move) {
    tempo::core::Board board = displayedBoard();
    if (!board.isLegal(move)) {
        return;
    }

    tempo::gui::GameStateUpdate update = tab_->state;
    const tempo::core::Color movingSide = board.sideToMove();
    const std::string san = tempo::core::moveToSan(move, board);
    board.makeMove(move);

    tempo::match::MoveRecord record;
    record.side = movingSide;
    record.move = move;
    record.san = san;
    update.snapshot.moves.push_back(record);
    update.snapshot.board = board;
    update.snapshot.result = mapBoardResult(board.result());
    // The other clock runs from now on, before the answer of the worker arrives.
    update.snapshot.whiteClock = tempo::match::liveClock(tab_->state.snapshot, tempo::core::Color::White);
    update.snapshot.blackClock = tempo::match::liveClock(tab_->state.snapshot, tempo::core::Color::Black);
    update.snapshot.takenAt = std::chrono::steady_clock::now();
    update.snapshot.clockRunningFor.reset();
    if (update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing) {
        update.snapshot.clockRunningFor = board.sideToMove();
    }
    update.canTakeBack = false;

    const bool whiteHuman = tab_->request.white.kind == tempo::match::PlayerKind::Human;
    const bool blackHuman = tab_->request.black.kind == tempo::match::PlayerKind::Human;
    const bool sideToMoveHuman =
        board.sideToMove() == tempo::core::Color::White ? whiteHuman : blackHuman;
    const bool sideToMoveEngine =
        board.sideToMove() == tempo::core::Color::White
            ? tab_->request.white.kind == tempo::match::PlayerKind::Engine
            : tab_->request.black.kind == tempo::match::PlayerKind::Engine;

    const bool ongoing = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.interactive = ongoing && sideToMoveHuman;
    update.engineTurn = ongoing && sideToMoveEngine;
    update.legalMoves = update.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    handleGameState(*tab_, update);
}

bool MainWindow::gameIsRunning() const {
    return tab_->isRunning();
}

bool MainWindow::confirm(const QString& title, const QString& question, const QString& action) {
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::Cancel, this);
    QPushButton* yes = box.addButton(action, QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == yes;
}

void MainWindow::resignCurrentSide() {
    const quint64 game = tab_->gameId;
    if (!gameIsRunning() || !confirm("Resign", "Do you want to give up this game?", "Resign")) {
        return;
    }
    // Against an engine it is always the person who resigns, also while the engine thinks.
    tempo::core::Color side = tab_->state.snapshot.board.sideToMove();
    side = tab_->humanSide().value_or(side);
    if (gameIsRunning() && game == tab_->gameId) {
        tab_->gameWorker->requestResignation(side);
    }
}

void MainWindow::stopGame() {
    const quint64 game = tab_->gameId;
    if (gameIsRunning() && confirm("Stop Game", "Do you want to stop this game without a result?", "Stop Game") &&
        gameIsRunning() && game == tab_->gameId) {
        tab_->gameWorker->requestStop();
    }
}

void MainWindow::takeBack() {
    if (!tab_->tree.inGame(tab_->node)) {
        removeVariation(tab_->node);
        return;
    }
    if (tab_->managed) {
        if (tab_->state.canTakeBack) {
            QMetaObject::invokeMethod(tab_->gameWorker, "takeBack", Qt::QueuedConnection);
        }
        return;
    }
    if (tournamentShown() || tab_->isRecord() || tab_->state.snapshot.moves.empty()) {
        return;
    }

    tempo::gui::GameStateUpdate update = tab_->state;
    update.snapshot.moves.pop_back();
    tempo::core::Board board = tab_->request.startPosition.board;
    for (const tempo::match::MoveRecord& record : update.snapshot.moves) {
        board.makeMove(record.move);
    }
    update.snapshot.board = board;
    update.snapshot.result = mapBoardResult(board.result());
    update.interactive = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.legalMoves = board.legalMoves();
    handleGameState(*tab_, update);
    pushAnalysisPosition();
}

QStringList MainWindow::engineNames() const {
    QStringList names;
    for (const auto& engine : engines_) {
        names.push_back(QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name));
    }
    return names;
}

void MainWindow::startAnalysis() {
    if (engines_.empty()) {
        engineManagerAction_->trigger();
        return;
    }
    if (gameIsRunning()) {
        QMessageBox::information(
            this, "Analysis", "An engine can't help during a game. Finish the game or stop it first.");
        return;
    }

    endPractice(*tab_);

    // The engine and the number of lines of the last time. Both can be changed in the engine panel.
    const int engine = std::max(0, static_cast<int>(engineNames().indexOf(preferences_.analysisEngine)));
    analysisActive_ = true;
    engineOutputPanel_->beginAnalysis(engineNames(), engine, preferences_.analysisLines);
    boardStage_->evalBar()->clearScore();
    if (transcriptPanel_ != nullptr) {
        transcriptPanel_->clear();
    }
    tempo::gui::AnalysisStartRequest request;
    request.engine = engines_[static_cast<std::size_t>(engine)];
    request.multiPv = preferences_.analysisLines;
    analysisWorker_->beginNextSearch();
    QMetaObject::invokeMethod(
        analysisWorker_,
        "startAnalysis",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::AnalysisStartRequest, request));
    pushAnalysisPosition();
    refreshView();
}

void MainWindow::changeAnalysis(int engine, int lines) {
    if (engine >= 0 && engine < static_cast<int>(engines_.size())) {
        preferences_.analysisEngine = engineNames().at(engine);
    }
    preferences_.analysisLines = lines;
    savePreferences(*settings_, preferences_);
    if (analysisActive_) {
        startAnalysis();
    }
}

void MainWindow::stopAnalysis() {
    if (!analysisActive_) {
        return;
    }
    analysisActive_ = false;
    engineOutputPanel_->endAnalysis();
    boardWidget_->showEngineMove(std::nullopt);
    analysisSearchId_ = analysisWorker_->beginNextSearch();
    QMetaObject::invokeMethod(analysisWorker_, "stopAnalysis", Qt::QueuedConnection);
    refreshView();
}

void MainWindow::pushAnalysisPosition(bool threat) {
    if (!analysisActive_) {
        return;
    }

    analysisSearchId_ = analysisWorker_->beginNextSearch();
    analysedNode_ = tab_->node;
    newestEvaluation_ = {};
    tempo::gui::AnalysisPositionRequest request;
    request.id = analysisSearchId_;
    request.board = displayedBoard();
    request.history = displayedHistory();
    const auto passed = boardAfterPass(request.board);
    threatShown_ = threat && passed.has_value();
    if (threatShown_) {
        request.board = *passed;
        request.history.clear();
    }
    boardWidget_->showEngineMove(std::nullopt);
    engineOutputPanel_->setThreatAvailable(passed.has_value());
    engineOutputPanel_->setAnalysedPosition(request.board, threatShown_);
    if (!finishedText(request.board).isEmpty()) {
        // Engines have nothing to say about a finished game.
        const bool whiteToMove = request.board.sideToMove() == tempo::core::Color::White;
        if (request.board.isInCheck(request.board.sideToMove())) {
            boardStage_->evalBar()->setScore({tempo::engine::SearchScoreKind::Mate, whiteToMove ? -1 : 1});
        } else {
            boardStage_->evalBar()->clearScore();
        }
        return;
    }
    QMetaObject::invokeMethod(
        analysisWorker_,
        "setPosition",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::AnalysisPositionRequest, request));
}

void MainWindow::handleGameState(GameTab& tab, const tempo::gui::GameStateUpdate& update) {
    using tempo::match::GameOutcome;
    const int previousMoveCount = tab.knownMoveCount;
    const bool wasOngoing = tab.state.snapshot.result.outcome == GameOutcome::Ongoing;
    const bool wasAtGameEnd = tab.atGameEnd();
    tab.state = update;
    // The worker tells about a move before it looks for the end of the game. A mate on the board ends it only once.
    if (tab.managed && update.snapshot.result.outcome == GameOutcome::Ongoing) {
        tab.state.snapshot.result = mapBoardResult(update.snapshot.board.result());
    }
    tab.knownMoveCount = static_cast<int>(tab.state.snapshot.moves.size());
    tab.syncTree();
    if (wasAtGameEnd) {
        tab.node = tab.tree.lastGameNode();
    }

    if (tab.managed && wasOngoing && tab.state.snapshot.result.outcome != GameOutcome::Ongoing) {
        storeGame(tab);
    } else if (!tab.managed) {
        noteChange(tab);
    }

    const bool shown = &tab == tab_;
    // Of the games that go on elsewhere, only the own ones are worth a sound.
    if (shown || tab.humanSide().has_value()) {
        if (tab.knownMoveCount > previousMoveCount) {
            soundPlayer_.play(moveCue(tab.state.snapshot.moves.back().move, tab.state.snapshot.board));
        }
        if (wasOngoing && tab.state.snapshot.result.outcome != GameOutcome::Ongoing) {
            soundPlayer_.play(
                tab.state.snapshot.result.outcome == GameOutcome::Draw ? SoundCue::GameDraw : SoundCue::GameEnd);
        }
    }

    const bool ended = tab.managed && wasOngoing && tab.state.snapshot.result.outcome != GameOutcome::Ongoing &&
        tab.state.snapshot.result.termination != tempo::match::GameTermination::Stopped;
    if (!shown) {
        tab.endUnseen = tab.endUnseen || ended;
        refreshTabBar();
        return;
    }
    refreshView();
    if (ended) {
        QTimer::singleShot(0, this, [this, id = tab.id]() { showGameEnd(id); });
    }
}

void MainWindow::showGameEnd(int tabId) {
    if (tabId != tab_->id) {
        return;
    }
    QMessageBox box(
        QMessageBox::NoIcon,
        "Game Over",
        QString::fromStdString(tab_->state.snapshot.result.reason),
        QMessageBox::Close,
        this);
    QPushButton* review = engines_.empty() ? nullptr : box.addButton("Review Game", QMessageBox::ActionRole);
    box.setDefaultButton(QMessageBox::Close);
    box.exec();
    if (review != nullptr && box.clickedButton() == review) {
        startReview();
    }
}

void MainWindow::appendEngineTranscript(GameTab& tab, const QString& line) {
    if (line.isEmpty()) {
        return;
    }

    QTextCursor cursor(tab.transcript);
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(line + '\n');
    if (&tab == tab_) {
        transcriptPanel_->setTextCursor(cursor);
    }
}

void MainWindow::refreshView() {
    tab_->syncTree();
    dropOutdatedReview();

    const tempo::core::Board board = displayedBoard();
    const bool hotseatInteractive =
        tab_->managed &&
        tab_->isHotseat() &&
        tab_->atGameEnd() &&
        tab_->state.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    const bool boardInteractive =
        hotseatInteractive || canExplore() ||
        (tab_->atGameEnd() && tab_->state.interactive);
    boardWidget_->setBoard(board);
    boardWidget_->setDrawings(drawingsAt(*tab_, tab_->node));
    boardWidget_->setInteractionMode(BoardWidget::InteractionMode::Play);
    boardWidget_->setInteractive(boardInteractive);
    boardWidget_->setBoardFlipped(tab_->boardFlipped);

    if (boardInteractive) {
        if (hotseatInteractive || canExplore()) {
            boardWidget_->setLegalMoves(board.legalMoves());
        } else {
            boardWidget_->setLegalMoves(tab_->state.legalMoves);
        }
    } else {
        boardWidget_->setLegalMoves({});
    }

    if (tab_->node != tempo::pgn::GameTree::kStart) {
        boardWidget_->setLastMove(tab_->tree.node(tab_->node).move);
    } else {
        boardWidget_->setLastMove(std::nullopt);
    }
    updatePlayerStrips(board);

    if (analysisActive_) {
        modeLabel_->setText("Analysis");
    } else if (tournamentShown()) {
        modeLabel_->setText("Tournament");
    } else if (!tab_->managed) {
        modeLabel_->setText("Free board");
    } else if (tab_->humanSide().has_value()) {
        modeLabel_->setText("Game against an engine");
    } else if (tab_->request.white.kind == tempo::match::PlayerKind::Engine &&
               tab_->request.black.kind == tempo::match::PlayerKind::Engine) {
        modeLabel_->setText("Engine match");
    } else {
        modeLabel_->setText("Two players");
    }

    boardStage_->evalBar()->setFlipped(tab_->boardFlipped);
    takeBackAction_->setEnabled(
        !tab_->tree.inGame(tab_->node) ||
        (tab_->managed ? tab_->state.canTakeBack
                       : !tournamentShown() && !tab_->isRecord() && !tab_->state.snapshot.moves.empty()));
    stopGameAction_->setEnabled(gameIsRunning());
    stopTournamentAction_->setEnabled(tournamentShown() && !latestTournamentSnapshot_.finished);
    saveToDatabaseAction_->setEnabled(
        database_->isOpen() && !gameIsRunning() && !tab_->databaseId.has_value() && !tab_->state.snapshot.moves.empty());
    startAnalysisAction_->setVisible(!analysisActive_);
    stopAnalysisAction_->setVisible(analysisActive_);
    const bool atStart = tab_->node == tempo::pgn::GameTree::kStart;
    const bool atEnd = !tab_->tree.next(tab_->node).has_value();
    firstMoveAction_->setEnabled(!atStart);
    previousMoveAction_->setEnabled(!atStart);
    nextMoveAction_->setEnabled(!atEnd);
    lastMoveAction_->setEnabled(!atEnd);

    engineOutputPanel_->setAnalysisAvailable(!engines_.empty() && !gameIsRunning() && !tournamentShown());
    if (analysisActive_) {
        engineOutputPanel_->setActionButton({});
    } else if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("Add a chess engine to play against it or to analyse.");
        engineOutputPanel_->setActionButton("Add an Engine");
    } else if (tab_->state.engineTurn) {
        engineOutputPanel_->setStatusMessage("The engine is thinking...");
        engineOutputPanel_->setActionButton({});
    } else if (gameIsRunning() || tournamentShown()) {
        engineOutputPanel_->setStatusMessage("The engine's thoughts appear here while it plays.");
        engineOutputPanel_->setActionButton({});
    } else {
        engineOutputPanel_->setStatusMessage("Switch the analysis on to see who is better and what to play.");
        engineOutputPanel_->setActionButton({});
    }

    const bool personPlays = tab_->humanSide().has_value() || tab_->isHotseat();
    resignAction_->setEnabled(gameIsRunning() && personPlays);

    if (const bool playing = gameIsRunning() || tournamentShown(); playing != analysisPanel_->isPlaying()) {
        analysisPanel_->setPlaying(playing);
        fitSidePanels();
    }
    refreshReview();
    refreshPractice();
    refreshTabBar();
    updateStatus();
}

void MainWindow::updatePlayerStrips(const tempo::core::Board& board) {
    const auto fill = [&](PlayerStrip* strip, tempo::core::Color color) {
        const bool white = color == tempo::core::Color::White;
        const std::string& name = white ? tab_->request.white.name : tab_->request.black.name;
        strip->setPlayer(name.empty() ? QString(white ? "White" : "Black") : QString::fromStdString(name), color);
        strip->setMaterial(materialBalance(board, color));
    };
    using tempo::core::Color;
    fill(boardStage_->topStrip(), tab_->boardFlipped ? Color::White : Color::Black);
    fill(boardStage_->bottomStrip(), tab_->boardFlipped ? Color::Black : Color::White);
    updateClocks();
}

void MainWindow::updateClocks() {
    using tempo::core::Color;
    const tempo::match::GameSnapshot& snapshot = tab_->state.snapshot;
    const int lowTimeMs = preferences_.lowTimeWarningSeconds * 1000;
    const auto show = [&](PlayerStrip* strip, Color color, bool& alerted) {
        const tempo::match::ClockState clock = tempo::match::liveClock(snapshot, color);
        const bool low = clock.remainingMs.has_value() && *clock.remainingMs <= lowTimeMs;
        strip->setClock(clockText(clock), snapshot.clockRunningFor == color, low);
        if (low && !alerted && gameIsRunning()) {
            soundPlayer_.play(SoundCue::LowTime);
        }
        alerted = low;
    };
    // The clocks of the other games run too, and the own one can get low there.
    for (const auto& tab : tabs_) {
        const std::optional<Color> human = tab->humanSide();
        if (tab.get() == tab_ || !tab->isRunning() || !human.has_value()) {
            continue;
        }
        const std::optional<int> left = tempo::match::liveClock(tab->state.snapshot, *human).remainingMs;
        const bool low = left.has_value() && *left <= lowTimeMs;
        bool& alerted = *human == Color::White ? tab->whiteLowTimeAlerted : tab->blackLowTimeAlerted;
        if (low && !alerted) {
            soundPlayer_.play(SoundCue::LowTime);
        }
        alerted = low;
    }
    PlayerStrip* top = boardStage_->topStrip();
    PlayerStrip* bottom = boardStage_->bottomStrip();
    show(tab_->boardFlipped ? top : bottom, Color::White, tab_->whiteLowTimeAlerted);
    show(tab_->boardFlipped ? bottom : top, Color::Black, tab_->blackLowTimeAlerted);
}

void MainWindow::showError(const QString& message) {
    soundPlayer_.play(SoundCue::Error);
    updateStatus(message);
}

void MainWindow::updateStatus(const QString& message) {
    if (!message.isEmpty()) {
        statusBar()->showMessage(message, 5000);
    }

    if (tab_->state.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing) {
        if (analysisActive_) {
            stateLabel_->setText("Analysis running");
        } else if (tab_->state.engineTurn) {
            stateLabel_->setText("Engine thinking");
        } else if (!tab_->managed) {
            stateLabel_->setText(QString("%1 to move")
                .arg(displayedBoard().sideToMove() == tempo::core::Color::White ? "White" : "Black"));
        } else {
            stateLabel_->setText(QString("%1 to move")
                .arg(displayedBoard().sideToMove() == tempo::core::Color::White ? "White" : "Black"));
        }
    } else if (!tab_->state.snapshot.result.reason.empty()) {
        stateLabel_->setText(QString::fromStdString(tab_->state.snapshot.result.reason));
    } else {
        stateLabel_->setText("Ready");
    }
}

void MainWindow::rememberDrawings() {
    noteChange(*tab_);
    const auto key = std::make_pair(tab_->tree.node(tab_->node).ply, displayedBoard().zobrist());
    if (boardWidget_->drawings().empty()) {
        tab_->drawings.erase(key);
        refreshNotes();
        return;
    }
    tab_->drawings.insert_or_assign(key, boardWidget_->drawings());
    refreshNotes();
    if (!preferences_.drawingHintSeen) {
        preferences_.drawingHintSeen = true;
        savePreferences(*settings_, preferences_);
        engineOutputPanel_->setHint({});
    }
}

std::vector<tempo::pgn::Drawing> MainWindow::drawingsAt(const GameTab& tab, int node) {
    const tempo::pgn::GameTree::Node& position = tab.tree.node(node);
    const auto found = tab.drawings.find({position.ply, position.board.zobrist()});
    return found == tab.drawings.end() ? std::vector<tempo::pgn::Drawing>{} : found->second;
}

tempo::core::Board MainWindow::displayedBoard() const {
    if (tab_->practice.has_value()) {
        return tab_->practice->board();
    }
    return tab_->tree.node(tab_->node).board;
}

std::vector<tempo::core::Move> MainWindow::displayedHistory() const {
    std::vector<tempo::core::Move> history = tab_->request.startPosition.history;
    const std::vector<tempo::core::Move> moves = tab_->tree.movesTo(tab_->node);
    history.insert(history.end(), moves.begin(), moves.end());
    return history;
}

}  // namespace tempo::gui
