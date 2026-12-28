#include "gui/mainwindow.hpp"

#include <QAction>
#include <QLabel>
#include <QStatusBar>

#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/panels/analysis_panel.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/review_worker.hpp"

namespace tempo::gui {

void MainWindow::startPractice(tempo::core::Color side) {
    if (tab_->reviewRunning || Practice::mistakes(tab_->review, side).empty()) {
        return;
    }
    stopAnalysis();
    tab_->flippedBeforePractice = tab_->boardFlipped;
    tab_->boardFlipped = side == tempo::core::Color::Black;
    tab_->practice.emplace(tab_->review, side);
    statusBar()->clearMessage();
    showPractice();
}

void MainWindow::showPractice() {
    tab_->node = tab_->tree.gameNode(tab_->practice->ply());
    refreshView();
    boardWidget_->setFocus();
}

void MainWindow::endPractice(GameTab& tab) {
    if (!tab.practice.has_value()) {
        return;
    }
    if (tab.reviewWorker != nullptr) {
        tab.reviewId = tab.reviewWorker->beginNext();
    }
    tab.practice.reset();
    if (&tab == tab_) {
        turnBoard(tab.flippedBeforePractice);
    } else {
        tab.boardFlipped = tab.flippedBeforePractice;
    }
}

void MainWindow::tryPracticeMove(const tempo::core::Move& move) {
    tempo::core::Board after = tab_->practice->board();
    after.makeMove(move);
    tab_->practice->tryMove(move);
    soundPlayer_.play(moveCue(move, after));
    if (tab_->practice->step() == Practice::Step::Checking) {
        // A game of one position: the one that the move leads to.
        tempo::gui::ReviewRequest request;
        tab_->reviewId = reviewWorkerOf(*tab_).beginNext();
        request.id = tab_->reviewId;
        request.engine = reviewEngine();
        request.review = GameReview(tab_->practice->board(), {});
        request.startHistory = displayedHistory();
        request.startHistory.push_back(move);
        QMetaObject::invokeMethod(
            tab_->reviewWorker, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
    }
    refreshView();
}

void MainWindow::refreshPractice() {
    moveListPanel_->setPractice(tab_->practice.has_value() ? &*tab_->practice : nullptr);
    if (!tab_->practice.has_value()) {
        return;
    }
    analysisPanel_->showTab(AnalysisPanel::Tab::Analysis);
    boardStage_->evalBar()->hide();
    boardWidget_->setMoveRating(MoveRating::None);
    modeLabel_->setText("Practice");
    engineOutputPanel_->setAnalysisAvailable(false);
    engineOutputPanel_->setStatusMessage("The engine is quiet while you look for a better move.");
    const bool asking = tab_->practice->step() == Practice::Step::Asking;
    boardWidget_->setInteractive(asking);
    boardWidget_->setLegalMoves(asking ? tab_->practice->board().legalMoves() : std::vector<tempo::core::Move>{});
    if (tab_->practice->triedMove().has_value()) {
        boardWidget_->setLastMove(tab_->practice->triedMove());
        boardWidget_->showEngineMove(std::nullopt);
    } else if (asking) {
        boardWidget_->showEngineMove(tab_->practice->badMove(), true);
    } else {
        boardWidget_->showEngineMove(tab_->practice->bestMove());
    }
}

}  // namespace tempo::gui
