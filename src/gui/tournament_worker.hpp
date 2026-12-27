#pragma once

#include <atomic>

#include <QObject>

#include "gui/types.hpp"
#include "tournament/tournament.hpp"

namespace tempo::gui {

class TournamentWorker : public QObject {
    Q_OBJECT

public:
    explicit TournamentWorker(QObject* parent = nullptr);

    /// Ends the tournament that runs, if any, and gives the number for the next one. For any thread.
    quint64 beginNext();

signals:
    void snapshotUpdated(quint64 id, const tempo::tournament::TournamentSnapshot& snapshot);
    void gameUpdated(quint64 id, const tempo::tournament::LiveGame& game);
    void statusMessage(const QString& message);

public slots:
    void startTournament(const tempo::gui::TournamentStartRequest& request);

private:
    void connectSignals();

    std::atomic<quint64> newestId_{0};
    quint64 id_ = 0;
    tempo::tournament::Tournament tournament_;
};

}  // namespace tempo::gui
