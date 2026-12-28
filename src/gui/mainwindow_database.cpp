#include "gui/mainwindow.hpp"

#include <algorithm>

#include <QAction>
#include <QTimer>

#include "gui/board/board_widget.hpp"
#include "gui/dialogs/database_dialog.hpp"
#include "gui/settings.hpp"
#include "gui/stored_review.hpp"

namespace tempo::gui {
namespace {

constexpr int kSaveDelayMs = 1000;

}  // namespace

void MainWindow::openDatabase() {
    database_ = std::make_unique<tempo::db::GameDatabase>(databasePath(*settings_));
    saveTimer_ = new QTimer(this);
    saveTimer_->setSingleShot(true);
    saveTimer_->setInterval(kSaveDelayMs);
    connect(saveTimer_, &QTimer::timeout, this, &MainWindow::storeChanges);
    if (!database_->open()) {
        // The window has to be complete before it can show a message.
        QTimer::singleShot(0, this, [this]() {
            showError("Your games can't be saved. The file " + database_->path() + " can't be used: " + database_->error());
        });
    }
}

void MainWindow::storeGame(GameTab& tab) {
    if (!database_->isOpen() || tab.state.snapshot.moves.empty()) {
        return;
    }
    const tempo::pgn::ImportedGame game = gameOf(tab);
    const QByteArray review = storedReview(tab);
    bool saved = false;
    if (tab.databaseId.has_value()) {
        saved = database_->update(*tab.databaseId, game, review);
    } else {
        tab.databaseId = database_->add(game, review);
        saved = tab.databaseId.has_value();
    }
    tab.unsaved = !saved;
    if (!saved) {
        showError("The game can't be saved: " + database_->error());
        return;
    }
    if (databaseDialog_ != nullptr && databaseDialog_->isVisible()) {
        databaseDialog_->refresh();
    }
}

void MainWindow::noteChange(GameTab& tab) {
    if (tab.databaseId.has_value()) {
        tab.unsaved = true;
        saveTimer_->start();
    }
}

void MainWindow::storeChanges() {
    saveTimer_->stop();
    for (const auto& tab : tabs_) {
        if (tab->unsaved) {
            storeGame(*tab);
        }
    }
}

void MainWindow::saveToDatabase() {
    storeGame(*tab_);
    refreshView();
    if (tab_->databaseId.has_value()) {
        updateStatus("The game is in your database now. Later changes are saved too.");
    }
}

void MainWindow::showDatabase(const std::optional<tempo::core::Board>& position) {
    if (!database_->isOpen()) {
        showError("The games database can't be used: " + database_->error());
        return;
    }
    storeChanges();
    if (databaseDialog_ == nullptr) {
        databaseDialog_ = new DatabaseDialog(*database_, this);
        connect(databaseDialog_, &DatabaseDialog::gameChosen, this, &MainWindow::openStoredGame);
        connect(databaseDialog_, &DatabaseDialog::gamesDeleted, this, [this](const std::vector<qint64>& ids) {
            // An open game stays in its tab, and can be saved again from there.
            for (const auto& tab : tabs_) {
                if (tab->databaseId.has_value() && std::find(ids.begin(), ids.end(), *tab->databaseId) != ids.end()) {
                    tab->databaseId.reset();
                    tab->unsaved = false;
                }
            }
            refreshView();
        });
        connect(databaseDialog_, &DatabaseDialog::gamesImported, this, &MainWindow::refreshView);
    } else {
        databaseDialog_->refresh();
    }
    databaseDialog_->setPosition(position);
    databaseDialog_->show();
    databaseDialog_->raise();
    databaseDialog_->activateWindow();
}

void MainWindow::importPgnFiles() {
    showDatabase();
    if (databaseDialog_ != nullptr) {
        databaseDialog_->import();
    }
}

void MainWindow::openStoredGame(qint64 id) {
    const auto open = std::find_if(tabs_.begin(), tabs_.end(), [&](const auto& tab) { return tab->databaseId == id; });
    if (open != tabs_.end()) {
        showTab(**open);
        return;
    }
    const std::optional<tempo::db::StoredGame> stored = database_->load(id);
    if (!stored.has_value()) {
        showError("The game can't be opened: " + database_->error());
        return;
    }
    // The game is what the user wants to see now. The list comes back with the same search.
    if (databaseDialog_ != nullptr) {
        databaseDialog_->hide();
    }
    showImportedGame(stored->game);
    tab_->databaseId = id;
    restoreReview(*tab_, stored->review);
    refreshView();
    activateWindow();
    boardWidget_->setFocus();
}

}  // namespace tempo::gui
