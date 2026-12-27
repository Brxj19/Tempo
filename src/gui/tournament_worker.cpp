#include "gui/tournament_worker.hpp"

namespace tempo::gui {

TournamentWorker::TournamentWorker(QObject* parent)
    : QObject(parent) {
    connectSignals();
}

void TournamentWorker::startTournament(const tempo::gui::TournamentStartRequest& request) {
    if (request.id == newestId_) {
        id_ = request.id;
        tournament_.start(request.config);
    }
}

quint64 TournamentWorker::beginNext() {
    const quint64 id = ++newestId_;
    tournament_.stop();
    return id;
}

void TournamentWorker::connectSignals() {
    tournament_.updated.connect([this](const tempo::tournament::TournamentSnapshot& snapshot) {
        emit snapshotUpdated(id_, snapshot);
    });
    tournament_.gameUpdated.connect([this](const tempo::tournament::LiveGame& game) {
        emit gameUpdated(id_, game);
    });
    tournament_.statusMessage.connect([this](const std::string& message) {
        emit statusMessage(QString::fromStdString(message));
    });
}

}  // namespace tempo::gui
