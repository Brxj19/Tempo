#include "gui/mainwindow.hpp"

#include <algorithm>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QSettings>
#include <QStatusBar>
#include <QStyleHints>
#include <QTextEdit>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "engine/option.hpp"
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
#include "gui/dialogs/new_tournament_dialog.hpp"
#include "gui/dialogs/position_editor_dialog.hpp"
#include "gui/dialogs/preferences_dialog.hpp"
#include "gui/game_worker.hpp"
#include "gui/icons.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/style_manager.hpp"
#include "gui/tournament_worker.hpp"
#include "gui/types.hpp"
#include "pgn/pgn.hpp"

namespace tempo::gui {
namespace {

/// Goes up when the docks change, so an arrangement saved by an older version is not forced on a new one.
constexpr int kLayoutVersion = 2;
constexpr QSize kDefaultWindowSize(1200, 780);
constexpr int kMinimumSideWidth = 300;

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
      settings_(new QSettings("OpenAI", "Tempo", this)) {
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
    if (analysisWorker_ != nullptr) {
        QMetaObject::invokeMethod(analysisWorker_, "stopAnalysis", Qt::QueuedConnection);
    }
    if (gameWorker_ != nullptr) {
        QMetaObject::invokeMethod(gameWorker_, "stopGame", Qt::QueuedConnection);
    }
    if (tournamentWorker_ != nullptr) {
        QMetaObject::invokeMethod(tournamentWorker_, "stopTournament", Qt::QueuedConnection);
    }

    if (analysisThread_ != nullptr) {
        analysisThread_->quit();
        analysisThread_->wait();
    }
    if (tournamentThread_ != nullptr) {
        tournamentThread_->quit();
        tournamentThread_->wait();
    }
    if (gameThread_ != nullptr) {
        gameThread_->quit();
        gameThread_->wait();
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
    exportPgnAction_ = new QAction("Export PGN...", this);
    copyFenAction_ = new QAction("Copy FEN", this);
    copyEpdAction_ = new QAction("Copy EPD", this);
    positionEditorAction_ = new QAction("Position Editor...", this);
    preferencesAction_ = new QAction("Preferences...", this);
    engineManagerAction_ = new QAction("Engine Manager...", this);
    startAnalysisAction_ = new QAction("Start Analysis...", this);
    stopAnalysisAction_ = new QAction("Stop Analysis", this);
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
    exportPgnAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    copyFenAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
    copyEpdAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    resetLayoutAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    shortcutsAction_->setShortcuts({QKeySequence(Qt::Key_Question), QKeySequence::HelpContents});
    firstMoveAction_->setShortcut(QKeySequence(Qt::Key_Home));
    previousMoveAction_->setShortcut(QKeySequence(Qt::Key_Left));
    nextMoveAction_->setShortcut(QKeySequence(Qt::Key_Right));
    lastMoveAction_->setShortcut(QKeySequence(Qt::Key_End));

    const QList<QAction*> allActions = {
        newGameAction_, newTournamentAction_, stopTournamentAction_, exportPgnAction_,
        copyFenAction_, copyEpdAction_, positionEditorAction_, preferencesAction_,
        engineManagerAction_, startAnalysisAction_, stopAnalysisAction_, resignAction_, flipBoardAction_,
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
        if (tournamentWorker_ != nullptr) {
            QMetaObject::invokeMethod(tournamentWorker_, "stopTournament", Qt::QueuedConnection);
        }
    });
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
    fileMenu->addAction(stopTournamentAction_);
    fileMenu->addAction(exportPgnAction_);
    fileMenu->addAction(copyFenAction_);
    fileMenu->addAction(copyEpdAction_);
    fileMenu->addSeparator();
    fileMenu->addAction("Quit", this, &QWidget::close);

    auto* enginesMenu = menuBar()->addMenu("&Engines");
    enginesMenu->addAction(engineManagerAction_);
    enginesMenu->addAction(startAnalysisAction_);
    enginesMenu->addAction(stopAnalysisAction_);
    enginesMenu->addAction(resignAction_);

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
    connect(moveListPanel_, &MoveListPanel::newGameRequested, this, &MainWindow::launchNewGameDialog);
    connect(tournamentPanel_, &TournamentPanel::completedGameSelected, this, &MainWindow::showCompletedTournamentGame);
    connect(engineOutputPanel_, &EngineOutputPanel::actionRequested, this, [this]() {
        if (analysisActive_) {
            stopAnalysisAction_->trigger();
        } else if (engines_.empty()) {
            engineManagerAction_->trigger();
        } else {
            startAnalysisAction_->trigger();
        }
    });
}

void MainWindow::createWorkers() {
    gameThread_ = new QThread(this);
    gameWorker_ = new GameWorker;
    gameWorker_->moveToThread(gameThread_);
    connect(gameThread_, &QThread::finished, gameWorker_, &QObject::deleteLater);
    connect(gameWorker_, &GameWorker::stateUpdated, this, &MainWindow::handleGameState, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::engineOutputUpdated, this, [this](const tempo::gui::EngineOutputLine& line) {
        if (!analysisActive_) {
            engineOutputPanel_->updateLine(line);
        }
    }, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::engineTranscriptLine, this, &MainWindow::appendEngineTranscript, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    connect(gameWorker_, &GameWorker::pgnExported, this, [this](const QString&) {
        updateStatus("PGN exported");
    }, Qt::QueuedConnection);
    gameThread_->start();

    tournamentThread_ = new QThread(this);
    tournamentWorker_ = new TournamentWorker;
    tournamentWorker_->moveToThread(tournamentThread_);
    connect(tournamentThread_, &QThread::finished, tournamentWorker_, &QObject::deleteLater);
    connect(tournamentWorker_, &TournamentWorker::snapshotUpdated, this, &MainWindow::handleTournamentSnapshot, Qt::QueuedConnection);
    connect(tournamentWorker_, &TournamentWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    tournamentThread_->start();

    analysisThread_ = new QThread(this);
    analysisWorker_ = new AnalysisWorker;
    analysisWorker_->moveToThread(analysisThread_);
    connect(analysisThread_, &QThread::finished, analysisWorker_, &QObject::deleteLater);
    connect(analysisWorker_, &AnalysisWorker::engineOutputUpdated, this, [this](const tempo::gui::EngineOutputLine& line) {
        if (analysisActive_) {
            engineOutputPanel_->updateLine(line);
            if (line.multiPv == 1 && line.whiteScore.has_value()) {
                boardStage_->evalBar()->setScore(*line.whiteScore);
            }
        }
    }, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::engineTranscriptLine, this, &MainWindow::appendEngineTranscript, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    analysisThread_->start();

    connect(boardWidget_, &BoardWidget::moveRequested, this, [this](const tempo::core::Move& move, bool viaDrag) {
        if (!latestPlySelected()) {
            updateStatus("Navigate to the latest move to continue playing");
            return;
        }
        suppressNextBoardAnimation_ = viaDrag;
        if (!managedGameActive_) {
            applyDemoMove(move);
            return;
        }
        const bool hotseatGame = currentGameIsHotseat();
        if (!latestGameState_.interactive && !hotseatGame) {
            updateStatus("Wait for the engine or stop analysis before moving");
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
        positionEditorAction_, preferencesAction_, flipBoardAction_, firstMoveAction_,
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
        updateStatus(QString::fromStdString(loaded.error()));
        return;
    }
    engines_ = loaded.value();
}

void MainWindow::saveEngineRegistry() {
    std::string errorMessage;
    if (!tempo::engine::EngineRegistry::save(engines_, engineRegistryPath(*settings_).toStdString(), &errorMessage)) {
        updateStatus(QString::fromStdString(errorMessage));
    }
}

void MainWindow::launchNewGameDialog() {
    stopAnalysis();
    tournamentMode_ = false;
    latestTournamentSnapshot_ = {};
    selectedTournamentGameIndex_ = -1;
    if (tournamentWorker_ != nullptr) {
        QMetaObject::invokeMethod(tournamentWorker_, "stopTournament", Qt::QueuedConnection);
    }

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

void MainWindow::launchNewTournamentDialog() {
    stopAnalysis();
    if (gameWorker_ != nullptr) {
        QMetaObject::invokeMethod(gameWorker_, "stopGame", Qt::QueuedConnection);
    }

    NewTournamentDialog dialog(preferences_, engines_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto config = dialog.buildConfig();
    if (!config.hasValue()) {
        return;
    }

    tournamentMode_ = true;
    managedGameActive_ = false;
    latestTournamentSnapshot_ = {};
    latestGameState_ = {};
    selectedTournamentGameIndex_ = -1;
    history_.clear();
    boardWidget_->setLegalMoves({});
    moveListPanel_->setMoves({});
    engineOutputPanel_->clearLines();
    if (transcriptPanel_ != nullptr) {
        transcriptPanel_->clear();
    }

    tempo::gui::TournamentStartRequest request;
    request.config = config.value();
    QMetaObject::invokeMethod(
        tournamentWorker_,
        "startTournament",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::TournamentStartRequest, request));
    tournamentDock_->show();
    tournamentDock_->raise();
    resizeDocks({moveDock_, tournamentDock_}, {1, 2}, Qt::Vertical);
    updateStatus("Tournament started");
}

void MainWindow::startGame(const tempo::gui::GameStartRequest& request) {
    managedGameActive_ = true;
    tournamentMode_ = false;
    currentRequest_ = request;
    currentPly_ = 0;
    lastObservedMoveCount_ = 0;
    whiteLowTimeAlerted_ = false;
    blackLowTimeAlerted_ = false;
    gameEndPromptShown_ = false;
    QMetaObject::invokeMethod(analysisWorker_, "stopAnalysis", Qt::QueuedConnection);
    engineOutputPanel_->clearLines();
    if (transcriptPanel_ != nullptr) {
        transcriptPanel_->clear();
    }
    analysisActive_ = false;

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
        Q_ARG(tempo::gui::GameStartRequest, request));
    soundPlayer_.play(SoundCue::GameStart);
}

void MainWindow::enterIdleBoardDemo(const tempo::core::Board& board) {
    managedGameActive_ = false;
    tournamentMode_ = false;
    analysisActive_ = false;
    selectedTournamentGameIndex_ = -1;
    latestTournamentSnapshot_ = {};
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
    if (analysisActive_) {
        updateStatus("Stop the analysis before moving pieces");
        return;
    }

    tempo::core::Board board = displayedBoard();
    if (!board.isLegal(move)) {
        updateStatus("That move is not legal in the current position");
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

void MainWindow::resignCurrentSide() {
    if (!managedGameActive_ || tournamentMode_) {
        updateStatus("Resign is available during a live game");
        return;
    }
    if (!latestPlySelected()) {
        updateStatus("Navigate back to the live position before resigning");
        return;
    }
    if (latestGameState_.snapshot.result.outcome != tempo::match::GameOutcome::Ongoing) {
        updateStatus("The current game has already finished");
        return;
    }

    QMetaObject::invokeMethod(
        gameWorker_,
        "resign",
        Qt::QueuedConnection,
        Q_ARG(tempo::core::Color, displayedBoard().sideToMove()));
}

void MainWindow::startAnalysis() {
    if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("No engines registered. Add one in Engine Manager to analyze.");
        QMessageBox::information(this, "No Engines", "Register an engine first.");
        return;
    }

    if (managedGameActive_ &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
        (latestGameState_.interactive || latestGameState_.engineTurn)) {
        QMessageBox::information(this, "Analysis", "Stop the current game or navigate away from the live position before starting analysis.");
        return;
    }

    QStringList names;
    for (const auto& engine : engines_) {
        names.push_back(QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name));
    }

    bool ok = false;
    const QString name = QInputDialog::getItem(this, "Start Analysis", "Engine", names, 0, false, &ok);
    if (!ok || name.isEmpty()) {
        return;
    }
    const int multiPv = QInputDialog::getInt(this, "Start Analysis", "MultiPV", 3, 1, 4, 1, &ok);
    if (!ok) {
        return;
    }

    auto it = std::find_if(engines_.begin(), engines_.end(), [&](const tempo::engine::EngineDefinition& engine) {
        const QString engineName = QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name);
        return engineName == name;
    });
    if (it == engines_.end()) {
        return;
    }

    analysisActive_ = true;
    engineOutputPanel_->clearLines();
    if (transcriptPanel_ != nullptr) {
        transcriptPanel_->clear();
    }
    tempo::gui::AnalysisStartRequest request;
    request.engine = *it;
    request.multiPv = multiPv;
    QMetaObject::invokeMethod(
        analysisWorker_,
        "startAnalysis",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::AnalysisStartRequest, request));
    pushAnalysisPosition();
    updateStatus("Analysis started");
    refreshView();
}

void MainWindow::stopAnalysis() {
    if (!analysisActive_) {
        return;
    }
    analysisActive_ = false;
    engineOutputPanel_->clearLines();
    QMetaObject::invokeMethod(analysisWorker_, "stopAnalysis", Qt::QueuedConnection);
    updateStatus("Analysis stopped");
    refreshView();
}

void MainWindow::pushAnalysisPosition() {
    if (!analysisActive_) {
        return;
    }

    tempo::gui::AnalysisPositionRequest request;
    request.board = displayedBoard();
    request.history = displayedHistory();
    engineOutputPanel_->clearLines();
    boardStage_->evalBar()->clearScore();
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

    const bool whiteLow = latestGameState_.snapshot.whiteClock.remainingMs > 0 &&
        latestGameState_.snapshot.whiteClock.remainingMs <= preferences_.lowTimeWarningSeconds * 1000;
    const bool blackLow = latestGameState_.snapshot.blackClock.remainingMs > 0 &&
        latestGameState_.snapshot.blackClock.remainingMs <= preferences_.lowTimeWarningSeconds * 1000;
    if (whiteLow && !whiteLowTimeAlerted_) {
        soundPlayer_.play(SoundCue::LowTime);
        whiteLowTimeAlerted_ = true;
    }
    if (blackLow && !blackLowTimeAlerted_) {
        soundPlayer_.play(SoundCue::LowTime);
        blackLowTimeAlerted_ = true;
    }
    if (!whiteLow) {
        whiteLowTimeAlerted_ = false;
    }
    if (!blackLow) {
        blackLowTimeAlerted_ = false;
    }

    if (previousState.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
        latestGameState_.snapshot.result.outcome != tempo::match::GameOutcome::Ongoing) {
        soundPlayer_.play(
            latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Draw
                ? SoundCue::GameDraw
                : SoundCue::GameEnd);
    }
    refreshView();

    if (wasAtLatestPly &&
        lastObservedMoveCount_ > previousMoveCount &&
        latestPlySelected() &&
        !suppressNextBoardAnimation_) {
        boardWidget_->animateMove(latestGameState_.snapshot.moves.back().move);
    }
    suppressNextBoardAnimation_ = false;
    if (managedGameActive_ &&
        !gameEndPromptShown_ &&
        previousState.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
        latestGameState_.snapshot.result.outcome != tempo::match::GameOutcome::Ongoing) {
        gameEndPromptShown_ = true;
        QTimer::singleShot(0, this, [this]() {
            const QString reason = QString::fromStdString(latestGameState_.snapshot.result.reason);
            const auto button = QMessageBox::question(
                this,
                "Game Complete",
                reason.isEmpty()
                    ? QStringLiteral("Open this game in analysis mode?")
                    : reason + "\n\nOpen this game in analysis mode?",
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::Yes);
            if (button == QMessageBox::Yes) {
                if (engines_.empty()) {
                    updateStatus("Register an engine first to analyze the finished game");
                    engineManagerAction_->trigger();
                } else {
                    startAnalysis();
                }
            }
        });
    }
}

void MainWindow::handleTournamentSnapshot(const tempo::tournament::TournamentSnapshot& snapshot) {
    latestTournamentSnapshot_ = snapshot;
    if (tournamentPanel_ != nullptr) {
        tournamentPanel_->setSnapshot(snapshot);
    }
    if (selectedTournamentGameIndex_ < 0 && !snapshot.completedGames.empty()) {
        showCompletedTournamentGame(static_cast<int>(snapshot.completedGames.size()) - 1);
    }
    if (!snapshot.statusMessage.empty()) {
        updateStatus(QString::fromStdString(snapshot.statusMessage));
    } else {
        updateStatus("Tournament running");
    }
}

void MainWindow::showCompletedTournamentGame(int index) {
    if (index < 0 || index >= static_cast<int>(latestTournamentSnapshot_.completedGames.size())) {
        return;
    }

    selectedTournamentGameIndex_ = index;
    managedGameActive_ = false;
    const auto& completed = latestTournamentSnapshot_.completedGames[static_cast<std::size_t>(index)];
    currentRequest_.white.kind = tempo::match::PlayerKind::Engine;
    currentRequest_.white.name = latestTournamentSnapshot_.config.participants[static_cast<std::size_t>(completed.whiteParticipantIndex)].name;
    currentRequest_.black.kind = tempo::match::PlayerKind::Engine;
    currentRequest_.black.name = latestTournamentSnapshot_.config.participants[static_cast<std::size_t>(completed.blackParticipantIndex)].name;
    currentRequest_.startPosition = completed.startPosition;

    latestGameState_ = {};
    latestGameState_.snapshot.moves = completed.moves;
    latestGameState_.snapshot.result = completed.result;
    latestGameState_.snapshot.openingSource = completed.startPosition.openingSource;
    tempo::core::Board board = completed.startPosition.board;
    for (const auto& move : completed.moves) {
        board.makeMove(move.move);
    }
    latestGameState_.snapshot.board = board;
    latestGameState_.interactive = false;
    latestGameState_.engineTurn = false;
    currentPly_ = static_cast<int>(completed.moves.size());
    refreshView();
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
    if (history_.empty()) {
        return;
    }

    const tempo::core::Board board = displayedBoard();
    const bool hotseatInteractive =
        managedGameActive_ &&
        currentGameIsHotseat() &&
        latestPlySelected() &&
        !analysisActive_ &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    const bool boardInteractive =
        hotseatInteractive ||
        (latestPlySelected() && latestGameState_.interactive && !analysisActive_);
    boardWidget_->setBoard(board);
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
    moveListPanel_->setCurrentPly(currentPly_);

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
    boardStage_->evalBar()->setVisible(analysisActive_);
    startAnalysisAction_->setVisible(!analysisActive_);
    stopAnalysisAction_->setVisible(analysisActive_);
    const int moveCount = static_cast<int>(latestGameState_.snapshot.moves.size());
    firstMoveAction_->setEnabled(currentPly_ > 0);
    previousMoveAction_->setEnabled(currentPly_ > 0);
    nextMoveAction_->setEnabled(currentPly_ < moveCount);
    lastMoveAction_->setEnabled(currentPly_ < moveCount);

    const bool gameRunning = managedGameActive_ &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    if (analysisActive_) {
        engineOutputPanel_->setStatusMessage("The engine is analysing this position...");
        engineOutputPanel_->setActionButton({});
    } else if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("Add a chess engine to play against it or to analyse.");
        engineOutputPanel_->setActionButton("Add an Engine");
    } else if (latestGameState_.engineTurn) {
        engineOutputPanel_->setStatusMessage("The engine is thinking...");
        engineOutputPanel_->setActionButton({});
    } else if (gameRunning || tournamentMode_) {
        engineOutputPanel_->setStatusMessage("The engine's thoughts appear here while it plays.");
        engineOutputPanel_->setActionButton({});
    } else {
        engineOutputPanel_->setStatusMessage("Let an engine show the best moves for this position.");
        engineOutputPanel_->setActionButton("Analyse");
    }

    resignAction_->setEnabled(
        managedGameActive_ &&
        !analysisActive_ &&
        latestPlySelected() &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing);

    updateStatus();
}

void MainWindow::updatePlayerStrips(const tempo::core::Board& board) {
    const bool running = managedGameActive_ &&
        latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing;
    const tempo::core::Color liveSide = latestGameState_.snapshot.board.sideToMove();
    const int lowTimeMs = preferences_.lowTimeWarningSeconds * 1000;

    const auto fill = [&](PlayerStrip* strip, tempo::core::Color color) {
        const bool white = color == tempo::core::Color::White;
        const std::string& name = white ? currentRequest_.white.name : currentRequest_.black.name;
        const tempo::match::ClockState& clock =
            white ? latestGameState_.snapshot.whiteClock : latestGameState_.snapshot.blackClock;
        strip->setPlayer(name.empty() ? QString(white ? "White" : "Black") : QString::fromStdString(name), color);
        strip->setMaterial(materialBalance(board, color));
        strip->setClock(
            clockText(clock),
            running && liveSide == color,
            clock.remainingMs.has_value() && *clock.remainingMs <= lowTimeMs);
    };
    using tempo::core::Color;
    fill(boardStage_->topStrip(), currentBoardFlipped_ ? Color::White : Color::Black);
    fill(boardStage_->bottomStrip(), currentBoardFlipped_ ? Color::Black : Color::White);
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

void MainWindow::updateStatus(const QString& lastError) {
    if (!lastError.isEmpty()) {
        statusBar()->showMessage(lastError, 5000);
        soundPlayer_.play(SoundCue::Error);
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

void MainWindow::exportPgn() {
    const QString path = QFileDialog::getSaveFileName(this, "Export PGN", {}, "PGN Files (*.pgn)");
    if (path.isEmpty()) {
        return;
    }

    if (tournamentMode_ &&
        selectedTournamentGameIndex_ >= 0 &&
        selectedTournamentGameIndex_ < static_cast<int>(latestTournamentSnapshot_.completedGames.size())) {
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            file.write(QByteArray::fromStdString(
                latestTournamentSnapshot_.completedGames[static_cast<std::size_t>(selectedTournamentGameIndex_)].pgn));
            updateStatus("Tournament game PGN exported");
        }
        return;
    }

    QMetaObject::invokeMethod(
        gameWorker_,
        "exportPgn",
        Qt::QueuedConnection,
        Q_ARG(QString, path));
}

void MainWindow::copyEpd() {
    QApplication::clipboard()->setText(QString::fromStdString(tempo::pgn::writeEpd(displayedBoard())));
    updateStatus("Current EPD copied to clipboard");
}

tempo::core::Board MainWindow::displayedBoard() const {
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
