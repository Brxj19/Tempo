#include "gui/tournament_worker.hpp"

namespace tempo::gui {

TournamentWorker::TournamentWorker(QObject* parent)
    : QObject(parent) {
    connectSignals();
}

void TournamentWorker::startTournament(const tempo::gui::TournamentStartRequest& request) {
    tournament_.start(request.config);
}

void TournamentWorker::stopTournament() {
    tournament_.stop();
}

void TournamentWorker::connectSignals() {
    tournament_.updated.connect([this](const tempo::tournament::TournamentSnapshot& snapshot) {
        emit snapshotUpdated(snapshot);
    });
    tournament_.gameFinished.connect([this](const tempo::tournament::CompletedGame& game) {
        emit completedGameAvailable(game);
    });
    tournament_.statusMessage.connect([this](const std::string& message) {
        emit statusMessage(QString::fromStdString(message));
    });
}

}  // namespace tempo::gui
