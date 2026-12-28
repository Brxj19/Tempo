#include "db/game_database.hpp"

#include <algorithm>
#include <map>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include "pgn/note.hpp"
#include "pgn/opening_names.hpp"

namespace tempo::db {
namespace {

using tempo::core::Color;
using tempo::core::Move;

/// Goes up when the tables change. A file of a newer Tempo is left alone.
constexpr int kTablesVersion = 1;
/// Another connection may write for a moment, for example an import.
constexpr int kBusyTimeoutMs = 10000;

constexpr const char* kInfoColumns = "id, white, black, result, date, event, eco, opening, plies, review IS NOT NULL, notes";

enum class Ending : int { None = 0, White = 1, Draw = 2, Black = 3 };

Ending endingOf(const std::string& result) {
    if (result == "1-0") {
        return Ending::White;
    }
    if (result == "0-1") {
        return Ending::Black;
    }
    return result == "1/2-1/2" ? Ending::Draw : Ending::None;
}

QString tagOf(const tempo::pgn::ImportedGame& game, const char* name) {
    const QString value = QString::fromStdString(tempo::pgn::findTagValue(game.tags, name).value_or(std::string()));
    return value == QLatin1String("?") ? QString() : value.trimmed();
}

/// A number for sorting, in which unknown parts of a date come first.
int dayOf(const QString& date) {
    QString digits = date;
    digits.replace('?', '0').remove('.');
    return digits.size() == 8 ? digits.toInt() : 0;
}

/// 0 stands for the end of a game.
int codeOf(const Move& move) {
    return static_cast<int>(move.from) | static_cast<int>(move.to) << 6 | static_cast<int>(move.promotion) << 12;
}

qint64 keyOf(const tempo::core::Board& board) {
    return static_cast<qint64>(tempo::pgn::positionKey(board));
}

/// Tells whether two games are the same one. Files from different places write events and rounds differently.
QByteArray fingerprintOf(const tempo::pgn::ImportedGame& game) {
    QCryptographicHash hash(QCryptographicHash::Sha1);
    for (const char* tag : {"White", "Black", "Date"}) {
        hash.addData(tagOf(game, tag).toLower().toUtf8());
        hash.addData(QByteArrayView("\n"));
    }
    hash.addData(QByteArray::fromStdString(game.initialBoard.toFen()));
    for (const tempo::pgn::ImportedMoveNode& node : game.mainline.moves) {
        hash.addData(QByteArray::number(codeOf(node.move)));
        hash.addData(QByteArrayView(" "));
    }
    return hash.result();
}

bool hasNotes(const tempo::pgn::ImportedVariation& line) {
    return !tempo::pgn::wordsOf(line.leadingComments).empty() ||
        std::any_of(line.moves.begin(), line.moves.end(), [](const tempo::pgn::ImportedMoveNode& node) {
            return !node.nags.empty() || !tempo::pgn::wordsOf(node.comments).empty() ||
                std::any_of(node.variations.begin(), node.variations.end(), hasNotes);
        });
}

struct Opening {
    QString eco;
    QString name;
};

/// The names of Tempo's own list where it knows the opening, so that they are the same for all games.
Opening openingOf(const tempo::pgn::ImportedGame& game) {
    std::vector<tempo::core::Board> positions{game.initialBoard};
    for (const tempo::pgn::ImportedMoveNode& node : game.mainline.moves) {
        if (positions.size() > GameDatabase::kIndexedPlies) {
            break;
        }
        positions.push_back(positions.back());
        positions.back().makeMove(node.move);
    }
    if (const auto known = tempo::pgn::openingNameOf(positions, positions.size() - 1U)) {
        return {QString::fromUtf8(known->eco.data(), static_cast<qsizetype>(known->eco.size())),
            QString::fromUtf8(known->name.data(), static_cast<qsizetype>(known->name.size()))};
    }
    return {tagOf(game, "ECO"), tagOf(game, "Opening")};
}

/// "%" and "_" in the words of the user are only letters.
QString pattern(const QString& text, bool anywhere) {
    QString escaped = text.trimmed();
    escaped.replace('\\', QLatin1String("\\\\")).replace('%', QLatin1String("\\%")).replace('_', QLatin1String("\\_"));
    return (anywhere ? QStringLiteral("%") : QString()) + escaped + QStringLiteral("%");
}

struct Condition {
    QString text;
    QVariantList values;
};

Condition conditionOf(const GameFilter& filter) {
    QStringList parts;
    QVariantList values;
    if (!filter.player.trimmed().isEmpty()) {
        const QString name = pattern(filter.player, true);
        const QString white = QStringLiteral("white LIKE ? ESCAPE '\\'");
        const QString black = QStringLiteral("black LIKE ? ESCAPE '\\'");
        if (filter.side.has_value()) {
            parts.push_back(*filter.side == Color::White ? white : black);
            values.push_back(name);
        } else {
            parts.push_back(QStringLiteral("(%1 OR %2)").arg(white, black));
            values << name << name;
        }
    }
    if (!filter.opening.trimmed().isEmpty()) {
        parts.push_back(QStringLiteral("(opening LIKE ? ESCAPE '\\' OR eco LIKE ? ESCAPE '\\')"));
        values << pattern(filter.opening, true) << pattern(filter.opening, false);
    }
    if (!filter.result.isEmpty()) {
        parts.push_back(QStringLiteral("result = ?"));
        values.push_back(filter.result);
    }
    if (filter.position.has_value()) {
        parts.push_back(QStringLiteral("id IN (SELECT game FROM positions WHERE key = ?)"));
        values.push_back(keyOf(*filter.position));
    }
    return {parts.isEmpty() ? QString() : QStringLiteral(" WHERE ") + parts.join(QStringLiteral(" AND ")), values};
}

GameInfo infoFrom(const QSqlQuery& query) {
    GameInfo info;
    info.id = query.value(0).toLongLong();
    info.white = query.value(1).toString();
    info.black = query.value(2).toString();
    info.result = query.value(3).toString();
    info.date = query.value(4).toString();
    info.event = query.value(5).toString();
    info.eco = query.value(6).toString();
    info.opening = query.value(7).toString();
    info.plies = query.value(8).toInt();
    info.reviewed = query.value(9).toBool();
    info.hasNotes = query.value(10).toBool();
    return info;
}

bool run(QSqlQuery& query, const QString& text, const QVariantList& values = {}) {
    if (!query.prepare(text)) {
        return false;
    }
    for (const QVariant& value : values) {
        // Qt writes a text that was never set, such as an event that nobody knows, as NULL.
        const bool noText = value.typeId() == QMetaType::QString && value.toString().isNull();
        query.addBindValue(noText ? QVariant(QStringLiteral("")) : value);
    }
    return query.exec();
}

/// An empty line keeps a game apart from the next one.
bool writeGame(const QString& pgn, QIODevice& output) {
    const QByteArray text = pgn.trimmed().toUtf8() + "\n\n";
    return output.write(text) == text.size();
}

/// The columns that adding and updating have in common, without the number of the game.
QVariantList valuesOf(const tempo::pgn::ImportedGame& game, const QByteArray& review, const QByteArray& fingerprint) {
    const QString date = tagOf(game, "Date");
    const Opening opening = openingOf(game);
    return {tagOf(game, "White"), tagOf(game, "Black"), QString::fromStdString(game.resultToken), date, dayOf(date),
        tagOf(game, "Event"), opening.eco, opening.name, static_cast<int>(game.mainline.moves.size()),
        hasNotes(game.mainline), QString::fromStdString(tempo::pgn::write(game)),
        review.isEmpty() ? QVariant() : QVariant(review), fingerprint};
}

}  // namespace

GameDatabase::GameDatabase(QString path)
    : path_(std::move(path)), connection_(QUuid::createUuid().toString(QUuid::WithoutBraces)) {}

GameDatabase::~GameDatabase() {
    if (QSqlDatabase::contains(connection_)) {
        QSqlDatabase::database(connection_, false).close();
        QSqlDatabase::removeDatabase(connection_);
    }
}

const QString& GameDatabase::path() const {
    return path_;
}

const QString& GameDatabase::error() const {
    return error_;
}

bool GameDatabase::fail(const QString& message) {
    error_ = message;
    return false;
}

bool GameDatabase::isOpen() const {
    return QSqlDatabase::contains(connection_) && QSqlDatabase::database(connection_, false).isOpen();
}

bool GameDatabase::open() {
    if (isOpen()) {
        return true;
    }
    QDir().mkpath(QFileInfo(path_).path());
    bool opened = false;
    {
        QSqlDatabase connection = QSqlDatabase::contains(connection_)
            ? QSqlDatabase::database(connection_, false)
            : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection_);
        connection.setDatabaseName(path_);
        connection.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(kBusyTimeoutMs));
        opened = connection.open();
        if (!opened) {
            return fail(connection.lastError().text());
        }
    }
    if (!prepareTables()) {
        QSqlDatabase::database(connection_, false).close();
        return false;
    }
    return true;
}

bool GameDatabase::prepareTables() {
    const QSqlDatabase connection = QSqlDatabase::database(connection_, false);
    QSqlQuery query(connection);
    // Readers go on while an import writes.
    const char* const settings[] = {"PRAGMA journal_mode = WAL", "PRAGMA synchronous = NORMAL"};
    for (const char* setting : settings) {
        if (!query.exec(QLatin1String(setting))) {
            return fail(query.lastError().text());
        }
    }
    if (!query.exec(QStringLiteral("PRAGMA user_version")) || !query.next()) {
        return fail(query.lastError().text());
    }
    const int version = query.value(0).toInt();
    query.finish();
    if (version > kTablesVersion) {
        return fail(QStringLiteral("The games were saved by a newer version of Tempo."));
    }
    if (version == kTablesVersion) {
        return true;
    }
    const QString tables[] = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS games (id INTEGER PRIMARY KEY, white TEXT NOT NULL COLLATE NOCASE, "
            "black TEXT NOT NULL COLLATE NOCASE, result TEXT NOT NULL, date TEXT NOT NULL, day INTEGER NOT NULL, "
            "event TEXT NOT NULL, eco TEXT NOT NULL, opening TEXT NOT NULL, plies INTEGER NOT NULL, "
            "notes INTEGER NOT NULL, pgn TEXT NOT NULL, review BLOB, fingerprint BLOB NOT NULL, added TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS games_by_day ON games (day DESC, id DESC)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS games_by_fingerprint ON games (fingerprint)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS positions (key INTEGER NOT NULL, move INTEGER NOT NULL, ending INTEGER NOT NULL, "
            "game INTEGER NOT NULL, PRIMARY KEY (key, move, ending, game)) WITHOUT ROWID"),
        QStringLiteral("PRAGMA user_version = %1").arg(kTablesVersion),
    };
    for (const QString& table : tables) {
        if (!query.exec(table)) {
            return fail(query.lastError().text());
        }
    }
    return true;
}

bool GameDatabase::beginBatch() {
    // It waits here for other writers, and not in the middle of the work.
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    return query.exec(QStringLiteral("BEGIN IMMEDIATE")) || fail(query.lastError().text());
}

bool GameDatabase::endBatch() {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    return query.exec(QStringLiteral("COMMIT")) || fail(query.lastError().text());
}

bool GameDatabase::writePositions(qint64 id, const tempo::pgn::ImportedGame& game) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    if (!query.prepare(QStringLiteral("INSERT OR IGNORE INTO positions (key, move, ending, game) VALUES (?, ?, ?, ?)"))) {
        return fail(query.lastError().text());
    }
    const int ending = static_cast<int>(endingOf(game.resultToken));
    tempo::core::Board board = game.initialBoard;
    const std::size_t length = game.mainline.moves.size();
    for (std::size_t ply = 0; ply <= length && ply <= static_cast<std::size_t>(kIndexedPlies); ++ply) {
        const bool last = ply == length || ply == static_cast<std::size_t>(kIndexedPlies);
        query.bindValue(0, keyOf(board));
        query.bindValue(1, last ? 0 : codeOf(game.mainline.moves[ply].move));
        query.bindValue(2, ending);
        query.bindValue(3, id);
        if (!query.exec()) {
            return fail(query.lastError().text());
        }
        if (!last) {
            board.makeMove(game.mainline.moves[ply].move);
        }
    }
    return true;
}

bool GameDatabase::removePositions(qint64 id, const tempo::pgn::ImportedGame& game) {
    // The keys come from the moves of the game, because a search for its number would read the whole index.
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    const std::vector<tempo::pgn::ImportedMoveNode>& moves = game.mainline.moves;
    tempo::core::Board board = game.initialBoard;
    for (std::size_t ply = 0; ply <= std::min<std::size_t>(moves.size(), kIndexedPlies); ++ply) {
        if (!run(query, QStringLiteral("DELETE FROM positions WHERE key = ? AND game = ?"), {keyOf(board), id})) {
            return fail(query.lastError().text());
        }
        if (ply < moves.size()) {
            board.makeMove(moves[ply].move);
        }
    }
    return true;
}

std::optional<qint64> GameDatabase::add(const tempo::pgn::ImportedGame& game, const QByteArray& review) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    // A game and its positions belong together, whether or not a batch runs already.
    if (!query.exec(QStringLiteral("SAVEPOINT one_game"))) {
        fail(query.lastError().text());
        return std::nullopt;
    }
    QVariantList values = valuesOf(game, review, fingerprintOf(game));
    values.push_back(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    const bool added = run(query, QStringLiteral(
        "INSERT INTO games (white, black, result, date, day, event, eco, opening, plies, notes, pgn, review, fingerprint, added) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"), values);
    const qint64 id = query.lastInsertId().toLongLong();
    if (!added) {
        fail(query.lastError().text());
    }
    if (!added || !writePositions(id, game)) {
        query.exec(QStringLiteral("ROLLBACK TO one_game"));
        query.exec(QStringLiteral("RELEASE one_game"));
        return std::nullopt;
    }
    if (!query.exec(QStringLiteral("RELEASE one_game"))) {
        fail(query.lastError().text());
        return std::nullopt;
    }
    return id;
}

bool GameDatabase::update(qint64 id, const tempo::pgn::ImportedGame& game, const QByteArray& review) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    if (!run(query, QStringLiteral("SELECT fingerprint, result FROM games WHERE id = ?"), {id})) {
        return fail(query.lastError().text());
    }
    if (!query.next()) {
        return fail(QStringLiteral("The game is not in the database any more."));
    }
    const QByteArray fingerprint = fingerprintOf(game);
    const bool sameMoves = query.value(0).toByteArray() == fingerprint &&
        query.value(1).toString().toStdString() == game.resultToken;
    query.finish();
    const std::optional<StoredGame> old = sameMoves ? std::nullopt : load(id);
    if (!query.exec(QStringLiteral("SAVEPOINT one_game"))) {
        return fail(query.lastError().text());
    }
    QVariantList values = valuesOf(game, review, fingerprint);
    values.push_back(id);
    // The positions only depend on the moves and the result, and writing them again takes longer than all the rest.
    bool done = !old.has_value() || removePositions(id, old->game);
    done = done && (run(query, QStringLiteral(
        "UPDATE games SET white = ?, black = ?, result = ?, date = ?, day = ?, event = ?, eco = ?, opening = ?, plies = ?, "
        "notes = ?, pgn = ?, review = ?, fingerprint = ? WHERE id = ?"), values) || fail(query.lastError().text()));
    done = done && (sameMoves || writePositions(id, game));
    if (!done) {
        query.exec(QStringLiteral("ROLLBACK TO one_game"));
    }
    return (query.exec(QStringLiteral("RELEASE one_game")) || fail(query.lastError().text())) && done;
}

bool GameDatabase::remove(const std::vector<qint64>& ids) {
    if (!beginBatch()) {
        return false;
    }
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    for (const qint64 id : ids) {
        const std::optional<StoredGame> stored = load(id);
        bool done = !stored.has_value() || removePositions(id, stored->game);
        done = done && run(query, QStringLiteral("DELETE FROM games WHERE id = ?"), {id});
        if (!done) {
            fail(query.lastError().text());
            query.exec(QStringLiteral("ROLLBACK"));
            return false;
        }
    }
    return endBatch();
}

bool GameDatabase::contains(const tempo::pgn::ImportedGame& game) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    return run(query, QStringLiteral("SELECT 1 FROM games WHERE fingerprint = ? LIMIT 1"), {fingerprintOf(game)}) &&
        query.next();
}

std::vector<GameInfo> GameDatabase::find(const GameFilter& filter, int limit, int offset) {
    Condition condition = conditionOf(filter);
    condition.values << limit << offset;
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    query.setForwardOnly(true);
    std::vector<GameInfo> games;
    if (!run(query, QStringLiteral("SELECT %1 FROM games%2 ORDER BY day DESC, id DESC LIMIT ? OFFSET ?")
                        .arg(QLatin1String(kInfoColumns), condition.text), condition.values)) {
        fail(query.lastError().text());
        return games;
    }
    while (query.next()) {
        games.push_back(infoFrom(query));
    }
    return games;
}

int GameDatabase::count(const GameFilter& filter) {
    const Condition condition = conditionOf(filter);
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    if (!run(query, QStringLiteral("SELECT COUNT(*) FROM games") + condition.text, condition.values) || !query.next()) {
        fail(query.lastError().text());
        return 0;
    }
    return query.value(0).toInt();
}

std::optional<StoredGame> GameDatabase::load(qint64 id) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    if (!run(query, QStringLiteral("SELECT %1, pgn, review FROM games WHERE id = ?").arg(QLatin1String(kInfoColumns)), {id}) ||
        !query.next()) {
        fail(query.lastError().isValid() ? query.lastError().text() : QStringLiteral("The game is not in the database any more."));
        return std::nullopt;
    }
    tempo::pgn::PgnFile file = tempo::pgn::readFile(query.value(11).toString().toStdString());
    if (file.games.empty()) {
        fail(file.problems.empty() ? QStringLiteral("The game is empty.") : QString::fromStdString(file.problems.front().message));
        return std::nullopt;
    }
    return StoredGame{infoFrom(query), std::move(file.games.front()), query.value(12).toByteArray()};
}

std::optional<int> GameDatabase::writePgn(const GameFilter& filter, QIODevice& output) {
    const Condition condition = conditionOf(filter);
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    // One game at a time, because all of them together may not fit into the memory.
    query.setForwardOnly(true);
    if (!run(query, QStringLiteral("SELECT pgn FROM games") + condition.text + QStringLiteral(" ORDER BY day DESC, id DESC"),
            condition.values)) {
        fail(query.lastError().text());
        return std::nullopt;
    }
    int written = 0;
    while (query.next()) {
        if (!writeGame(query.value(0).toString(), output)) {
            fail(output.errorString());
            return std::nullopt;
        }
        ++written;
    }
    if (query.lastError().isValid()) {
        fail(query.lastError().text());
        return std::nullopt;
    }
    return written;
}

std::optional<int> GameDatabase::writePgn(const std::vector<qint64>& ids, QIODevice& output) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    int written = 0;
    for (const qint64 id : ids) {
        if (!run(query, QStringLiteral("SELECT pgn FROM games WHERE id = ?"), {id})) {
            fail(query.lastError().text());
            return std::nullopt;
        }
        if (!query.next()) {
            continue;
        }
        if (!writeGame(query.value(0).toString(), output)) {
            fail(output.errorString());
            return std::nullopt;
        }
        ++written;
    }
    return written;
}

std::vector<MoveStatistics> GameDatabase::movesAt(const tempo::core::Board& board) {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    query.setForwardOnly(true);
    std::vector<MoveStatistics> found;
    if (!run(query, QStringLiteral("SELECT move, ending, COUNT(*) FROM positions WHERE key = ? AND move <> 0 GROUP BY move, ending"),
            {keyOf(board)})) {
        fail(query.lastError().text());
        return found;
    }
    std::map<int, MoveStatistics> byCode;
    while (query.next()) {
        MoveStatistics& statistics = byCode[query.value(0).toInt()];
        const int games = query.value(2).toInt();
        switch (static_cast<Ending>(query.value(1).toInt())) {
        case Ending::White: statistics.whiteWins += games; break;
        case Ending::Draw: statistics.draws += games; break;
        case Ending::Black: statistics.blackWins += games; break;
        case Ending::None: statistics.others += games; break;
        }
    }
    for (const Move& move : board.legalMoves()) {
        if (const auto known = byCode.find(codeOf(move)); known != byCode.end()) {
            known->second.move = move;
            found.push_back(known->second);
        }
    }
    std::stable_sort(found.begin(), found.end(), [](const MoveStatistics& left, const MoveStatistics& right) {
        return left.games() > right.games();
    });
    return found;
}

qint64 GameDatabase::version() {
    QSqlQuery query(QSqlDatabase::database(connection_, false));
    // SQLite counts the changes of other connections and those of this one apart.
    qint64 version = query.exec(QStringLiteral("PRAGMA data_version")) && query.next() ? query.value(0).toLongLong() << 32 : 0;
    if (query.exec(QStringLiteral("SELECT total_changes()")) && query.next()) {
        version += query.value(0).toLongLong();
    }
    return version;
}

}  // namespace tempo::db
