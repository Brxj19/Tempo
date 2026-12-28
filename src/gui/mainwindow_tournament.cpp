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

    enterIdleBoardDemo(tempo::core::standardRules().initialBoard());
    tournamentMode_ = true;
    transcriptPanel_->clear();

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

void MainWindow::handleTournamentSnapshot(
    quint64 tournamentId,
    const tempo::tournament::TournamentSnapshot& snapshot) {
    if (!tournamentMode_ || tournamentId != tournamentId_) {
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
            tempo::match::GameSnapshot& game = latestGameState_.snapshot;
            game.whiteClock = tempo::match::liveClock(game, tempo::core::Color::White);
            game.blackClock = tempo::match::liveClock(game, tempo::core::Color::Black);
            game.clockRunningFor.reset();
            game.result = {
                tempo::match::GameOutcome::Draw, tempo::match::GameTermination::Stopped, snapshot.statusMessage};
        }
    }
    refreshView();
}

void MainWindow::handleLiveTournamentGame(quint64 tournamentId, const tempo::tournament::LiveGame& game) {
    if (!tournamentMode_ || tournamentId != tournamentId_) {
        return;
    }
    liveTournamentGames_.insert_or_assign(game.spec.id, game);
    if (game.spec.id == followedGameId_) {
        showLiveTournamentGame();
    }
}

void MainWindow::followTournamentGame(int gameId) {
    if (gameId != followedGameId_ && analysisActive_) {
        stopAnalysis();
    }
    selectedTournamentGameIndex_ = -1;
    followedGameId_ = gameId;
    tournamentPanel_->showSelection(gameId, -1);
    drawings_.clear();
    // From the start of the game or from its newest move, not from where the last game was left.
    latestGameState_ = {};
    currentPly_ = 0;
    showLiveTournamentGame();
}

void MainWindow::showLiveTournamentGame() {
    const auto found = liveTournamentGames_.find(followedGameId_);
    if (found == liveTournamentGames_.end()) {
        return;
    }
    const tempo::tournament::LiveGame& live = found->second;
    const bool atNewestMove = latestPlySelected();

    showTournamentPlayers(live.spec);
    currentRequest_.startPosition = live.startPosition;
    latestGameState_ = {};
    latestGameState_.snapshot = live.game;
    lastObservedMoveCount_ = static_cast<int>(live.game.moves.size());
    if (atNewestMove) {
        currentPly_ = lastObservedMoveCount_;
    }
    refreshView();
}

void MainWindow::showCompletedTournamentGame(int index) {
    if (index < 0 || index >= static_cast<int>(latestTournamentSnapshot_.completedGames.size())) {
        return;
    }

    selectedTournamentGameIndex_ = index;
    drawings_.clear();
    followedGameId_ = -1;
    tournamentPanel_->showSelection(-1, index);
    const tempo::tournament::CompletedGame& completed =
        latestTournamentSnapshot_.completedGames[static_cast<std::size_t>(index)];
    showTournamentPlayers(completed.spec);
    currentRequest_.startPosition = completed.startPosition;

    latestGameState_ = {};
    latestGameState_.snapshot.moves = completed.moves;
    latestGameState_.snapshot.result = completed.result;
    latestGameState_.snapshot.openingSource = completed.startPosition.openingSource;
    tempo::core::Board board = completed.startPosition.board;
    for (const tempo::match::MoveRecord& record : completed.moves) {
        board.makeMove(record.move);
    }
    latestGameState_.snapshot.board = board;
    lastObservedMoveCount_ = static_cast<int>(completed.moves.size());
    currentPly_ = lastObservedMoveCount_;
    refreshView();
    pushAnalysisPosition();
}

void MainWindow::showTournamentPlayers(const tempo::tournament::GameSpec& spec) {
    const auto& participants = latestTournamentSnapshot_.config.participants;
    const auto player = [&](int index) {
        const auto& participant = participants.at(static_cast<std::size_t>(index));
        return tempo::match::PlayerSpec{
            tempo::match::PlayerKind::Engine, participant.name, participant.engine, participant.bookConfig};
    };
    currentRequest_.white = player(spec.whiteIndex);
    currentRequest_.black = player(spec.blackIndex);
    currentRequest_.timeControl = latestTournamentSnapshot_.config.timeControl;
}

}  // namespace tempo::gui
