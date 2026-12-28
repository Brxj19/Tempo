#include "gui/mainwindow.hpp"

#include <algorithm>

#include <QDockWidget>
#include <QSettings>
#include <QTextEdit>

#include "core/variant.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/dialogs/new_tournament_dialog.hpp"
#include "gui/panels/engine_output_panel.hpp"
#include "gui/panels/tournament_panel.hpp"
#include "gui/tournament_worker.hpp"

namespace tempo::gui {

void MainWindow::launchNewTournamentDialog() {
    NewTournamentDialog dialog(preferences_, engines_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const auto config = dialog.buildConfig();
    if (!config.hasValue()) {
        return;
    }

    // There is one tournament at a time, and it keeps its tab.
    if (tournamentTab_ != nullptr) {
        if (tournamentRuns() &&
            !confirm("New Tournament", "A tournament is still running. Do you want to end it?", "End Tournament")) {
            return;
        }
        showTab(*tournamentTab_);
    } else {
        openTabForNewGame();
    }
    enterIdleBoardDemo(tempo::core::standardRules().initialBoard());
    tournamentTab_ = tab_;

    tempo::gui::TournamentStartRequest request;
    request.id = tournamentWorker_->beginNext();
    request.config = config.value();
    tournamentId_ = request.id;
    QMetaObject::invokeMethod(
        tournamentWorker_,
        "startTournament",
        Qt::QueuedConnection,
        Q_ARG(tempo::gui::TournamentStartRequest, request));
    tournamentDock_->show();
    tournamentDock_->raise();
    resizeDocks({moveDock_, tournamentDock_}, {1, 2}, Qt::Vertical);
    refreshView();
    updateStatus("Tournament started");
}

void MainWindow::leaveTournament() {
    tournamentWorker_->beginNext();
    tournamentTab_ = nullptr;
    latestTournamentSnapshot_ = {};
    tournamentPanel_->setSnapshot(latestTournamentSnapshot_);
    tournamentDock_->hide();
    liveTournamentGames_.clear();
    followedGameId_ = -1;
    selectedTournamentGameIndex_ = -1;
}

bool MainWindow::tournamentShown() const {
    return tournamentTab_ != nullptr && tab_ == tournamentTab_;
}

bool MainWindow::tournamentRuns() const {
    return tournamentTab_ != nullptr && !latestTournamentSnapshot_.finished;
}

void MainWindow::refreshTournamentView() {
    if (tournamentShown()) {
        refreshView();
    }
}

void MainWindow::handleTournamentSnapshot(
    quint64 tournamentId,
    const tempo::tournament::TournamentSnapshot& snapshot) {
    if (tournamentTab_ == nullptr || tournamentId != tournamentId_) {
        return;
    }
    latestTournamentSnapshot_ = snapshot;
    tournamentPanel_->setSnapshot(snapshot);

    const auto isRunning = [&](int gameId) {
        return std::any_of(
            snapshot.runningGames.begin(), snapshot.runningGames.end(),
            [&](const tempo::tournament::RunningGame& game) { return game.spec.id == gameId; });
    };
    for (auto game = liveTournamentGames_.begin(); game != liveTournamentGames_.end();) {
        game = isRunning(game->first) ? std::next(game) : liveTournamentGames_.erase(game);
    }

    // The board goes on with the next game, unless the user looks at a finished one.
    if (selectedTournamentGameIndex_ < 0 && !isRunning(followedGameId_)) {
        if (!snapshot.runningGames.empty()) {
            followTournamentGame(snapshot.runningGames.front().spec.id);
        } else if (snapshot.finished && !snapshot.completedGames.empty()) {
            showCompletedTournamentGame(static_cast<int>(snapshot.completedGames.size()) - 1);
        } else if (snapshot.finished) {
            // The game on the board was cut off, so its clock must not go on.
            tempo::match::GameSnapshot& game = tournamentTab_->state.snapshot;
            game.whiteClock = tempo::match::liveClock(game, tempo::core::Color::White);
            game.blackClock = tempo::match::liveClock(game, tempo::core::Color::Black);
            game.clockRunningFor.reset();
            game.result = {
                tempo::match::GameOutcome::Draw, tempo::match::GameTermination::Stopped, snapshot.statusMessage};
        }
    }
    refreshTournamentView();
}

void MainWindow::handleLiveTournamentGame(quint64 tournamentId, const tempo::tournament::LiveGame& game) {
    if (tournamentTab_ == nullptr || tournamentId != tournamentId_) {
        return;
    }
    liveTournamentGames_.insert_or_assign(game.spec.id, game);
    if (game.spec.id == followedGameId_) {
        showLiveTournamentGame();
    }
}

void MainWindow::followTournamentGame(int gameId) {
    if (gameId != followedGameId_ && analysisActive_ && tournamentShown()) {
        stopAnalysis();
    }
    selectedTournamentGameIndex_ = -1;
    followedGameId_ = gameId;
    tournamentPanel_->showSelection(gameId, -1);
    tournamentTab_->drawings.clear();
    // From the start of the game or from its newest move, not from where the last game was left.
    tournamentTab_->state = {};
    tournamentTab_->syncTree();
    tournamentTab_->node = tempo::pgn::GameTree::kStart;
    showLiveTournamentGame();
}

void MainWindow::showLiveTournamentGame() {
    const auto found = liveTournamentGames_.find(followedGameId_);
    if (found == liveTournamentGames_.end()) {
        return;
    }
    const tempo::tournament::LiveGame& live = found->second;
    const bool atNewestMove = tournamentTab_->atGameEnd();

    showTournamentPlayers(live.spec);
    tournamentTab_->request.startPosition = live.startPosition;
    tournamentTab_->state = {};
    tournamentTab_->state.snapshot = live.game;
    tournamentTab_->knownMoveCount = static_cast<int>(live.game.moves.size());
    tournamentTab_->syncTree();
    if (atNewestMove) {
        tournamentTab_->node = tournamentTab_->tree.lastGameNode();
    }
    refreshTournamentView();
}

void MainWindow::showCompletedTournamentGame(int index) {
    if (index < 0 || index >= static_cast<int>(latestTournamentSnapshot_.completedGames.size())) {
        return;
    }

    selectedTournamentGameIndex_ = index;
    tournamentTab_->drawings.clear();
    followedGameId_ = -1;
    tournamentPanel_->showSelection(-1, index);
    const tempo::tournament::CompletedGame& completed =
        latestTournamentSnapshot_.completedGames[static_cast<std::size_t>(index)];
    showTournamentPlayers(completed.spec);
    tournamentTab_->request.startPosition = completed.startPosition;

    tournamentTab_->state = {};
    tournamentTab_->state.snapshot.moves = completed.moves;
    tournamentTab_->state.snapshot.result = completed.result;
    tournamentTab_->state.snapshot.openingSource = completed.startPosition.openingSource;
    tempo::core::Board board = completed.startPosition.board;
    for (const tempo::match::MoveRecord& record : completed.moves) {
        board.makeMove(record.move);
    }
    tournamentTab_->state.snapshot.board = board;
    tournamentTab_->knownMoveCount = static_cast<int>(completed.moves.size());
    tournamentTab_->syncTree();
    tournamentTab_->node = tournamentTab_->tree.lastGameNode();
    refreshTournamentView();
    if (tournamentShown()) {
        pushAnalysisPosition();
    }
}

void MainWindow::showTournamentPlayers(const tempo::tournament::GameSpec& spec) {
    const auto& participants = latestTournamentSnapshot_.config.participants;
    const auto player = [&](int index) {
        const auto& participant = participants.at(static_cast<std::size_t>(index));
        return tempo::match::PlayerSpec{
            tempo::match::PlayerKind::Engine, participant.name, participant.engine, participant.bookConfig};
    };
    tournamentTab_->request.white = player(spec.whiteIndex);
    tournamentTab_->request.black = player(spec.blackIndex);
    tournamentTab_->request.timeControl = latestTournamentSnapshot_.config.timeControl;
}

}  // namespace tempo::gui
