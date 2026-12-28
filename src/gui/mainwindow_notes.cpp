#include "gui/mainwindow.hpp"

#include "gui/dialogs/game_details_dialog.hpp"
#include "gui/panels/analysis_panel.hpp"
#include "gui/panels/notes_panel.hpp"
#include "pgn/note.hpp"

namespace tempo::gui {

bool MainWindow::canWriteNotes() const {
    return !gameIsRunning() && !tournamentShown() && !tab_->practice.has_value();
}

void MainWindow::writeNote(int node, const QString& words) {
    if (!canWriteNotes() || tab_->tree.existing(node) != node) {
        return;
    }
    std::vector<std::string> comments = tab_->tree.node(node).comments;
    tempo::pgn::setWords(comments, words.toStdString());
    if (comments == tab_->tree.node(node).comments) {
        return;
    }
    tab_->tree.setComments(node, std::move(comments));
    noteChange(*tab_);
    refreshReview();
}

void MainWindow::toggleMark(MoveRating mark) {
    if (!canWriteNotes() || tab_->node == tempo::pgn::GameTree::kStart) {
        return;
    }
    tab_->setMark(tab_->node, tab_->markAt(tab_->node) == mark ? MoveRating::None : mark);
    noteChange(*tab_);
    refreshReview();
}

void MainWindow::editGameDetails() {
    const GameDetails before = gameDetails();
    // Only games that were not played here have a result that can be wrong.
    GameDetailsDialog dialog(before, !tab_->managed, this);
    const int id = tab_->id;
    if (dialog.exec() != QDialog::Accepted || tab_->id != id) {
        return;
    }
    const GameDetails after = dialog.details();
    tab_->request.white.name = after.white.isEmpty() ? "White" : after.white.toStdString();
    tab_->request.black.name = after.black.isEmpty() ? "Black" : after.black.toStdString();
    tab_->setTag("White", QString::fromStdString(tab_->request.white.name));
    tab_->setTag("Black", QString::fromStdString(tab_->request.black.name));
    tab_->setTag("Event", after.event);
    tab_->setTag("Date", after.date);
    tab_->setTag("Site", after.site);
    if (after.result != before.result) {
        tab_->setTag("Result", after.result);
        tab_->state.snapshot.result = resultFromToken(after.result.toStdString());
    }
    noteChange(*tab_);
    refreshView();
}

GameDetails MainWindow::gameDetails() const {
    return {tab_->tag("White"), tab_->tag("Black"), tab_->tag("Result"), tab_->tag("Event"), tab_->tag("Date"), tab_->tag("Site")};
}

void MainWindow::refreshNotes() {
    NotesPanel* notes = analysisPanel_->notes();
    notes->setGame(tab_->id, tab_->tree, tab_->node, drawingsAt(*tab_, tab_->node));
    notes->setDetails(gameDetails());
    notes->setStorage(tab_->databaseId.has_value() ? NotesPanel::Storage::Database : NotesPanel::Storage::OnlyHere,
        saveToDatabaseAction_->isEnabled());
    const bool possible = canWriteNotes() && tab_->node != tempo::pgn::GameTree::kStart;
    for (QAction* action : markActions_) {
        action->setEnabled(possible);
    }
}

}  // namespace tempo::gui
