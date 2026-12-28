#include "gui/import_worker.hpp"

#include <QDirIterator>
#include <QFileInfo>

namespace tempo::gui {
namespace {

QString gamesText(int games) {
    return games == 1 ? QStringLiteral("1 game") : QStringLiteral("%1 games").arg(games);
}

}  // namespace

QString importReport(const tempo::db::ImportProgress& progress) {
    QStringList parts{gamesText(progress.added) + QStringLiteral(" added.")};
    if (progress.known > 0) {
        parts.push_back(gamesText(progress.known) +
            (progress.known == 1 ? QStringLiteral(" was there already.") : QStringLiteral(" were there already.")));
    }
    if (progress.broken > 0) {
        parts.push_back(gamesText(progress.broken) + QStringLiteral(" can't be read."));
    }
    return parts.join(' ');
}

ImportWorker::ImportWorker(QString databasePath) : databasePath_(std::move(databasePath)) {}

void ImportWorker::stop() {
    stopped_ = true;
}

void ImportWorker::import(const QStringList& filesAndFolders) {
    QStringList files;
    for (const QString& path : filesAndFolders) {
        if (!QFileInfo(path).isDir()) {
            files.push_back(path);
            continue;
        }
        QDirIterator found(path, {QStringLiteral("*.pgn")}, QDir::Files, QDirIterator::Subdirectories);
        while (found.hasNext() && !stopped_) {
            files.push_back(found.next());
        }
    }
    if (files.isEmpty() && !stopped_) {
        emit finished(QStringLiteral("There are no PGN files in this folder."), {});
        return;
    }
    tempo::db::GameDatabase database(databasePath_);
    if (!database.open()) {
        emit finished(QStringLiteral("The database can't be opened."), {database.error()});
        return;
    }
    qint64 size = 0;
    for (const QString& file : files) {
        size += QFileInfo(file).size();
    }
    tempo::db::ImportProgress total;
    qint64 read = 0;
    QStringList problems;
    for (const QString& file : files) {
        const qint64 fileSize = QFileInfo(file).size();
        const auto report = [&](const tempo::db::ImportProgress& progress) {
            const double done = static_cast<double>(read) + progress.done * static_cast<double>(fileSize);
            emit progressed(total.added + progress.added, size > 0 ? done / static_cast<double>(size) : 1.0);
            return !stopped_;
        };
        QString error;
        if (const auto progress = tempo::db::importPgn(database, file, report, &error)) {
            total.added += progress->added;
            total.known += progress->known;
            total.broken += progress->broken;
        } else {
            problems.push_back(QStringLiteral("%1: %2").arg(QFileInfo(file).fileName(), error));
        }
        read += fileSize;
        if (stopped_) {
            break;
        }
    }
    QStringList parts{stopped_ ? QStringLiteral("Stopped.") + ' ' + importReport(total) : importReport(total)};
    if (!problems.isEmpty()) {
        parts.push_back(problems.size() == 1 ? QStringLiteral("1 file could not be read.")
                                             : QStringLiteral("%1 files could not be read.").arg(problems.size()));
    }
    emit finished(parts.join(' '), problems);
}

}  // namespace tempo::gui
