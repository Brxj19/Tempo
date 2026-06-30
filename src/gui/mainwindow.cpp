#include "gui/mainwindow.hpp"

#include <algorithm>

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
#include <QSettings>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QTextStream>
#include <QThread>
#include <QToolBar>
#include <QVBoxLayout>

#include "engine/option.hpp"
#include "gui/analysis_worker.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/dialogs/engine_manager_dialog.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/dialogs/new_tournament_dialog.hpp"
#include "gui/dialogs/position_editor_dialog.hpp"
#include "gui/dialogs/preferences_dialog.hpp"
#include "gui/game_worker.hpp"
#include "gui/panels/clock_panel.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/style_manager.hpp"
#include "gui/tournament_worker.hpp"
#include "gui/types.hpp"
#include "pgn/pgn.hpp"

namespace tempo::gui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      settings_(new QSettings("OpenAI", "Tempo", this)) {
    registerGuiMetaTypes();
    preferences_ = loadPreferences(*settings_);
    loadEngineRegistry();

    boardWidget_ = new BoardWidget(this);
    setCentralWidget(boardWidget_);

    createActions();
    createMenus();
    createToolBar();
    createDocks();

    modeLabel_ = new QLabel("Mode: Hotseat", this);
    stateLabel_ = new QLabel("Ready", this);
    errorLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(modeLabel_);
    statusBar()->addPermanentWidget(stateLabel_, 1);
    statusBar()->addPermanentWidget(errorLabel_, 2);

    createWorkers();
    restoreWindowState();
    applyPreferences();
    connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this]() {
        if (preferences_.appTheme == AppTheme::FollowSystem) {
            applyPreferences();
        }
    });

    setWindowTitle("Tempo");

    tempo::gui::GameStartRequest request;
    request.white = {tempo::match::PlayerKind::Human, "White", std::nullopt};
    request.black = {tempo::match::PlayerKind::Human, "Black", std::nullopt};
    request.timeControl = defaultTimeControl(preferences_);
    request.startPosition = tempo::match::StartPosition::standard();
    startGame(request);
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
    newGameAction_ = new QAction("New Game", this);
    newTournamentAction_ = new QAction("New Tournament", this);
    stopTournamentAction_ = new QAction("Stop Tournament", this);
    exportPgnAction_ = new QAction("Export PGN...", this);
    copyFenAction_ = new QAction("Copy FEN", this);
    copyEpdAction_ = new QAction("Copy EPD", this);
    positionEditorAction_ = new QAction("Position Editor...", this);
    preferencesAction_ = new QAction("Preferences...", this);
    engineManagerAction_ = new QAction("Engine Manager...", this);
    startAnalysisAction_ = new QAction("Start Analysis...", this);
    stopAnalysisAction_ = new QAction("Stop Analysis", this);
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
    positionEditorAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_E));
    exportPgnAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    copyFenAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
    copyEpdAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_C));
    resetLayoutAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    shortcutsAction_->setShortcut(QKeySequence(Qt::Key_Question));
    firstMoveAction_->setShortcut(QKeySequence(Qt::Key_Home));
    previousMoveAction_->setShortcut(QKeySequence(Qt::Key_Left));
    nextMoveAction_->setShortcut(QKeySequence(Qt::Key_Right));
    lastMoveAction_->setShortcut(QKeySequence(Qt::Key_End));

    const QList<QAction*> allActions = {
        newGameAction_, newTournamentAction_, stopTournamentAction_, exportPgnAction_,
        copyFenAction_, copyEpdAction_, positionEditorAction_, preferencesAction_,
        engineManagerAction_, startAnalysisAction_, stopAnalysisAction_, flipBoardAction_,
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

    newGameAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    newTournamentAction_->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
    stopTournamentAction_->setIcon(style()->standardIcon(QStyle::SP_BrowserStop));
    exportPgnAction_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    copyFenAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    copyEpdAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogInfoView));
    positionEditorAction_->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    preferencesAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogContentsView));
    engineManagerAction_->setIcon(style()->standardIcon(QStyle::SP_CommandLink));
    startAnalysisAction_->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    stopAnalysisAction_->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    flipBoardAction_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    resetLayoutAction_->setIcon(style()->standardIcon(QStyle::SP_TitleBarNormalButton));
    shortcutsAction_->setIcon(style()->standardIcon(QStyle::SP_MessageBoxQuestion));
    firstMoveAction_->setIcon(style()->standardIcon(QStyle::SP_MediaSkipBackward));
    previousMoveAction_->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward));
    nextMoveAction_->setIcon(style()->standardIcon(QStyle::SP_MediaSeekForward));
    lastMoveAction_->setIcon(style()->standardIcon(QStyle::SP_MediaSkipForward));

    connect(newGameAction_, &QAction::triggered, this, &MainWindow::launchNewGameDialog);
    connect(newTournamentAction_, &QAction::triggered, this, &MainWindow::launchNewTournamentDialog);
    connect(stopTournamentAction_, &QAction::triggered, this, [this]() {
        if (tournamentWorker_ != nullptr) {
            QMetaObject::invokeMethod(tournamentWorker_, "stopTournament", Qt::QueuedConnection);
        }
    });
    connect(engineManagerAction_, &QAction::triggered, this, [this]() {
        EngineManagerDialog dialog(engines_, this);
        dialog.exec();
        engines_ = dialog.engines();
        saveEngineRegistry();
    });
    connect(startAnalysisAction_, &QAction::triggered, this, &MainWindow::startAnalysis);
    connect(stopAnalysisAction_, &QAction::triggered, this, &MainWindow::stopAnalysis);
    connect(exportPgnAction_, &QAction::triggered, this, &MainWindow::exportPgn);
    connect(copyFenAction_, &QAction::triggered, this, [this]() {
        QApplication::clipboard()->setText(QString::fromStdString(displayedBoard().toFen()));
        updateStatus("Current FEN copied to clipboard");
    });
    connect(copyEpdAction_, &QAction::triggered, this, &MainWindow::copyEpd);
    connect(positionEditorAction_, &QAction::triggered, this, [this]() {
        PositionEditorDialog dialog(displayedBoard(), this);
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
        boardWidget_->setBoardFlipped(checked);
    });
    connect(resetLayoutAction_, &QAction::triggered, this, [this]() {
        restoreState(QByteArray{});
        for (QDockWidget* dock : findChildren<QDockWidget*>()) {
            dock->show();
        }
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

    auto* viewMenu = menuBar()->addMenu("&View");
    viewMenu->addAction(flipBoardAction_);
    viewMenu->addAction(resetLayoutAction_);
    viewMenu->addAction(positionEditorAction_);
    viewMenu->addAction(preferencesAction_);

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
    toolbar->addAction(newGameAction_);
    toolbar->addAction(newTournamentAction_);
    toolbar->addAction(engineManagerAction_);
    toolbar->addAction(startAnalysisAction_);
    toolbar->addAction(stopAnalysisAction_);
    toolbar->addSeparator();
    toolbar->addAction(firstMoveAction_);
    toolbar->addAction(previousMoveAction_);
    toolbar->addAction(nextMoveAction_);
    toolbar->addAction(lastMoveAction_);
    toolbar->addSeparator();
    toolbar->addAction(flipBoardAction_);
    toolbar->addAction(resetLayoutAction_);
}

void MainWindow::createDocks() {
    auto* moveDock = new QDockWidget("Move List", this);
    moveDock->setObjectName("move_list_dock");
    moveListPanel_ = new MoveListPanel(moveDock);
    moveDock->setWidget(moveListPanel_);
    addDockWidget(Qt::RightDockWidgetArea, moveDock);

    auto* clockDock = new QDockWidget("Clocks", this);
    clockDock->setObjectName("clock_dock");
    clockPanel_ = new ClockPanel(clockDock);
    clockDock->setWidget(clockPanel_);
    addDockWidget(Qt::BottomDockWidgetArea, clockDock);

    auto* engineDock = new QDockWidget("Engine Output", this);
    engineDock->setObjectName("engine_output_dock");
    engineOutputPanel_ = new EngineOutputPanel(engineDock);
    engineDock->setWidget(engineOutputPanel_);
    addDockWidget(Qt::BottomDockWidgetArea, engineDock);

    auto* tournamentDock = new QDockWidget("Tournament", this);
    tournamentDock->setObjectName("tournament_dock");
    tournamentPanel_ = new TournamentPanel(tournamentDock);
    tournamentDock->setWidget(tournamentPanel_);
    addDockWidget(Qt::LeftDockWidgetArea, tournamentDock);

    connect(moveListPanel_, &MoveListPanel::plySelected, this, &MainWindow::navigateToPly);
    connect(tournamentPanel_, &TournamentPanel::completedGameSelected, this, &MainWindow::showCompletedTournamentGame);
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
        }
    }, Qt::QueuedConnection);
    connect(analysisWorker_, &AnalysisWorker::statusMessage, this, &MainWindow::updateStatus, Qt::QueuedConnection);
    analysisThread_->start();

    connect(boardWidget_, &BoardWidget::moveRequested, this, [this](const tempo::core::Move& move) {
        if (!latestPlySelected()) {
            updateStatus("Navigate to the latest move to continue playing");
            return;
        }
        if (!latestGameState_.interactive) {
            updateStatus("Wait for the engine or stop analysis before moving");
            return;
        }
        QMetaObject::invokeMethod(
            gameWorker_,
            "submitHumanMove",
            Qt::QueuedConnection,
            Q_ARG(tempo::core::Move, move));
    });
}

void MainWindow::restoreWindowState() {
    restoreGeometry(settings_->value("gui/geometry").toByteArray());
    restoreState(settings_->value("gui/state").toByteArray());
}

void MainWindow::saveWindowState() {
    settings_->setValue("gui/geometry", saveGeometry());
    settings_->setValue("gui/state", saveState());
    savePreferences(*settings_, preferences_);
}

void MainWindow::applyPreferences() {
    preferences_.assetRoot = normalizeAssetRoot(preferences_.assetRoot);
    preferences_.boardTheme = resolveBoardThemeId(preferences_.boardTheme, preferences_.assetRoot);
    preferences_.pieceSet = resolvePieceSetId(preferences_.pieceSet, preferences_.assetRoot);
    applyApplicationStyle(preferences_);
    boardWidget_->setAssetRoot(preferences_.assetRoot);
    boardWidget_->setBoardTheme(preferences_.boardTheme);
    boardWidget_->setPieceSet(preferences_.pieceSet);
    boardWidget_->setShowCoordinates(preferences_.showCoordinates);
    boardWidget_->setShowMoveHints(preferences_.showMoveHints);
    boardWidget_->setShowSquareHighlights(preferences_.showSquareHighlights);
    boardWidget_->setHighContrastBoard(preferences_.highContrastBoard);
    boardWidget_->setAnimateMoves(preferences_.animateMoves);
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
    latestTournamentSnapshot_ = {};
    latestGameState_ = {};
    selectedTournamentGameIndex_ = -1;
    history_.clear();
    boardWidget_->setLegalMoves({});
    moveListPanel_->setMoves({});
    engineOutputPanel_->clearLines();

    tempo::gui::TournamentStartRequest request;
    request.config = config.value();
    QMetaObject::invokeMethod(
        tournamentWorker_,
        "startTournament",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::TournamentStartRequest, request));
    updateStatus("Tournament started");
}

void MainWindow::startGame(const tempo::gui::GameStartRequest& request) {
    tournamentMode_ = false;
    currentRequest_ = request;
    currentPly_ = 0;
    QMetaObject::invokeMethod(analysisWorker_, "stopAnalysis", Qt::QueuedConnection);
    engineOutputPanel_->clearLines();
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
}

void MainWindow::startAnalysis() {
    if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("No engines registered. Add one in Engine Manager to analyze.");
        QMessageBox::information(this, "No Engines", "Register an engine first.");
        return;
    }

    if (latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing &&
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
    engineOutputPanel_->setStatusMessage("Engine is analyzing the current position...");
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
    QMetaObject::invokeMethod(
        analysisWorker_,
        "setPosition",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::AnalysisPositionRequest, request));
}

void MainWindow::handleGameState(const tempo::gui::GameStateUpdate& update) {
    latestGameState_ = update;
    refreshView();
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

void MainWindow::refreshView() {
    rebuildHistory();
    if (history_.empty()) {
        return;
    }

    const tempo::core::Board board = displayedBoard();
    boardWidget_->setBoard(board);
    boardWidget_->setInteractionMode(BoardWidget::InteractionMode::Play);
    boardWidget_->setInteractive(latestPlySelected() && latestGameState_.interactive && !analysisActive_);
    boardWidget_->setBoardFlipped(currentBoardFlipped_);

    if (latestPlySelected() && latestGameState_.interactive && !analysisActive_) {
        boardWidget_->setLegalMoves(latestGameState_.legalMoves);
    } else {
        boardWidget_->setLegalMoves({});
    }

    if (currentPly_ > 0 && currentPly_ <= static_cast<int>(latestGameState_.snapshot.moves.size())) {
        boardWidget_->setLastMove(latestGameState_.snapshot.moves[static_cast<std::size_t>(currentPly_ - 1)].move);
    } else {
        boardWidget_->setLastMove(std::nullopt);
    }

    moveListPanel_->setMoves(latestGameState_.snapshot.moves);
    moveListPanel_->setCurrentPly(currentPly_);

    const QString whiteName = QString::fromStdString(currentRequest_.white.name.empty() ? "White" : currentRequest_.white.name);
    const QString blackName = QString::fromStdString(currentRequest_.black.name.empty() ? "Black" : currentRequest_.black.name);
    clockPanel_->setPlayers(whiteName, blackName);
    clockPanel_->setClockStates(
        latestGameState_.snapshot.whiteClock,
        latestGameState_.snapshot.blackClock,
        latestGameState_.snapshot.board.sideToMove(),
        preferences_.lowTimeWarningSeconds * 1000);

    if (analysisActive_) {
        modeLabel_->setText("Mode: Analysis");
    } else if (tournamentMode_) {
        modeLabel_->setText("Mode: Tournament");
    } else if (currentGameHasSingleHuman()) {
        modeLabel_->setText("Mode: Human vs Engine");
    } else if (currentRequest_.white.kind == tempo::match::PlayerKind::Engine &&
               currentRequest_.black.kind == tempo::match::PlayerKind::Engine) {
        modeLabel_->setText("Mode: Engine Match");
    } else {
        modeLabel_->setText("Mode: Hotseat");
    }

    if (analysisActive_) {
        engineOutputPanel_->setStatusMessage("Engine is analyzing the current position...");
    } else if (latestGameState_.engineTurn) {
        engineOutputPanel_->setStatusMessage("Engine is thinking...");
    } else if (engines_.empty()) {
        engineOutputPanel_->setStatusMessage("No engines registered yet.");
    } else {
        engineOutputPanel_->setStatusMessage("No engine output for the current position.");
    }

    updateStatus();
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
    currentPly_ = std::clamp(ply, 0, static_cast<int>(latestGameState_.snapshot.moves.size()));
    refreshView();
    pushAnalysisPosition();
}

void MainWindow::updateStatus(const QString& lastError) {
    if (!lastError.isEmpty()) {
        errorLabel_->setText(lastError);
    }

    if (latestGameState_.snapshot.result.outcome == tempo::match::GameOutcome::Ongoing) {
        stateLabel_->setText(QString("%1 to move")
            .arg(latestGameState_.snapshot.board.sideToMove() == tempo::core::Color::White ? "White" : "Black"));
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

bool MainWindow::latestPlySelected() const {
    return currentPly_ == static_cast<int>(latestGameState_.snapshot.moves.size());
}

}  // namespace tempo::gui
