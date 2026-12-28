#include "gui/mainwindow.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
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
#include "gui/dialogs/engine_manager_dialog.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/dialogs/position_editor_dialog.hpp"
#include "gui/dialogs/preferences_dialog.hpp"
#include "gui/game_worker.hpp"
#include "gui/icons.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/practice_card.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/review_worker.hpp"
#include "gui/style_manager.hpp"
#include "gui/tournament_worker.hpp"
#include "gui/types.hpp"

namespace tempo::gui {
namespace {

/// Goes up when the docks change, so an arrangement saved by an older version is not forced on a new one.
constexpr int kLayoutVersion = 2;
constexpr QSize kDefaultWindowSize(1200, 780);
constexpr int kMinimumSideWidth = 300;
constexpr int kClockIntervalMs = 100;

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

}  // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      settings_(tempo::engine::openSettings()) {
    registerGuiMetaTypes();
    preferences_ = loadPreferences(*settings_);
    loadEngineRegistry();

    boardStage_ = new BoardStage(this);
    boardWidget_ = boardStage_->board();
    boardWidget_->setAccessibleName(QStringLiteral("Main chess board"));
    setCentralWidget(boardStage_);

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
    gameWorker_->beginNextGame();
    tournamentWorker_->beginNext();
    reviewWorker_->beginNext();
    for (QThread* thread : {analysisThread_, gameThread_, tournamentThread_, reviewThread_}) {
        thread->quit();
    }
    for (QThread* thread : {analysisThread_, gameThread_, tournamentThread_, reviewThread_}) {
        thread->wait();
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveWindowState();
    QMainWindow::closeEvent(event);
}

void MainWindow::createActions() {
    newGameAction_ = new QAction("New Game...", this);
    newTournamentAction_ = new QAction("New Tournament...", this);
    stopTournamentAction_ = new QAction("Stop Tournament", this);
    openPgnAction_ = new QAction("Open PGN...", this);
    exportPgnAction_ = new QAction("Export PGN...", this);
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

    newGameAction_->setShortcut(QKeySequence::New);
    preferencesAction_->setShortcut(QKeySequence::Preferences);
    flipBoardAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
    startAnalysisAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_A));
    stopAnalysisAction_->setShortcut(QKeySequence(Qt::SHIFT | Qt::CTRL | Qt::Key_A));
    resignAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    positionEditorAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    openPgnAction_->setShortcut(QKeySequence::Open);
    takeBackAction_->setShortcut(QKeySequence::Undo);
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

    const QList<QAction*> allActions = {
        newGameAction_, newTournamentAction_, stopTournamentAction_, openPgnAction_, exportPgnAction_,
        takeBackAction_, stopGameAction_,
        copyFenAction_, copyEpdAction_, positionEditorAction_, preferencesAction_,
        engineManagerAction_, startAnalysisAction_, stopAnalysisAction_, reviewAction_, resignAction_, flipBoardAction_,
        resetLayoutAction_, shortcutsAction_, firstMoveAction_, previousMoveAction_,
        nextMoveAction_, lastMoveAction_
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
    connect(stopAnalysisAction_, &QAction::triggered, this, &MainWindow::stopAnalysis);
    connect(reviewAction_, &QAction::triggered, this, &MainWindow::startReview);
    connect(resignAction_, &QAction::triggered, this, &MainWindow::resignCurrentSide);
    connect(exportPgnAction_, &QAction::triggered, this, &MainWindow::exportPgn);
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
        if (!managedGameActive_) {
            enterIdleBoardDemo(start.value().board);
            return;
        }
        auto request = currentRequest_;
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
        currentBoardFlipped_ = checked;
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
    connect(firstMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(0); });
    connect(previousMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(currentPly_ - 1); });
    connect(nextMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(currentPly_ + 1); });
    connect(lastMoveAction_, &QAction::triggered, this, [this]() {
        navigateToPly(static_cast<int>(latestGameState_.snapshot.moves.size()));
    });
}

void MainWindow::createMenus() {
    auto* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction(newGameAction_);
    fileMenu->addAction(newTournamentAction_);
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

    auto* helpMenu = menuBar()->addMenu("&Help");
    helpMenu->addAction(shortcutsAction_);
}

void MainWindow::createToolBar() {
    auto* toolbar = addToolBar("Main");
    toolbar->setObjectName("main_toolbar");
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->addAction(newGameAction_);
    toolbar->addAction(newTournamentAction_);
    toolbar->addAction(engineManagerAction_);
    toolbar->addSeparator();
    toolbar->addAction(startAnalysisAction_);
    toolbar->addAction(stopAnalysisAction_);
    toolbar->addAction(resignAction_);

    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addAction(flipBoardAction_);
    toolbar->addAction(preferencesAction_);
}

void MainWindow::updateIcons() {
    const StyleTokens tokens = currentStyleTokens();
    const std::pair<QAction*, UiIcon> icons[] = {
        {newGameAction_, UiIcon::NewGame},
        {newTournamentAction_, UiIcon::Tournament},
        {engineManagerAction_, UiIcon::Engine},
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
    auto* moveDock = new QDockWidget("Moves", this);
    moveDock->setObjectName("move_list_dock");
    moveDock->installEventFilter(this);
    moveDock_ = moveDock;
    moveListPanel_ = new MoveListPanel(moveDock);
    moveListPanel_->setNavigationActions({firstMoveAction_, previousMoveAction_, nextMoveAction_, lastMoveAction_});
    moveDock->setWidget(moveListPanel_);
    addDockWidget(Qt::RightDockWidgetArea, moveDock);
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(moveDock->toggleViewAction());
    }

    auto* engineDock = new QDockWidget("Engine", this);
    engineDock->setObjectName("engine_output_dock");
    engineOutputPanel_ = new EngineOutputPanel(engineDock);
    engineDock->setWidget(engineOutputPanel_);
    addDockWidget(Qt::RightDockWidgetArea, engineDock);
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(engineDock->toggleViewAction());
    }

    auto* transcriptDock = new QDockWidget("Engine Transcript", this);
    transcriptDock->setObjectName("engine_transcript_dock");
    transcriptPanel_ = new QTextEdit(transcriptDock);
    transcriptPanel_->setReadOnly(true);
    transcriptPanel_->setLineWrapMode(QTextEdit::NoWrap);
    transcriptPanel_->document()->setMaximumBlockCount(2000);
    transcriptPanel_->setPlaceholderText("Raw engine stdin/stdout/stderr will appear here while engines run.");
    transcriptDock->setWidget(transcriptPanel_);
    addDockWidget(Qt::RightDockWidgetArea, transcriptDock);
    tabifyDockWidget(engineDock, transcriptDock);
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
    tabifyDockWidget(engineDock, tournamentDock);
    tournamentDock->hide();
    tournamentDock_ = tournamentDock;
    if (viewMenu_ != nullptr) {
        viewMenu_->addAction(tournamentDock->toggleViewAction());
    }

    connect(moveListPanel_, &MoveListPanel::plySelected, this, &MainWindow::navigateToPly);
    connect(moveListPanel_, &MoveListPanel::reviewRequested, this, &MainWindow::startReview);
    connect(moveListPanel_, &MoveListPanel::reviewStopped, this, &MainWindow::stopReview);
    connect(moveListPanel_, &MoveListPanel::practiceRequested, this, &MainWindow::startPractice);
    PracticeCard* practiceCard = moveListPanel_->practiceCard();
    connect(practiceCard, &PracticeCard::hintRequested, this, [this]() {
        practice_->giveHint();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::answerRequested, this, [this]() {
        practice_->showAnswer();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::nextRequested, this, [this]() {
        practice_->next();
        showPractice();
    });
    connect(practiceCard, &PracticeCard::closeRequested, this, [this]() { navigateToPly(currentPly_); });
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
    gameThread_ = new QThread(this);
    gameWorker_ = new GameWorker;
    gameWorker_->moveToThread(gameThread_);
    connect(gameThread_, &QThread::finished, gameWorker_, &QObject::deleteLater);
    connect(gameWorker_, &GameWorker::stateUpdated, this, [this](const tempo::gui::GameStateUpdate& update) {
        // A game that was left can still send its end.
        if (managedGameActive_ && update.gameId == gameId_) {
            handleGameState(update);
        }
    }, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::engineOutputUpdated, this, [this](const tempo::gui::EngineOutputLine& line) {
        if (!analysisActive_ && line.searchId == gameId_) {
            engineOutputPanel_->updateLine(line);
        }
    }, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::engineTranscriptLine, this, &MainWindow::appendEngineTranscript, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::errorMessage, this, &MainWindow::showError, Qt::QueuedConnection);
    gameThread_->start();

    tournamentThread_ = new QThread(this);
    tournamentWorker_ = new TournamentWorker;
    tournamentWorker_->moveToThread(tournamentThread_);
    connect(tournamentThread_, &QThread::finished, tournamentWorker_, &QObject::deleteLater);
    connect(tournamentWorker_, &TournamentWorker::snapshotUpdated, this, &MainWindow::handleTournamentSnapshot, Qt::QueuedConnection);
    connect(tournamentWorker_, &TournamentWorker::gameUpdated, this, &MainWindow::handleLiveTournamentGame, Qt::QueuedConnection);
    connect(tournamentWorker_, &TournamentWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    tournamentThread_->start();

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
        }
    }, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::engineTranscriptLine, this, &MainWindow::appendEngineTranscript, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::errorMessage, this, [this](const QString& message) {
        stopAnalysis();
        showError(message);
    }, Qt::QueuedConnection);
    analysisThread_->start();

    reviewThread_ = new QThread(this);
    reviewWorker_ = new ReviewWorker;
    reviewWorker_->moveToThread(reviewThread_);
    connect(reviewThread_, &QThread::finished, reviewWorker_, &QObject::deleteLater);
    connect(reviewWorker_, &ReviewWorker::positionReviewed, this, &MainWindow::addReviewedPosition, Qt::QueuedConnection);
    connect(reviewWorker_, &ReviewWorker::failed, this, [this](quint64 reviewId, const QString& message) {
        if (reviewId != reviewId_) {
            return;
        }
        if (practice_.has_value()) {
            endPractice();
            refreshView();
        } else if (reviewRunning_) {
            stopReview();
        }
        showError(message);
    }, Qt::QueuedConnection);
    reviewThread_->start();

    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(kClockIntervalMs);
    connect(clockTimer_, &QTimer::timeout, this, &MainWindow::updateClocks);
    clockTimer_->start();

    connect(boardWidget_, &BoardWidget::moveRequested, this, [this](const tempo::core::Move& move, bool) {
        if (practice_.has_value()) {
            tryPracticeMove(move);
            return;
        }
        if (!latestPlySelected()) {
            showError("Go to the latest move to continue the game");
            return;
        }
        if (!managedGameActive_) {
            applyDemoMove(move);
            return;
        }
        const bool hotseatGame = currentGameIsHotseat();
        if (!latestGameState_.interactive && !hotseatGame) {
            showError("The engine is to move");
            return;
        }
        applyOptimisticManagedMove(move);
        QMetaObject::invokeMethod(
            gameWorker_,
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
    // The board gets the width it can use, and the panels get the rest.
    const int free = width() - boardStage_->widthForStageHeight(boardStage_->height());
    fittedWindowSize_ = {};
    resizeDocks({moveDock_}, {std::max(kMinimumSideWidth, free)}, Qt::Horizontal);
    QTimer::singleShot(0, this, [this]() {
        fittedSideWidth_ = moveDock_->width();
        fittedWindowSize_ = size();
    });
}

void MainWindow::resetSidePanels() {
    sideWidthChosen_ = false;
    fitSidePanels();
    if (auto* engineDock = findChild<QDockWidget*>(QStringLiteral("engine_output_dock"))) {
        resizeDocks({moveDock_, engineDock}, {3, 2}, Qt::Vertical);
    }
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
    if (!currentGameHasSingleHuman()) {
        currentBoardFlipped_ = preferences_.boardFlipped;
    }
    flipBoardAction_->setChecked(currentBoardFlipped_);
    boardWidget_->setBoardFlipped(currentBoardFlipped_);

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
        previousMoveAction_, nextMoveAction_, lastMoveAction_, exportPgnAction_,
        copyFenAction_, copyEpdAction_, resetLayoutAction_
    };
    for (QAction* action : actions) {
        if (action->shortcut().isEmpty()) {
            continue;
        }
        form->addRow(action->shortcut().toString(QKeySequence::NativeText), new QLabel(action->text(), dialog));
    }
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

void MainWindow::leaveCurrentGame() {
    endPractice();
    reviewId_ = reviewWorker_->beginNext();
    reviewRunning_ = false;
    review_ = {};
    stopAnalysis();
    gameId_ = gameWorker_->beginNextGame();
    tournamentWorker_->beginNext();
    managedGameActive_ = false;
    tournamentMode_ = false;
    latestTournamentSnapshot_ = {};
    tournamentPanel_->setSnapshot(latestTournamentSnapshot_);
    tournamentDock_->hide();
    liveTournamentGames_.clear();
    followedGameId_ = -1;
    selectedTournamentGameIndex_ = -1;
    latestGameState_ = {};
    importedGame_.reset();
    drawings_.clear();
}

void MainWindow::startGame(const tempo::gui::GameStartRequest& request) {
    leaveCurrentGame();
    managedGameActive_ = true;
    currentRequest_ = request;
    currentRequest_.id = gameId_;
    latestGameState_.snapshot.board = request.startPosition.board;
    currentPly_ = 0;
    lastObservedMoveCount_ = 0;
    whiteLowTimeAlerted_ = false;
    blackLowTimeAlerted_ = false;
    gameEndPromptShown_ = false;
    engineOutputPanel_->clearLines();
    if (transcriptPanel_ != nullptr) {
        transcriptPanel_->clear();
    }

    tempo::core::Color humanSide = tempo::core::Color::White;
    if (currentGameHasSingleHuman(&humanSide)) {
        currentBoardFlipped_ = humanSide == tempo::core::Color::Black;
    } else {
        currentBoardFlipped_ = preferences_.boardFlipped;
    }
    flipBoardAction_->setChecked(currentBoardFlipped_);
    boardWidget_->setBoardFlipped(currentBoardFlipped_);

    QMetaObject::invokeMethod(
        gameWorker_,
        "startGame",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::GameStartRequest, currentRequest_));
    refreshView();
    soundPlayer_.play(SoundCue::GameStart);
}

void MainWindow::enterIdleBoardDemo(const tempo::core::Board& board) {
    leaveCurrentGame();
    currentPly_ = 0;
    lastObservedMoveCount_ = 0;
    gameEndPromptShown_ = false;
    currentRequest_.white = {tempo::match::PlayerKind::Human, "White", std::nullopt};
    currentRequest_.black = {tempo::match::PlayerKind::Human, "Black", std::nullopt};
    currentRequest_.timeControl = {};
    currentRequest_.startPosition.board = board;
    currentRequest_.startPosition.history.clear();
    currentRequest_.startPosition.openingSource = "Board Demo";
    latestGameState_ = {};
    latestGameState_.snapshot.board = board;
    latestGameState_.snapshot.openingSource = currentRequest_.startPosition.openingSource;
    latestGameState_.snapshot.result = mapBoardResult(board.result());
    latestGameState_.interactive =
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    latestGameState_.engineTurn = false;
    latestGameState_.legalMoves = latestGameState_.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    currentBoardFlipped_ = preferences_.boardFlipped;
    flipBoardAction_->setChecked(currentBoardFlipped_);
    engineOutputPanel_->clearLines();
    refreshView();
}

void MainWindow::applyDemoMove(const tempo::core::Move& move) {
    tempo::core::Board board = displayedBoard();
    if (!board.isLegal(move)) {
        showError("That move is not legal in the current position");
        return;
    }

    tempo::gui::GameStateUpdate update = latestGameState_;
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
    update.snapshot.openingSource = currentRequest_.startPosition.openingSource;
    update.interactive = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.engineTurn = false;
    update.legalMoves = update.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    handleGameState(update);
    pushAnalysisPosition();
}

void MainWindow::applyOptimisticManagedMove(const tempo::core::Move& move) {
    tempo::core::Board board = displayedBoard();
    if (!board.isLegal(move)) {
        return;
    }

    tempo::gui::GameStateUpdate update = latestGameState_;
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
    update.snapshot.whiteClock = tempo::match::liveClock(latestGameState_.snapshot, tempo::core::Color::White);
    update.snapshot.blackClock = tempo::match::liveClock(latestGameState_.snapshot, tempo::core::Color::Black);
    update.snapshot.takenAt = std::chrono::steady_clock::now();
    update.snapshot.clockRunningFor.reset();
    if (update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing) {
        update.snapshot.clockRunningFor = board.sideToMove();
    }
    update.canTakeBack = false;

    const bool whiteHuman = currentRequest_.white.kind == tempo::match::PlayerKind::Human;
    const bool blackHuman = currentRequest_.black.kind == tempo::match::PlayerKind::Human;
    const bool sideToMoveHuman =
        board.sideToMove() == tempo::core::Color::White ? whiteHuman : blackHuman;
    const bool sideToMoveEngine =
        board.sideToMove() == tempo::core::Color::White
            ? currentRequest_.white.kind == tempo::match::PlayerKind::Engine
            : currentRequest_.black.kind == tempo::match::PlayerKind::Engine;

    const bool ongoing = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.interactive = ongoing && sideToMoveHuman;
    update.engineTurn = ongoing && sideToMoveEngine;
    update.legalMoves = update.interactive ? board.legalMoves() : std::vector<tempo::core::Move>{};
    handleGameState(update);
}

bool MainWindow::gameIsRunning() const {
    return managedGameActive_ && latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
}

bool MainWindow::confirm(const QString& title, const QString& question, const QString& action) {
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::Cancel, this);
    QPushButton* yes = box.addButton(action, QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == yes;
}

void MainWindow::resignCurrentSide() {
    const quint64 game = gameId_;
    if (!gameIsRunning() || !confirm("Resign", "Do you want to give up this game?", "Resign")) {
        return;
    }
    // Against an engine it is always the person who resigns, also while the engine thinks.
    tempo::core::Color side = latestGameState_.snapshot.board.sideToMove();
    static_cast<void>(currentGameHasSingleHuman(&side));
    if (gameIsRunning() && game == gameId_) {
        gameWorker_->requestResignation(side);
    }
}

void MainWindow::stopGame() {
    const quint64 game = gameId_;
    if (gameIsRunning() && confirm("Stop Game", "Do you want to stop this game without a result?", "Stop Game") &&
        gameIsRunning() && game == gameId_) {
        gameWorker_->requestStop();
    }
}

void MainWindow::takeBack() {
    if (managedGameActive_) {
        if (latestGameState_.canTakeBack) {
            QMetaObject::invokeMethod(gameWorker_, "takeBack", Qt::QueuedConnection);
        }
        return;
    }
    if (tournamentMode_ || latestGameState_.snapshot.moves.empty()) {
        return;
    }

    tempo::gui::GameStateUpdate update = latestGameState_;
    update.snapshot.moves.pop_back();
    tempo::core::Board board = currentRequest_.startPosition.board;
    for (const tempo::match::MoveRecord& record : update.snapshot.moves) {
        board.makeMove(record.move);
    }
    update.snapshot.board = board;
    update.snapshot.result = mapBoardResult(board.result());
    update.interactive = update.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    update.legalMoves = board.legalMoves();
    handleGameState(update);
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

    endPractice();

    // The engine and the number of lines of the last time. Both can be changed in the engine panel.
    const int engine = std::max(0, static_cast<int>(engineNames().indexOf(preferences_.analysisEngine)));
    analysisActive_ = true;
    engineOutputPanel_->beginAnalysis(engineNames(), engine, preferences_.analysisLines);
    boardStage_->evalBar()->clearScore();
    const auto& options = engines_[static_cast<std::size_t>(engine)].advertisedOptions;
    engineOutputPanel_->setSeveralLinesPossible(
        options.empty() || std::any_of(options.begin(), options.end(), [](const auto& option) {
            return option.name == "MultiPV";
        }));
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

void MainWindow::handleGameState(const tempo::gui::GameStateUpdate& update) {
    const int previousMoveCount = lastObservedMoveCount_;
    const tempo::gui::GameStateUpdate previousState = latestGameState_;
    const bool wasAtLatestPly = currentPly_ == previousMoveCount;
    latestGameState_ = update;
    lastObservedMoveCount_ = static_cast<int>(latestGameState_.snapshot.moves.size());
    if (wasAtLatestPly) {
        currentPly_ = lastObservedMoveCount_;
    }

    if (lastObservedMoveCount_ > previousMoveCount && !latestGameState_.snapshot.moves.empty()) {
        const tempo::match::MoveRecord& lastRecord =
            latestGameState_.snapshot.moves.back();
        if (latestGameState_.snapshot.board.isInCheck(latestGameState_.snapshot.board.sideToMove())) {
            soundPlayer_.play(SoundCue::Check);
        } else if (tempo::core::isCaptureMove(lastRecord.move)) {
            soundPlayer_.play(SoundCue::Capture);
        } else {
            soundPlayer_.play(SoundCue::Move);
        }
    }

    if (previousState.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
        latestGameState_.snapshot.result.outcome != tempo::match::GameOutcome::Ongoing) {
        soundPlayer_.play(
            latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Draw
                ? SoundCue::GameDraw
                : SoundCue::GameEnd);
    }
    refreshView();

    if (managedGameActive_ &&
        !gameEndPromptShown_ &&
        previousState.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
        latestGameState_.snapshot.result.outcome != tempo::match::GameOutcome::Ongoing) {
        gameEndPromptShown_ = true;
        if (latestGameState_.snapshot.result.termination != tempo::match::GameTermination::Stopped) {
            QTimer::singleShot(0, this, &MainWindow::showGameEnd);
        }
    }
}

void MainWindow::showGameEnd() {
    QMessageBox box(
        QMessageBox::NoIcon,
        "Game Over",
        QString::fromStdString(latestGameState_.snapshot.result.reason),
        QMessageBox::Close,
        this);
    QPushButton* review = engines_.empty() ? nullptr : box.addButton("Review Game", QMessageBox::ActionRole);
    box.setDefaultButton(QMessageBox::Close);
    box.exec();
    if (review != nullptr && box.clickedButton() == review) {
        startReview();
    }
}

void MainWindow::appendEngineTranscript(const QString& line) {
    if (transcriptPanel_ == nullptr || line.isEmpty()) {
        return;
    }

    QTextCursor cursor = transcriptPanel_->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(line + '\n');
    transcriptPanel_->setTextCursor(cursor);
}

void MainWindow::refreshView() {
    rebuildHistory();
    dropOutdatedReview();
    if (history_.empty()) {
        return;
    }

    const tempo::core::Board board = displayedBoard();
    const bool hotseatInteractive =
        managedGameActive_ &&
        currentGameIsHotseat() &&
        latestPlySelected() &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    const bool boardInteractive =
        hotseatInteractive ||
        (latestPlySelected() && latestGameState_.interactive);
    boardWidget_->setBoard(board);
    boardWidget_->setDrawings(drawingsAt(currentPly_));
    boardWidget_->setInteractionMode(BoardWidget::InteractionMode::Play);
    boardWidget_->setInteractive(boardInteractive);
    boardWidget_->setBoardFlipped(currentBoardFlipped_);

    if (boardInteractive) {
        if (hotseatInteractive) {
            boardWidget_->setLegalMoves(board.legalMoves());
        } else {
            boardWidget_->setLegalMoves(latestGameState_.legalMoves);
        }
    } else {
        boardWidget_->setLegalMoves({});
    }

    if (currentPly_ > 0 && currentPly_ <= static_cast<int>(latestGameState_.snapshot.moves.size())) {
        boardWidget_->setLastMove(latestGameState_.snapshot.moves[static_cast<std::size_t>(currentPly_ - 1)].move);
    } else {
        boardWidget_->setLastMove(std::nullopt);
    }
    updatePlayerStrips(board);

    moveListPanel_->setMoves(latestGameState_.snapshot.moves);

    if (analysisActive_) {
        modeLabel_->setText("Analysis");
    } else if (tournamentMode_) {
        modeLabel_->setText("Tournament");
    } else if (!managedGameActive_) {
        modeLabel_->setText("Free board");
    } else if (currentGameHasSingleHuman()) {
        modeLabel_->setText("Game against an engine");
    } else if (currentRequest_.white.kind == tempo::match::PlayerKind::Engine &&
               currentRequest_.black.kind == tempo::match::PlayerKind::Engine) {
        modeLabel_->setText("Engine match");
    } else {
        modeLabel_->setText("Two players");
    }

    boardStage_->evalBar()->setFlipped(currentBoardFlipped_);
    takeBackAction_->setEnabled(
        managedGameActive_ ? latestGameState_.canTakeBack
                           : !tournamentMode_ && !latestGameState_.snapshot.moves.empty());
    stopGameAction_->setEnabled(gameIsRunning());
    stopTournamentAction_->setEnabled(tournamentMode_ && !latestTournamentSnapshot_.finished);
    startAnalysisAction_->setVisible(!analysisActive_);
    stopAnalysisAction_->setVisible(analysisActive_);
    const int moveCount = static_cast<int>(latestGameState_.snapshot.moves.size());
    firstMoveAction_->setEnabled(currentPly_ > 0);
    previousMoveAction_->setEnabled(currentPly_ > 0);
    nextMoveAction_->setEnabled(currentPly_ < moveCount);
    lastMoveAction_->setEnabled(currentPly_ < moveCount);

    engineOutputPanel_->setAnalysisAvailable(!engines_.empty() && !gameIsRunning() && !tournamentMode_);
    if (analysisActive_) {
        engineOutputPanel_->setActionButton({});
    } else if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("Add a chess engine to play against it or to analyse.");
        engineOutputPanel_->setActionButton("Add an Engine");
    } else if (latestGameState_.engineTurn) {
        engineOutputPanel_->setStatusMessage("The engine is thinking...");
        engineOutputPanel_->setActionButton({});
    } else if (gameIsRunning() || tournamentMode_) {
        engineOutputPanel_->setStatusMessage("The engine's thoughts appear here while it plays.");
        engineOutputPanel_->setActionButton({});
    } else {
        engineOutputPanel_->setStatusMessage("Switch the analysis on to see who is better and what to play.");
        engineOutputPanel_->setActionButton({});
    }

    const bool personPlays = currentGameHasSingleHuman() || currentGameIsHotseat();
    resignAction_->setEnabled(gameIsRunning() && personPlays);

    refreshReview();
    refreshPractice();
    updateStatus();
}

void MainWindow::updatePlayerStrips(const tempo::core::Board& board) {
    const auto fill = [&](PlayerStrip* strip, tempo::core::Color color) {
        const bool white = color == tempo::core::Color::White;
        const std::string& name = white ? currentRequest_.white.name : currentRequest_.black.name;
        strip->setPlayer(name.empty() ? QString(white ? "White" : "Black") : QString::fromStdString(name), color);
        strip->setMaterial(materialBalance(board, color));
    };
    using tempo::core::Color;
    fill(boardStage_->topStrip(), currentBoardFlipped_ ? Color::White : Color::Black);
    fill(boardStage_->bottomStrip(), currentBoardFlipped_ ? Color::Black : Color::White);
    updateClocks();
}

void MainWindow::updateClocks() {
    using tempo::core::Color;
    const tempo::match::GameSnapshot& snapshot = latestGameState_.snapshot;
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
    PlayerStrip* top = boardStage_->topStrip();
    PlayerStrip* bottom = boardStage_->bottomStrip();
    show(currentBoardFlipped_ ? top : bottom, Color::White, whiteLowTimeAlerted_);
    show(currentBoardFlipped_ ? bottom : top, Color::Black, blackLowTimeAlerted_);
}

void MainWindow::rebuildHistory() {
    history_.clear();
    history_.push_back(currentRequest_.startPosition.board);
    tempo::core::Board board = currentRequest_.startPosition.board;
    for (const auto& record : latestGameState_.snapshot.moves) {
        board.makeMove(record.move);
        history_.push_back(board);
    }
    currentPly_ = std::clamp(currentPly_, 0, static_cast<int>(history_.size()) - 1);
}

void MainWindow::navigateToPly(int ply) {
    endPractice();
    const int previousPly = currentPly_;
    currentPly_ = std::clamp(ply, 0, static_cast<int>(latestGameState_.snapshot.moves.size()));
    refreshView();
    if (currentPly_ > previousPly && currentPly_ > 0 &&
        currentPly_ <= static_cast<int>(latestGameState_.snapshot.moves.size())) {
        const tempo::match::MoveRecord& record =
            latestGameState_.snapshot.moves[static_cast<std::size_t>(currentPly_ - 1)];
        const tempo::core::Board boardAfterMove = displayedBoard();
        if (boardAfterMove.isInCheck(boardAfterMove.sideToMove())) {
            soundPlayer_.play(SoundCue::Check);
        } else if (tempo::core::isCaptureMove(record.move)) {
            soundPlayer_.play(SoundCue::Capture);
        } else {
            soundPlayer_.play(SoundCue::Move);
        }
    }
    pushAnalysisPosition();
}

void MainWindow::showError(const QString& message) {
    soundPlayer_.play(SoundCue::Error);
    updateStatus(message);
}

void MainWindow::updateStatus(const QString& message) {
    if (!message.isEmpty()) {
        statusBar()->showMessage(message, 5000);
    }

    if (latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing) {
        if (analysisActive_) {
            stateLabel_->setText("Analysis running");
        } else if (latestGameState_.engineTurn) {
            stateLabel_->setText("Engine thinking");
        } else if (!managedGameActive_) {
            stateLabel_->setText(QString("%1 to move")
                .arg(displayedBoard().sideToMove() == tempo::core::Color::White ? "White" : "Black"));
        } else {
            stateLabel_->setText(QString("%1 to move")
                .arg(displayedBoard().sideToMove() == tempo::core::Color::White ? "White" : "Black"));
        }
    } else if (!latestGameState_.snapshot.result.reason.empty()) {
        stateLabel_->setText(QString::fromStdString(latestGameState_.snapshot.result.reason));
    } else {
        stateLabel_->setText("Ready");
    }
}

void MainWindow::rememberDrawings() {
    const auto key = std::make_pair(currentPly_, displayedBoard().zobrist());
    if (boardWidget_->drawings().empty()) {
        drawings_.erase(key);
        return;
    }
    drawings_.insert_or_assign(key, boardWidget_->drawings());
    if (!preferences_.drawingHintSeen) {
        preferences_.drawingHintSeen = true;
        savePreferences(*settings_, preferences_);
        engineOutputPanel_->setHint({});
    }
}

std::vector<tempo::pgn::Drawing> MainWindow::drawingsAt(int ply) const {
    const auto found = drawings_.find({ply, history_[static_cast<std::size_t>(ply)].zobrist()});
    return found == drawings_.end() ? std::vector<tempo::pgn::Drawing>{} : found->second;
}

tempo::core::Board MainWindow::displayedBoard() const {
    if (practice_.has_value()) {
        return practice_->board();
    }
    if (history_.empty()) {
        return currentRequest_.startPosition.board;
    }
    return history_[static_cast<std::size_t>(currentPly_)];
}

std::vector<tempo::core::Move> MainWindow::displayedHistory() const {
    std::vector<tempo::core::Move> history = currentRequest_.startPosition.history;
    history.reserve(history.size() + static_cast<std::size_t>(currentPly_));
    for (int index = 0; index < currentPly_; ++index) {
        history.push_back(latestGameState_.snapshot.moves[static_cast<std::size_t>(index)].move);
    }
    return history;
}

bool MainWindow::currentGameHasSingleHuman(tempo::core::Color* humanSide) const {
    const bool whiteHuman = currentRequest_.white.kind == tempo::match::PlayerKind::Human;
    const bool blackHuman = currentRequest_.black.kind == tempo::match::PlayerKind::Human;
    if (whiteHuman == blackHuman) {
        return false;
    }

    if (humanSide != nullptr) {
        *humanSide = whiteHuman ? tempo::core::Color::White : tempo::core::Color::Black;
    }
    return true;
}

bool MainWindow::currentGameIsHotseat() const {
    return currentRequest_.white.kind == tempo::match::PlayerKind::Human &&
        currentRequest_.black.kind == tempo::match::PlayerKind::Human;
}

bool MainWindow::latestPlySelected() const {
    return currentPly_ == static_cast<int>(latestGameState_.snapshot.moves.size());
}

}  // namespace tempo::gui
