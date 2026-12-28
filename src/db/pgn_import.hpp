#pragma once

#include <functional>
#include <optional>

#include <QString>

#include "db/game_database.hpp"

namespace tempo::db {

struct ImportProgress {
    int added = 0;
    /// Games that were there already.
    int known = 0;
    /// Games that can't be read.
    int broken = 0;
    /// The part of the file that is read, from 0 to 1.
    double done = 0.0;
};

/// Reads the games of a PGN file into the database, a part at a time, so that a large file needs little memory.
/// `goOn` is asked after each part. What was added before it says no stays.
/// Nothing comes back when the file can't be read or the database can't be written.
[[nodiscard]] std::optional<ImportProgress> importPgn(
    GameDatabase& database,
    const QString& path,
    const std::function<bool(const ImportProgress&)>& goOn,
    QString* error);

}  // namespace tempo::db
