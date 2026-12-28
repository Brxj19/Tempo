#include "db/pgn_import.hpp"

#include <QFile>

namespace tempo::db {
namespace {

/// Large enough to write many games together, and small enough that nobody waits long for the end of a part.
constexpr qsizetype kPartSize = 128 * 1024;

}  // namespace

std::optional<ImportProgress> importPgn(
    GameDatabase& database,
    const QString& path,
    const std::function<bool(const ImportProgress&)>& goOn,
    QString* error) {
    const auto failed = [&](const QString& message) {
        *error = message;
        return std::nullopt;
    };
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return failed(file.errorString());
    }

    ImportProgress progress;
    QByteArray part;
    const auto store = [&]() {
        const tempo::pgn::PgnFile games = tempo::pgn::readFile(std::string_view(part.constData(), static_cast<std::size_t>(part.size())));
        part.clear();
        for (const tempo::pgn::PgnError& problem : games.problems) {
            progress.broken += problem.code == tempo::pgn::PgnErrorCode::EmptyInput ? 0 : 1;
        }
        if (!database.beginBatch()) {
            return false;
        }
        for (const tempo::pgn::ImportedGame& game : games.games) {
            if (game.mainline.moves.empty()) {
                continue;
            }
            if (database.contains(game)) {
                ++progress.known;
            } else if (database.add(game).has_value()) {
                ++progress.added;
            } else {
                // What was added so far stays, and the error too.
                (void)database.endBatch();
                return false;
            }
        }
        return database.endBatch();
    };

    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        // The first tag of every game is its event, so a file can be cut there.
        if (part.size() >= kPartSize && line.startsWith("[Event ")) {
            if (!store()) {
                return failed(database.error());
            }
            progress.done = static_cast<double>(file.pos()) / static_cast<double>(file.size());
            if (!goOn(progress)) {
                return progress;
            }
        }
        part += line;
    }
    if (!part.trimmed().isEmpty() && !store()) {
        return failed(database.error());
    }
    progress.done = 1.0;
    (void)goOn(progress);
    return progress;
}

}  // namespace tempo::db
