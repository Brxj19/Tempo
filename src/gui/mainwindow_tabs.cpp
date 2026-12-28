#include "gui/mainwindow.hpp"

#include <algorithm>

#include <QAction>
#include <QDockWidget>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QTextEdit>
#include <QThread>
#include <QTimer>

#include "core/variant.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/game_worker.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/game_tab_bar.hpp"
#include "gui/review_worker.hpp"
#include "gui/tournament_worker.hpp"

namespace tempo::gui {
namespace {

constexpr int kTranscriptLines = 2000;

}  // namespace

GameTab& MainWindow::addTab() {
    auto tab = std::make_unique<GameTab>();
    tab->id = ++lastTabId_;
    tab->transcript = new QTextDocument(this);
    tab->transcript->setMaximumBlockCount(kTranscriptLines);
    tab->transcript->setDefaultFont(transcriptPanel_->font());
    tab->boardFlipped = preferences_.boardFlipped;
    tab->request.startPosition.board = tempo::core::standardRules().initialBoard();
    tabBar_->addGame(tab->id);
    tabs_.push_back(std::move(tab));
    return *tabs_.back();
}

GameTab* MainWindow::findTab(int id) const {
    const auto found = std::find_if(tabs_.begin(), tabs_.end(), [&](const auto& tab) { return tab->id == id; });
    return found == tabs_.end() ? nullptr : found->get();
}

void MainWindow::openTabForNewGame() {
    if (tab_ != tournamentTab_ && tab_->isUntouched()) {
        return;
    }
    showTab(addTab());
}

void MainWindow::openFreeBoard() {
    openTabForNewGame();
    enterIdleBoardDemo(tempo::core::standardRules().initialBoard());
}

void MainWindow::showTab(GameTab& tab) {
    if (tab_ == &tab) {
        return;
    }
    // The analysis follows to the other board, where an engine may help.
    if (analysisActive_ && (tab.isRunning() || &tab == tournamentTab_ || tab.practice.has_value())) {
        stopAnalysis();
    }
    tab_ = &tab;
    tabBar_->setCurrentGame(tab.id);
    transcriptPanel_->setDocument(tab.transcript);
    tournamentDock_->setVisible(&tab == tournamentTab_);
    {
        const QSignalBlocker blocker(flipBoardAction_);
        flipBoardAction_->setChecked(tab.boardFlipped);
    }
    if (!analysisActive_) {
        engineOutputPanel_->clearLines();
        for (const EngineOutputLine& line : tab.engineLines) {
            engineOutputPanel_->updateLine(line);
        }
    }
    // The pieces of one game don't glide to their places in another one.
    boardWidget_->setAnimateMoves(false);
    boardWidget_->showEngineMove(std::nullopt);
    refreshView();
    boardWidget_->setAnimateMoves(preferences_.animateMoves);
    pushAnalysisPosition();
    boardWidget_->setFocus();
    if (tab.endUnseen) {
        tab.endUnseen = false;
        refreshTabBar();
        QTimer::singleShot(0, this, [this, id = tab.id]() { showGameEnd(id); });
    }
}

void MainWindow::showNeighbourTab(int step) {
    const int count = tabBar_->count();
    const int index = (tabBar_->indexOfGame(tab_->id) + step + count) % count;
    showTab(*findTab(tabBar_->gameAt(index)));
}

void MainWindow::closeTab(int id) {
    GameTab* tab = findTab(id);
    if (tab == nullptr) {
        return;
    }
    if (tab == tournamentTab_ && tournamentRuns() &&
        !confirm("Close Tournament", "The tournament is still running. Do you want to end it?", "End Tournament")) {
        return;
    }
    if (tab->isRunning() &&
        !confirm("Close Game", QStringLiteral("The game \"%1\" is still running. Do you want to end it without a result?")
                                   .arg(tab->title()), "Close Game")) {
        return;
    }
    if (tab->isRunning() || tab->unsaved) {
        storeGame(*tab);
    }
    if (tabs_.size() == 1U) {
        enterIdleBoardDemo(tempo::core::standardRules().initialBoard());
        return;
    }
    if (tab == tab_) {
        const int index = tabBar_->indexOfGame(id);
        showTab(*findTab(tabBar_->gameAt(index + 1 < tabBar_->count() ? index + 1 : index - 1)));
    }
    if (tab == tournamentTab_) {
        leaveTournament();
    }
    stopWorkers(*tab);
    tab->transcript->deleteLater();
    tabBar_->removeGame(id);
    tabs_.erase(std::find_if(tabs_.begin(), tabs_.end(), [&](const auto& open) { return open.get() == tab; }));
    refreshTabBar();
}

GameWorker& MainWindow::gameWorkerOf(GameTab& tab) {
    if (tab.gameWorker != nullptr) {
        return *tab.gameWorker;
    }
    tab.gameThread = new QThread(this);
    tab.gameWorker = new GameWorker;
    tab.gameWorker->moveToThread(tab.gameThread);
    connect(tab.gameThread, &QThread::finished, tab.gameWorker, &QObject::deleteLater);
    // What a worker sends can arrive after its tab was closed, so the tab is looked up by its number.
    const int id = tab.id;
    connect(tab.gameWorker, &GameWorker::stateUpdated, this, [this, id](const tempo::gui::GameStateUpdate& update) {
        GameTab* sender = findTab(id);
        // A game that was left can still send its end.
        if (sender != nullptr && sender->managed && update.gameId == sender->gameId) {
            handleGameState(*sender, update);
        }
    }, Qt::QueuedConnection);
    connect(tab.gameWorker, &GameWorker::engineOutputUpdated, this, [this, id](const EngineOutputLine& line) {
        GameTab* sender = findTab(id);
        if (sender == nullptr || line.searchId != sender->gameId) {
            return;
        }
        const auto known = std::find_if(
            sender->engineLines.begin(), sender->engineLines.end(),
            [&](const EngineOutputLine& old) { return old.source == line.source && old.multiPv == line.multiPv; });
        if (known == sender->engineLines.end()) {
            sender->engineLines.push_back(line);
        } else {
            *known = line;
        }
        if (sender == tab_ && !analysisActive_) {
            engineOutputPanel_->updateLine(line);
        }
    }, Qt::QueuedConnection);
    connect(tab.gameWorker, &GameWorker::engineTranscriptLine, this, [this, id](const QString& line) {
        if (GameTab* sender = findTab(id)) {
            appendEngineTranscript(*sender, line);
        }
    }, Qt::QueuedConnection);
    const auto named = [this, id](const QString& message) {
        const GameTab* sender = findTab(id);
        return sender == nullptr || sender == tab_ ? message : sender->title() + QStringLiteral(": ") + message;
    };
    connect(tab.gameWorker, &GameWorker::statusMessage, this, [this, named, id](const QString& message) {
        if (findTab(id) != nullptr) {
            updateStatus(named(message));
        }
    }, Qt::QueuedConnection);
    connect(tab.gameWorker, &GameWorker::errorMessage, this, [this, named, id](const QString& message) {
        if (findTab(id) != nullptr) {
            showError(named(message));
        }
    }, Qt::QueuedConnection);
    tab.gameThread->start();
    return *tab.gameWorker;
}

ReviewWorker& MainWindow::reviewWorkerOf(GameTab& tab) {
    if (tab.reviewWorker != nullptr) {
        return *tab.reviewWorker;
    }
    tab.reviewThread = new QThread(this);
    tab.reviewWorker = new ReviewWorker;
    tab.reviewWorker->moveToThread(tab.reviewThread);
    connect(tab.reviewThread, &QThread::finished, tab.reviewWorker, &QObject::deleteLater);
    const int id = tab.id;
    connect(tab.reviewWorker, &ReviewWorker::positionReviewed, this,
        [this, id](quint64 reviewId, int ply, const ReviewedPosition& position) {
            GameTab* sender = findTab(id);
            if (sender != nullptr && reviewId == sender->reviewId) {
                addReviewedPosition(*sender, ply, position);
            }
        }, Qt::QueuedConnection);
    connect(tab.reviewWorker, &ReviewWorker::variationReviewed, this,
        [this, id](quint64 reviewId, int node, const ReviewedPosition& position) {
            GameTab* sender = findTab(id);
            if (sender != nullptr && reviewId == sender->reviewId) {
                addReviewedVariation(*sender, node, position);
            }
        }, Qt::QueuedConnection);
    connect(tab.reviewWorker, &ReviewWorker::failed, this, [this, id](quint64 reviewId, const QString& message) {
        GameTab* sender = findTab(id);
        if (sender == nullptr || reviewId != sender->reviewId) {
            return;
        }
        if (sender->practice.has_value()) {
            endPractice(*sender);
        } else {
            clearReview(*sender);
        }
        if (sender == tab_) {
            refreshView();
        }
        showError(message);
    }, Qt::QueuedConnection);
    tab.reviewThread->start();
    return *tab.reviewWorker;
}

void MainWindow::stopWorkers(GameTab& tab) {
    // An engine that thinks is told to stop first, so its thread ends soon. Nobody waits for it here.
    if (tab.gameWorker != nullptr) {
        tab.gameWorker->beginNextGame();
    }
    if (tab.reviewWorker != nullptr) {
        tab.reviewWorker->beginNext();
    }
    for (QThread* thread : {tab.gameThread, tab.reviewThread}) {
        if (thread != nullptr) {
            connect(thread, &QThread::finished, thread, &QObject::deleteLater);
            thread->quit();
        }
    }
    tab.gameWorker = nullptr;
    tab.reviewWorker = nullptr;
    tab.gameThread = nullptr;
    tab.reviewThread = nullptr;
}

int MainWindow::runningGames() const {
    return static_cast<int>(std::count_if(tabs_.begin(), tabs_.end(), [](const auto& tab) { return tab->isRunning(); }));
}

void MainWindow::refreshTabBar() {
    std::map<QString, int> sameTitles;
    for (int index = 0; index < tabBar_->count(); ++index) {
        const GameTab* tab = findTab(tabBar_->gameAt(index));
        const QString players = QStringLiteral("%1 \u2013 %2")
            .arg(QString::fromStdString(tab->request.white.name), QString::fromStdString(tab->request.black.name));
        QString title = tab == tournamentTab_ ? QStringLiteral("Tournament") : tab->title();
        QString details = tab->isUntouched() ? title : players;
        // Several games against the same engine are told apart by a number.
        if (const int number = ++sameTitles[title]; number > 1) {
            title += QStringLiteral(" (%1)").arg(number);
        }
        GameTabBar::Mark mark = GameTabBar::Mark::None;
        if (tab->endUnseen) {
            mark = GameTabBar::Mark::Finished;
            details += QStringLiteral(", the game is over");
        } else if (tab->isYourTurn()) {
            mark = GameTabBar::Mark::YourTurn;
            details += QStringLiteral(", your turn");
        } else if (tab->isRunning() && tab->humanSide().has_value()) {
            mark = GameTabBar::Mark::Quiet;
        }
        tabBar_->setGame(tab->id, title, details, mark);
    }
    const bool several = tabs_.size() > 1U;
    nextTabAction_->setEnabled(several);
    previousTabAction_->setEnabled(several);
    closeTabAction_->setEnabled(several || !tab_->isUntouched());
}

}  // namespace tempo::gui
