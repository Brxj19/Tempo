#include "gui/mainwindow.hpp"

#include <QAction>
#include <QLabel>
#include <QStatusBar>

#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/review_worker.hpp"

namespace tempo::gui {

void MainWindow::startPractice(tempo::core::Color side) {
    if (reviewRunning_ || Practice::mistakes(review_, side).empty()) {
        return;
    }
    stopAnalysis();
    flippedBeforePractice_ = currentBoardFlipped_;
    currentBoardFlipped_ = side == tempo::core::Color::Black;
    practice_.emplace(review_, side);
    statusBar()->clearMessage();
    showPractice();
}

void MainWindow::showPractice() {
    currentPly_ = practice_->ply();
    refreshView();
    boardWidget_->setFocus();
}

void MainWindow::endPractice() {
    if (!practice_.has_value()) {
        return;
    }
    reviewId_ = reviewWorker_->beginNext();
    practice_.reset();
    currentBoardFlipped_ = flippedBeforePractice_;
    flipBoardAction_->setChecked(currentBoardFlipped_);
}

void MainWindow::tryPracticeMove(const tempo::core::Move& move) {
    tempo::core::Board after = practice_->board();
    after.makeMove(move);
    practice_->tryMove(move);
    soundPlayer_.play(moveCue(move, after));
    if (practice_->step() == Practice::Step::Checking) {
        // A game of one position: the one that the move leads to.
        tempo::gui::ReviewRequest request;
        reviewId_ = reviewWorker_->beginNext();
        request.id = reviewId_;
        request.engine = reviewEngine();
        request.review = GameReview(practice_->board(), {});
        request.startHistory = displayedHistory();
        request.startHistory.push_back(move);
        QMetaObject::invokeMethod(
            reviewWorker_, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
    }
    refreshView();
}

void MainWindow::refreshPractice() {
    moveListPanel_->setPractice(practice_.has_value() ? &*practice_ : nullptr);
    if (!practice_.has_value()) {
        return;
    }
    boardStage_->evalBar()->hide();
    modeLabel_->setText("Practice");
    engineOutputPanel_->setAnalysisAvailable(false);
    engineOutputPanel_->setStatusMessage("The engine is quiet while you look for a better move.");
    const bool asking = practice_->step() == Practice::Step::Asking;
    boardWidget_->setInteractive(asking);
    boardWidget_->setLegalMoves(asking ? practice_->board().legalMoves() : std::vector<tempo::core::Move>{});
    if (practice_->triedMove().has_value()) {
        boardWidget_->setLastMove(practice_->triedMove());
        boardWidget_->showEngineMove(std::nullopt);
    } else if (asking) {
        boardWidget_->showEngineMove(practice_->badMove(), true);
    } else {
        boardWidget_->showEngineMove(practice_->bestMove());
    }
}

}  // namespace tempo::gui
