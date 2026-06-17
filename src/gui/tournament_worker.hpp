#pragma once

#include <QObject>

#include "gui/types.hpp"
#include "tournament/tournament.hpp"

namespace tempo::gui {

class TournamentWorker : public QObject {
    Q_OBJECT

public:
    explicit TournamentWorker(QObject* parent = nullptr);

signals:
    void snapshotUpdated(const tempo::tournament::TournamentSnapshot& snapshot);
    void completedGameAvailable(const tempo::tournament::CompletedGame& game);
    void statusMessage(const QString& message);

public slots:
    void startTournament(const tempo::gui::TournamentStartRequest& request);
    void stopTournament();

private:
    void connectSignals();

    tempo::tournament::Tournament tournament_;
};

}  // namespace tempo::gui
