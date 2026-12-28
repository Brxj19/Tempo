#pragma once

#include <atomic>

#include <QObject>
#include <QStringList>

#include "db/pgn_import.hpp"

namespace tempo::gui {

/// Reads PGN files into the database in a thread of its own, with its own connection to the file.
class ImportWorker : public QObject {
    Q_OBJECT

public:
    explicit ImportWorker(QString databasePath);

    /// The import ends after the games that it reads right now. What it added stays. Safe from other threads.
    void stop();

public slots:
    /// Folders stand for all PGN files in them and in the folders inside.
    void import(const QStringList& filesAndFolders);

signals:
    /// `done` is the part of all files together, from 0 to 1.
    void progressed(int added, double done);
    /// `report` says in a few words how it went, and `problems` has a line for each file that made trouble.
    void finished(const QString& report, const QStringList& problems);

private:
    QString databasePath_;
    std::atomic<bool> stopped_ = false;
};

/// "120 games added. 3 were there already."
[[nodiscard]] QString importReport(const tempo::db::ImportProgress& progress);

}  // namespace tempo::gui
