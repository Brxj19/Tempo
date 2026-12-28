#include "gui/mainwindow.hpp"

#include "gui/board/board_widget.hpp"
#include "gui/panels/move_list_panel.hpp"

namespace tempo::gui {

void MainWindow::showNode(int node) {
    endPractice(*tab_);
    const int previous = tab_->node;
    tab_->node = tab_->tree.existing(node);
    refreshView();
    const tempo::pgn::GameTree::Node& shown = tab_->tree.node(tab_->node);
    if (shown.ply > tab_->tree.node(previous).ply) {
        soundPlayer_.play(moveCue(shown.move, shown.board));
    }
    pushAnalysisPosition();
}

bool MainWindow::canExplore() const {
    return !gameIsRunning() && !tournamentShown() && !tab_->practice.has_value() &&
        (tab_->isRecord() || !tab_->atGameEnd());
}

void MainWindow::explore(const tempo::core::Move& move) {
    if (!displayedBoard().isLegal(move)) {
        showError("That move is not legal in the current position");
        return;
    }
    showNode(tab_->tree.add(tab_->node, move));
    noteChange(*tab_);
    // Whoever tries something in a finished game wants to know what it is worth.
    if (!analysisActive_ && !tab_->analysisDeclined && !engines_.empty() && tab_->isRecord() &&
        !tab_->tree.inGame(tab_->node)) {
        startAnalysis();
    }
}

void MainWindow::removeVariation(int node) {
    if (tab_->tree.inGame(node)) {
        return;
    }
    tab_->tree.remove(node);
    noteChange(*tab_);
    // When the shown position went with it, the last one before it is shown.
    showNode(tab_->node);
}

void MainWindow::makeMainLine(int node) {
    if (tab_->managed || tab_->tree.inGame(node)) {
        return;
    }
    tab_->tree.makeGame(node);
    tempo::match::GameSnapshot& snapshot = tab_->state.snapshot;
    snapshot.moves.clear();
    for (int ply = 1; ply <= tab_->tree.gameLength(); ++ply) {
        const tempo::pgn::GameTree::Node& position = tab_->tree.node(tab_->tree.gameNode(ply));
        tempo::match::MoveRecord record;
        record.side = tab_->tree.node(position.parent).board.sideToMove();
        record.move = position.move;
        record.san = position.san;
        snapshot.moves.push_back(record);
    }
    snapshot.board = tab_->tree.node(tab_->tree.lastGameNode()).board;
    snapshot.result = mapBoardResult(snapshot.board.result());
    tab_->state.legalMoves = snapshot.board.legalMoves();
    tab_->state.interactive = !tab_->state.legalMoves.empty();
    tab_->knownMoveCount = tab_->tree.gameLength();
    noteChange(*tab_);
    refreshView();
    updateStatus("The variation is the main line now");
}

}  // namespace tempo::gui
