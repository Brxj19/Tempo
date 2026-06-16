#include "gui/mainwindow.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDockWidget>
#include <QFileDialog>
#include <QFile>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QStatusBar>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>

#include "gui/board/board_widget.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/dialogs/new_game_dialog.hpp"
#include "gui/dialogs/preferences_dialog.hpp"
#include "gui/dialogs/position_editor_dialog.hpp"
#include "gui/panels/clock_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "pgn/pgn.hpp"

namespace tempo::gui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      settings_(new QSettings("OpenAI", "Tempo", this)) {
    preferences_ = loadPreferences(*settings_);

    boardWidget_ = new BoardWidget(this);
    setCentralWidget(boardWidget_);

    createActions();
    createMenus();
    createToolBar();
    createDocks();
    connectGameSignals();

    modeLabel_ = new QLabel("Mode: Hotseat", this);
    stateLabel_ = new QLabel("Ready", this);
    errorLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(modeLabel_);
    statusBar()->addPermanentWidget(stateLabel_, 1);
    statusBar()->addPermanentWidget(errorLabel_, 2);

    restoreWindowState();
    applyPreferences();

    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(100);
    connect(clockTimer_, &QTimer::timeout, this, [this]() {
        game_.tick();
        refreshView();
    });
    clockTimer_->start();

    setWindowTitle("Tempo");
    startNewGame(tempo::match::StartPosition::standard(), defaultTimeControl(preferences_));
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent(QCloseEvent* event) {
    saveWindowState();
    QMainWindow::closeEvent(event);
}

void MainWindow::createActions() {
    newGameAction_ = new QAction("New Game", this);
    exportPgnAction_ = new QAction("Export PGN...", this);
    copyFenAction_ = new QAction("Copy FEN", this);
    copyEpdAction_ = new QAction("Copy EPD", this);
    positionEditorAction_ = new QAction("Position Editor...", this);
    preferencesAction_ = new QAction("Preferences...", this);
    flipBoardAction_ = new QAction("Flip Board", this);
    flipBoardAction_->setCheckable(true);
    firstMoveAction_ = new QAction("First", this);
    previousMoveAction_ = new QAction("Previous", this);
    nextMoveAction_ = new QAction("Next", this);
    lastMoveAction_ = new QAction("Last", this);

    firstMoveAction_->setShortcut(QKeySequence(Qt::Key_Home));
    previousMoveAction_->setShortcut(QKeySequence(Qt::Key_Left));
    nextMoveAction_->setShortcut(QKeySequence(Qt::Key_Right));
    lastMoveAction_->setShortcut(QKeySequence(Qt::Key_End));

    connect(newGameAction_, &QAction::triggered, this, [this]() {
        NewGameDialog dialog(preferences_, this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        const auto config = dialog.buildConfig();
        if (!config.hasValue()) {
            return;
        }
        startNewGame(config.value().startPosition, config.value().timeControl);
    });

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
        startNewGame(start.value(), defaultTimeControl(preferences_));
    });
    connect(preferencesAction_, &QAction::triggered, this, [this]() {
        PreferencesDialog dialog(preferences_, this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        preferences_ = dialog.preferences();
        savePreferences(*settings_, preferences_);
        applyPreferences();
    });
    connect(flipBoardAction_, &QAction::toggled, this, [this](bool checked) {
        preferences_.boardFlipped = checked;
        savePreferences(*settings_, preferences_);
        boardWidget_->setBoardFlipped(checked);
    });
    connect(firstMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(0); });
    connect(previousMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(currentPly_ - 1); });
    connect(nextMoveAction_, &QAction::triggered, this, [this]() { navigateToPly(currentPly_ + 1); });
    connect(lastMoveAction_, &QAction::triggered, this, [this]() {
        navigateToPly(static_cast<int>(game_.moveRecords().size()));
    });
}

void MainWindow::createMenus() {
    auto* fileMenu = menuBar()->addMenu("&File");
    fileMenu->addAction(newGameAction_);
    fileMenu->addAction(exportPgnAction_);
    fileMenu->addAction(copyFenAction_);
    fileMenu->addAction(copyEpdAction_);
    fileMenu->addSeparator();
    fileMenu->addAction("Quit", this, &QWidget::close);

    auto* viewMenu = menuBar()->addMenu("&View");
    viewMenu->addAction(flipBoardAction_);
    viewMenu->addAction(positionEditorAction_);
    viewMenu->addAction(preferencesAction_);

    auto* navigateMenu = menuBar()->addMenu("&Navigate");
    navigateMenu->addAction(firstMoveAction_);
    navigateMenu->addAction(previousMoveAction_);
    navigateMenu->addAction(nextMoveAction_);
    navigateMenu->addAction(lastMoveAction_);
}

void MainWindow::createToolBar() {
    auto* toolbar = addToolBar("Main");
    toolbar->setObjectName("main_toolbar");
    toolbar->addAction(newGameAction_);
    toolbar->addAction(exportPgnAction_);
    toolbar->addSeparator();
    toolbar->addAction(firstMoveAction_);
    toolbar->addAction(previousMoveAction_);
    toolbar->addAction(nextMoveAction_);
    toolbar->addAction(lastMoveAction_);
    toolbar->addSeparator();
    toolbar->addAction(flipBoardAction_);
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

    connect(moveListPanel_, &MoveListPanel::plySelected, this, &MainWindow::navigateToPly);
}

void MainWindow::connectGameSignals() {
    connect(boardWidget_, &BoardWidget::moveRequested, this, [this](const tempo::core::Move& move) {
        if (currentPly_ != static_cast<int>(game_.moveRecords().size())) {
            updateStatus("Navigate to the latest move to continue playing");
            return;
        }
        game_.submitHumanMove(move);
        navigateToPly(static_cast<int>(game_.moveRecords().size()));
    });

    game_.positionChanged.connect([this](const tempo::match::GameSnapshot&) {
        refreshView();
    });
    game_.moveMade.connect([this](const tempo::match::MoveRecord&) {
        navigateToPly(static_cast<int>(game_.moveRecords().size()));
    });
    game_.finished.connect([this](const tempo::match::GameResult& result) {
        updateStatus(QString::fromStdString(result.reason));
    });
    game_.errorOccurred.connect([this](const tempo::match::GameError& error) {
        updateStatus(QString::fromStdString(error.message));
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
    flipBoardAction_->setChecked(preferences_.boardFlipped);
    boardWidget_->setBoardFlipped(preferences_.boardFlipped);
    boardWidget_->setThemePreset(preferences_.boardTheme);
    preferences_.pieceSet = resolveBundledPieceSetId(preferences_.pieceSet);
    boardWidget_->setPieceSet(preferences_.pieceSet);

    if (preferences_.appTheme == AppTheme::Dark) {
        qApp->setStyleSheet(
            "QMainWindow, QDialog { background: #20252b; color: #f8f9fa; }"
            "QMenuBar, QMenu, QToolBar, QDockWidget, QStatusBar, QLabel, QTableWidget { color: #f8f9fa; }"
            "QTableWidget { background: #2b3037; gridline-color: #4b5563; }");
    } else {
        qApp->setStyleSheet({});
    }

    refreshView();
}

void MainWindow::startNewGame(const tempo::match::StartPosition& startPosition, const tempo::match::TimeControl& timeControl) {
    const tempo::match::PlayerSpec white{tempo::match::PlayerKind::Human, "White", std::nullopt};
    const tempo::match::PlayerSpec black{tempo::match::PlayerKind::Human, "Black", std::nullopt};
    currentPly_ = 0;
    game_.start(white, black, timeControl, startPosition);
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
    boardWidget_->setInteractive(
        currentPly_ == static_cast<int>(game_.moveRecords().size()) &&
        game_.isRunning() &&
        game_.result().outcome == tempo::match::GameOutcome::Ongoing);

    if (currentPly_ == static_cast<int>(game_.moveRecords().size())) {
        boardWidget_->setLegalMoves(game_.legalMoves());
    } else {
        boardWidget_->setLegalMoves({});
    }

    if (currentPly_ > 0 && currentPly_ <= static_cast<int>(game_.moveRecords().size())) {
        boardWidget_->setLastMove(game_.moveRecords()[static_cast<std::size_t>(currentPly_ - 1)].move);
    } else {
        boardWidget_->setLastMove(std::nullopt);
    }

    moveListPanel_->setMoves(game_.moveRecords());
    moveListPanel_->setCurrentPly(currentPly_);

    clockPanel_->setPlayers(QString::fromStdString(game_.whitePlayer().name), QString::fromStdString(game_.blackPlayer().name));
    clockPanel_->setClockStates(
        game_.displayedClockState(tempo::core::Color::White),
        game_.displayedClockState(tempo::core::Color::Black),
        game_.sideToMove(),
        preferences_.lowTimeWarningSeconds * 1000);

    updateStatus();
}

void MainWindow::rebuildHistory() {
    history_.clear();
    tempo::core::Board board = game_.startPosition().board;
    history_.push_back(board);
    for (const auto& record : game_.moveRecords()) {
        board.makeMove(record.move);
        history_.push_back(board);
    }
    currentPly_ = std::clamp(currentPly_, 0, static_cast<int>(history_.size()) - 1);
}

void MainWindow::navigateToPly(int ply) {
    currentPly_ = std::clamp(ply, 0, static_cast<int>(game_.moveRecords().size()));
    refreshView();
}

void MainWindow::updateStatus(const QString& lastError) {
    if (!lastError.isEmpty()) {
        errorLabel_->setText(lastError);
    }

    if (game_.result().outcome == tempo::match::GameOutcome::Ongoing) {
        stateLabel_->setText(QString("%1 to move")
                                 .arg(game_.sideToMove() == tempo::core::Color::White ? "White" : "Black"));
    } else if (!game_.result().reason.empty()) {
        stateLabel_->setText(QString::fromStdString(game_.result().reason));
    } else {
        stateLabel_->setText("Ready");
    }
}

void MainWindow::exportPgn() {
    const QString path = QFileDialog::getSaveFileName(this, "Export PGN", {}, "PGN Files (*.pgn)");
    if (path.isEmpty()) {
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QMessageBox::warning(this, "Export Failed", "Could not open the PGN file for writing.");
        return;
    }

    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    QTextStream stream(&file);
    stream << QString::fromStdString(tempo::pgn::write(game_, options));
    updateStatus("PGN exported");
}

void MainWindow::copyEpd() {
    QApplication::clipboard()->setText(QString::fromStdString(tempo::pgn::writeEpd(displayedBoard())));
    updateStatus("Current EPD copied to clipboard");
}

tempo::core::Board MainWindow::displayedBoard() const {
    if (history_.empty()) {
        return game_.snapshot().board;
    }
    return history_[static_cast<std::size_t>(currentPly_)];
}

}  // namespace tempo::gui
