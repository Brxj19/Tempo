#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <QByteArray>
#include <QIODevice>
#include <QString>

#include "core/board.hpp"
#include "pgn/pgn.hpp"

namespace tempo::db {

/// What the list shows about a game.
struct GameInfo {
    qint64 id = 0;
    QString white;
    QString black;
    /// "1-0", "0-1", "1/2-1/2" or "*".
    QString result;
    /// As in PGN files: "2026.12.28", with question marks for what nobody knows.
    QString date;
    QString event;
    QString eco;
    QString opening;
    /// The number of moves of both sides together.
    int plies = 0;
    bool reviewed = false;
    bool hasNotes = false;
};

struct StoredGame {
    GameInfo info;
    tempo::pgn::ImportedGame game;
    /// What an engine found in the game, in the words of whoever stored it.
    QByteArray review;
};

/// Everything that is empty matches all games.
struct GameFilter {
    QString player;
    /// The side of this player.
    std::optional<tempo::core::Color> side;
    /// A part of the name of the opening, or the start of its code.
    QString opening;
    QString result;
    /// Only games that went through this position.
    std::optional<tempo::core::Board> position;
};

/// How the games went on from a position, and how they ended.
struct MoveStatistics {
    tempo::core::Move move;
    int whiteWins = 0;
    int draws = 0;
    int blackWins = 0;
    /// Games without a result.
    int others = 0;

    [[nodiscard]] int games() const { return whiteWins + draws + blackWins + others; }
};

/// All games of the user in one SQLite file, with an index of their positions. A connection belongs to the thread
/// that opened it. Other threads open their own on the same file.
class GameDatabase {
public:
    /// The first moves of a game are in the index of positions. Later ones hardly ever happen twice.
    static constexpr int kIndexedPlies = 60;

    explicit GameDatabase(QString path);
    ~GameDatabase();
    GameDatabase(const GameDatabase&) = delete;
    GameDatabase& operator=(const GameDatabase&) = delete;

    /// Makes the file when it isn't there yet.
    [[nodiscard]] bool open();
    [[nodiscard]] bool isOpen() const;
    [[nodiscard]] const QString& path() const;
    /// What went wrong the last time.
    [[nodiscard]] const QString& error() const;

    /// The number of the new game, or nothing after an error.
    std::optional<qint64> add(const tempo::pgn::ImportedGame& game, const QByteArray& review = {});
    /// The same game with new notes, variations, tags or moves.
    bool update(qint64 id, const tempo::pgn::ImportedGame& game, const QByteArray& review);
    bool remove(const std::vector<qint64>& ids);
    /// A game with the same players, date and moves is there.
    [[nodiscard]] bool contains(const tempo::pgn::ImportedGame& game);

    /// The newest games first.
    [[nodiscard]] std::vector<GameInfo> find(const GameFilter& filter, int limit, int offset = 0);
    [[nodiscard]] int count(const GameFilter& filter = {});
    [[nodiscard]] std::optional<StoredGame> load(qint64 id);
    /// The games as PGN, with their notes and variations, in the order of the list. Returns how many were written,
    /// or nothing after an error.
    std::optional<int> writePgn(const GameFilter& filter, QIODevice& output);
    std::optional<int> writePgn(const std::vector<qint64>& ids, QIODevice& output);
    /// The most played move first.
    [[nodiscard]] std::vector<MoveStatistics> movesAt(const tempo::core::Board& board);

    /// Another number after every change of the file, also by other connections.
    [[nodiscard]] qint64 version();

    /// Many games are written much faster together.
    bool beginBatch();
    bool endBatch();

private:
    bool prepareTables();
    bool writePositions(qint64 id, const tempo::pgn::ImportedGame& game);
    bool removePositions(qint64 id, const tempo::pgn::ImportedGame& game);
    bool fail(const QString& message);

    QString path_;
    QString connection_;
    QString error_;
};

}  // namespace tempo::db
