#include "gui/mainwindow.hpp"

#include <algorithm>

#include "gui/analysis_text.hpp"
#include "gui/board/board_stage.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/eval_bar.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/move_list_panel.hpp"
#include "gui/review_worker.hpp"

namespace tempo::gui {

void MainWindow::startReview() {
    if (engines_.empty()) {
        engineManagerAction_->trigger();
        return;
    }
    if (gameIsRunning() || tournamentMode_ || latestGameState_.snapshot.moves.empty()) {
        return;
    }
    // Two engines at once would only slow each other down.
    stopAnalysis();
    endPractice();

    std::vector<tempo::core::Move> moves;
    for (const tempo::match::MoveRecord& record : latestGameState_.snapshot.moves) {
        moves.push_back(record.move);
    }
    review_ = GameReview(currentRequest_.startPosition.board, moves);
    reviewRunning_ = true;
    reviewId_ = reviewWorker_->beginNext();
    tempo::gui::ReviewRequest request;
    request.id = reviewId_;
    request.engine = reviewEngine();
    request.review = review_;
    request.startHistory = currentRequest_.startPosition.history;
    QMetaObject::invokeMethod(
        reviewWorker_, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
    refreshView();
}

const tempo::engine::EngineDefinition& MainWindow::reviewEngine() const {
    const int chosen = static_cast<int>(engineNames().indexOf(preferences_.analysisEngine));
    return engines_[static_cast<std::size_t>(std::max(0, chosen))];
}

void MainWindow::stopReview() {
    reviewId_ = reviewWorker_->beginNext();
    reviewRunning_ = false;
    review_ = {};
    refreshView();
}

void MainWindow::addReviewedPosition(quint64 reviewId, int ply, const tempo::gui::ReviewedPosition& position) {
    if (reviewId != reviewId_) {
        return;
    }
    if (practice_.has_value()) {
        practice_->judge(position.scoreForWhite);
        soundPlayer_.play(practice_->step() == Practice::Step::Solved ? SoundCue::Move : SoundCue::Error);
        refreshView();
        return;
    }
    if (!reviewRunning_) {
        return;
    }
    review_.setPosition(ply, position);
    reviewRunning_ = !review_.isComplete();
    refreshReview();
    if (!reviewRunning_) {
        updateStatus("The review is done. Click a mistake to see what was better.");
    }
}

void MainWindow::dropOutdatedReview() {
    const std::vector<tempo::match::MoveRecord>& moves = latestGameState_.snapshot.moves;
    const bool same = std::equal(
        moves.begin(), moves.end(), review_.moves().begin(), review_.moves().end(),
        [](const tempo::match::MoveRecord& record, const tempo::core::Move& move) { return record.move == move; });
    if (review_.isEmpty() ||
        (same && review_.boards().front().toFen() == currentRequest_.startPosition.board.toFen())) {
        return;
    }
    endPractice();
    reviewId_ = reviewWorker_->beginNext();
    reviewRunning_ = false;
    review_ = {};
}

void MainWindow::refreshReview() {
    const bool possible = !gameIsRunning() && !tournamentMode_ && !engines_.empty();
    reviewAction_->setEnabled(possible && !reviewRunning_ && !latestGameState_.snapshot.moves.empty());
    moveListPanel_->setReview(review_, reviewRunning_, reviewAction_->isEnabled() && review_.isEmpty());
    moveListPanel_->setCurrentPly(currentPly_);

    const auto& position = review_.position(currentPly_);
    boardStage_->evalBar()->setVisible(analysisActive_ || !review_.isEmpty());
    if (analysisActive_ || review_.isEmpty()) {
        return;
    }
    if (!position.has_value()) {
        boardStage_->evalBar()->clearScore();
        boardWidget_->showEngineMove(std::nullopt);
        return;
    }
    boardStage_->evalBar()->setScore(position->scoreForWhite);
    const tempo::core::Board board = displayedBoard();
    if (position->bestLine.empty()) {
        boardWidget_->showEngineMove(std::nullopt);
        engineOutputPanel_->setStatusMessage(finishedText(board));
        return;
    }
    boardWidget_->showEngineMove(position->bestLine.front());
    engineOutputPanel_->setStatusMessage(
        QStringLiteral("%1 Best move for %2: %3\nSwitch the analysis on to look deeper.")
            .arg(verdictText(position->scoreForWhite),
                 board.sideToMove() == tempo::core::Color::White ? QStringLiteral("White") : QStringLiteral("Black"),
                 numberedLine(board, position->bestLine, 1).section(' ', 1)));
}

}  // namespace tempo::gui
