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
    if (gameIsRunning() || tournamentShown() || tab_->state.snapshot.moves.empty()) {
        return;
    }
    // Two engines at once would only slow each other down.
    stopAnalysis();
    endPractice(*tab_);

    std::vector<tempo::core::Move> moves;
    for (const tempo::match::MoveRecord& record : tab_->state.snapshot.moves) {
        moves.push_back(record.move);
    }
    tab_->review = GameReview(tab_->request.startPosition.board, moves);
    tab_->reviewRunning = true;
    tab_->reviewId = reviewWorkerOf(*tab_).beginNext();
    tempo::gui::ReviewRequest request;
    request.id = tab_->reviewId;
    request.engine = reviewEngine();
    request.review = tab_->review;
    request.startHistory = tab_->request.startPosition.history;
    QMetaObject::invokeMethod(
        tab_->reviewWorker, "review", Qt::QueuedConnection, Q_ARG(tempo::gui::ReviewRequest, request));
    refreshView();
}

const tempo::engine::EngineDefinition& MainWindow::reviewEngine() const {
    const int chosen = static_cast<int>(engineNames().indexOf(preferences_.analysisEngine));
    return engines_[static_cast<std::size_t>(std::max(0, chosen))];
}

void MainWindow::stopReview() {
    clearReview(*tab_);
    refreshView();
}

void MainWindow::clearReview(GameTab& tab) {
    if (tab.reviewWorker != nullptr) {
        tab.reviewId = tab.reviewWorker->beginNext();
    }
    tab.reviewRunning = false;
    tab.review = {};
}

void MainWindow::addReviewedPosition(GameTab& tab, int ply, const tempo::gui::ReviewedPosition& position) {
    const bool shown = &tab == tab_;
    if (tab.practice.has_value()) {
        tab.practice->judge(position.scoreForWhite);
        if (shown) {
            soundPlayer_.play(tab.practice->step() == Practice::Step::Solved ? SoundCue::Move : SoundCue::Error);
            refreshView();
        }
        return;
    }
    if (!tab.reviewRunning) {
        return;
    }
    tab.review.setPosition(ply, position);
    tab.reviewRunning = !tab.review.isComplete();
    if (shown) {
        refreshReview();
    }
    if (!tab.reviewRunning) {
        updateStatus(shown ? QStringLiteral("The review is done. Click a mistake to see what was better.")
                           : tab.title() + QStringLiteral(": the review is done"));
    }
}

void MainWindow::dropOutdatedReview() {
    const std::vector<tempo::match::MoveRecord>& moves = tab_->state.snapshot.moves;
    const bool same = std::equal(
        moves.begin(), moves.end(), tab_->review.moves().begin(), tab_->review.moves().end(),
        [](const tempo::match::MoveRecord& record, const tempo::core::Move& move) { return record.move == move; });
    if (tab_->review.isEmpty() ||
        (same && tab_->review.boards().front().toFen() == tab_->request.startPosition.board.toFen())) {
        return;
    }
    endPractice(*tab_);
    clearReview(*tab_);
}

void MainWindow::refreshReview() {
    const bool possible = !gameIsRunning() && !tournamentShown() && !engines_.empty();
    reviewAction_->setEnabled(possible && !tab_->reviewRunning && !tab_->state.snapshot.moves.empty());
    moveListPanel_->setGameChangeable(!tab_->managed);
    moveListPanel_->setGame(tab_->tree, tab_->node, tab_->review, tab_->reviewRunning,
        reviewAction_->isEnabled() && tab_->review.isEmpty());

    // The review knows only the positions of the game.
    const std::optional<ReviewedPosition> position = tab_->tree.inGame(tab_->node)
        ? tab_->review.position(tab_->tree.node(tab_->node).ply) : std::nullopt;
    boardStage_->evalBar()->setVisible(analysisActive_ || !tab_->review.isEmpty());
    if (analysisActive_ || tab_->review.isEmpty()) {
        return;
    }
    if (!position.has_value()) {
        boardStage_->evalBar()->clearScore();
        boardWidget_->showEngineMove(std::nullopt);
        if (!tab_->tree.inGame(tab_->node) && !tab_->reviewRunning) {
            engineOutputPanel_->setStatusMessage("Switch the analysis on to see what this variation is worth.");
        }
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
