#include <string>
#include <vector>

#include <QBuffer>
#include <QFile>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "db/game_database.hpp"
#include "db/pgn_import.hpp"
#include "pgn/pgn.hpp"

namespace tempo::db {
namespace {

std::string pgnOf(const std::string& white, const std::string& black, const std::string& date, const std::string& result,
    const std::string& moves) {
    return "[Event \"Club\"]\n[Site \"?\"]\n[Date \"" + date + "\"]\n[Round \"1\"]\n[White \"" + white + "\"]\n[Black \"" + black +
        "\"]\n[Result \"" + result + "\"]\n\n" + moves + " " + result + "\n\n";
}

tempo::pgn::ImportedGame gameOf(const std::string& text) {
    const auto file = tempo::pgn::readFile(text);
    EXPECT_EQ(file.games.size(), 1U);
    return file.games.front();
}

tempo::core::Board after(const std::vector<const char*>& moves) {
    auto board = tempo::core::standardRules().initialBoard();
    for (const char* san : moves) {
        board.makeMove(tempo::core::moveFromSan(san, board).value());
    }
    return board;
}

class DatabaseTest : public ::testing::Test {
protected:
    void SetUp() override { ASSERT_TRUE(database.open()) << database.error().toStdString(); }

    QTemporaryDir folder;
    GameDatabase database{folder.filePath("deeper/games.db")};
};

const std::string kItalian = pgnOf("Anna", "Ben", "2026.12.28", "1-0", "1. e4 e5 2. Nf3 Nc6 3. Bc4 {quiet} Bc5");
const std::string kTwoKnights = pgnOf("Ben", "TOTO", "2026.12.27", "0-1", "1. e4 e5 2. Nf3 Nc6 3. Bc4 Nf6");
const std::string kSicilian = pgnOf("TOTO", "Anna", "2026.??.??", "1/2-1/2", "1. e4 c5 2. Nf3 d6");
const std::string kUnfinished = pgnOf("100%", "Anna", "2025.01.02", "*", "1. d4 d5 2. c4");

// REQ-DB-01b: search by player, opening, colour and result.
TEST_F(DatabaseTest, FindsGamesByWhatIsKnownAboutThem) {
    for (const std::string& text : {kItalian, kTwoKnights, kSicilian, kUnfinished}) {
        ASSERT_TRUE(database.add(gameOf(text)).has_value()) << database.error().toStdString();
    }
    const auto whites = [&](const GameFilter& filter) {
        QStringList names;
        for (const GameInfo& info : database.find(filter, 10)) {
            names.push_back(info.white);
        }
        EXPECT_EQ(database.count(filter), names.size());
        return names;
    };
    GameFilter filter;
    EXPECT_EQ(whites(filter), QStringList({"Anna", "Ben", "TOTO", "100%"}));
    filter.player = "ann";
    EXPECT_EQ(whites(filter), QStringList({"Anna", "TOTO", "100%"}));
    filter.side = tempo::core::Color::Black;
    EXPECT_EQ(whites(filter), QStringList({"TOTO", "100%"}));
    filter.result = "1/2-1/2";
    EXPECT_EQ(whites(filter), QStringList({"TOTO"}));
    filter = {};
    filter.player = "%";
    EXPECT_EQ(whites(filter), QStringList({"100%"}));
    filter = {};
    filter.opening = "sicil";
    EXPECT_EQ(whites(filter), QStringList({"TOTO"}));
    filter.opening = "C5";
    EXPECT_EQ(whites(filter), QStringList({"Anna", "Ben"}));
    filter = {};
    filter.position = after({"e4", "e5", "Nf3", "Nc6", "Bc4"});
    EXPECT_EQ(whites(filter), QStringList({"Anna", "Ben"}));

    EXPECT_EQ(database.find({}, 2, 1).size(), 2U);
    const GameInfo newest = database.find({}, 1).front();
    EXPECT_EQ(newest.eco, "C50");
    EXPECT_EQ(newest.opening, "Italian Game: Giuoco Piano");
    EXPECT_EQ(newest.plies, 6);
    EXPECT_TRUE(newest.hasNotes);
    EXPECT_FALSE(newest.reviewed);
}

// REQ-DB-01c: how the games went on, also by another order of moves.
TEST_F(DatabaseTest, CountsTheMovesOfAPosition) {
    for (const std::string& text : {kItalian, kTwoKnights, kSicilian}) {
        ASSERT_TRUE(database.add(gameOf(text)).has_value());
    }
    ASSERT_TRUE(database.add(gameOf(pgnOf("A", "B", "2020.01.01", "1-0", "1. Nf3 Nc6 2. e4 e5 3. Bc4 Bc5"))).has_value());
    const auto moves = database.movesAt(after({"e4"}));
    ASSERT_EQ(moves.size(), 2U);
    EXPECT_EQ(tempo::core::moveToSan(moves[0].move, after({"e4"})), "e5");
    EXPECT_EQ(moves[0].games(), 2);
    EXPECT_EQ(moves[0].whiteWins, 1);
    EXPECT_EQ(moves[0].blackWins, 1);
    EXPECT_EQ(moves[1].draws, 1);
    const auto replies = database.movesAt(after({"e4", "e5", "Nf3", "Nc6", "Bc4"}));
    ASSERT_EQ(replies.size(), 2U);
    EXPECT_EQ(replies[0].whiteWins, 2);
    EXPECT_TRUE(database.movesAt(after({"e4", "e5", "Nf3", "Nc6", "Bc4", "Bc5"})).empty());
    EXPECT_TRUE(database.movesAt(after({"a4"})).empty());
}

// REQ-DB-01a: notes, variations and the review come back, and a changed game is not a second one.
TEST_F(DatabaseTest, KeepsEverythingOfAGame) {
    const auto id = database.add(gameOf(kItalian), "review");
    ASSERT_TRUE(id.has_value());
    auto stored = database.load(*id);
    ASSERT_TRUE(stored.has_value());
    EXPECT_EQ(stored->review, "review");
    EXPECT_EQ(tempo::pgn::write(stored->game), tempo::pgn::write(gameOf(kItalian)));

    ASSERT_TRUE(database.update(*id, gameOf(pgnOf("Anna", "Ben", "2026.12.28", "0-1",
        "1. e4 e5 2. f4 $6 {Brave} (2. Nf3 Nc6) 2... exf4")), {}));
    EXPECT_EQ(database.count(), 1);
    stored = database.load(*id);
    ASSERT_TRUE(stored.has_value());
    EXPECT_TRUE(stored->review.isEmpty());
    EXPECT_EQ(stored->game.mainline.moves[2].variations.size(), 1U);
    EXPECT_TRUE(database.movesAt(after({"e4", "e5", "Nf3"})).empty());
    EXPECT_EQ(database.movesAt(after({"e4", "e5"})).front().blackWins, 1);

    // Another connection sees it too, for example after a restart.
    GameDatabase second(database.path());
    ASSERT_TRUE(second.open());
    EXPECT_EQ(second.count(), 1);
    ASSERT_TRUE(second.remove({*id}));
    EXPECT_EQ(database.count(), 0);
    EXPECT_TRUE(database.movesAt(after({"e4"})).empty());
    EXPECT_FALSE(database.load(*id).has_value());
    EXPECT_FALSE(database.update(*id, gameOf(kItalian), {}));
}

// REQ-DB-01d
TEST_F(DatabaseTest, ImportsAFileOnlyOnce) {
    const QString path = folder.filePath("games.pgn");
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::fromStdString(
        kItalian + kTwoKnights + pgnOf("X", "Y", "2020.01.01", "1-0", "1. e4 e4") + kSicilian + kItalian));
    file.close();
    QString error;
    const auto always = [](const ImportProgress&) { return true; };
    auto progress = importPgn(database, path, always, &error);
    ASSERT_TRUE(progress.has_value()) << error.toStdString();
    EXPECT_EQ(progress->added, 3);
    EXPECT_EQ(progress->known, 1);
    EXPECT_EQ(progress->broken, 1);
    EXPECT_DOUBLE_EQ(progress->done, 1.0);
    progress = importPgn(database, path, always, &error);
    EXPECT_EQ(progress->added, 0);
    EXPECT_EQ(progress->known, 4);
    EXPECT_EQ(database.count(), 3);
    EXPECT_FALSE(importPgn(database, folder.filePath("missing.pgn"), always, &error).has_value());
    EXPECT_FALSE(error.isEmpty());
}

// REQ-DB-01e: what is exported can be imported again, with everything in it.
TEST_F(DatabaseTest, ExportsGamesInTheOrderOfTheList) {
    std::vector<qint64> ids;
    for (const std::string& text : {kItalian, kTwoKnights, kSicilian}) {
        ids.push_back(database.add(gameOf(text)).value());
    }
    QBuffer all;
    ASSERT_TRUE(all.open(QIODevice::WriteOnly));
    EXPECT_EQ(database.writePgn(GameFilter{}, all), 3);
    const auto file = tempo::pgn::readFile(all.data().toStdString());
    EXPECT_TRUE(file.problems.empty());
    ASSERT_EQ(file.games.size(), 3U);
    EXPECT_EQ(tempo::pgn::write(file.games[0]), tempo::pgn::write(gameOf(kItalian)));
    EXPECT_EQ(tempo::pgn::write(file.games[1]), tempo::pgn::write(gameOf(kTwoKnights)));
    EXPECT_TRUE(all.data().contains("{quiet}"));

    QBuffer draws;
    ASSERT_TRUE(draws.open(QIODevice::WriteOnly));
    GameFilter filter;
    filter.result = "1/2-1/2";
    EXPECT_EQ(database.writePgn(filter, draws), 1);
    QBuffer chosen;
    ASSERT_TRUE(chosen.open(QIODevice::WriteOnly));
    EXPECT_EQ(database.writePgn(std::vector<qint64>{ids[2]}, chosen), 1);
    EXPECT_EQ(chosen.data(), draws.data());

    QBuffer closed;
    EXPECT_FALSE(database.writePgn(GameFilter{}, closed).has_value());
    EXPECT_FALSE(database.error().isEmpty());
}

// REQ-DB-01a, REQ-DB-01d: many programs leave out what they don't know.
TEST_F(DatabaseTest, GamesWithoutTagsAreGamesToo) {
    const QString path = folder.filePath("bare.pgn");
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("[Event \"?\"]\n[White \"Anna\"]\n[Black \"TCE\"]\n[Result \"0-1\"]\n\n1. e4 e5 0-1\n\n"
               "[White \"Anna\"]\n[Result \"*\"]\n\n1. a3 h6 2. a4 h5 *\n");
    file.close();
    QString error;
    const auto progress = importPgn(database, path, [](const ImportProgress&) { return true; }, &error);
    ASSERT_TRUE(progress.has_value()) << error.toStdString();
    EXPECT_EQ(progress->added, 2);
    const auto found = database.find({}, 10);
    ASSERT_EQ(found.size(), 2U);
    EXPECT_EQ(found[0].event, "");
    const auto stored = database.load(found[0].id);
    ASSERT_TRUE(stored.has_value());
    EXPECT_TRUE(database.update(found[0].id, stored->game, {})) << database.error().toStdString();
}

// NFR-04: a large file can be stopped, and what was read stays.
TEST_F(DatabaseTest, AnImportCanBeStopped) {
    const QString path = folder.filePath("large.pgn");
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    const std::string moves = "{" + std::string(4000, 'x') + "} 1. e4 e5 2. Nf3 Nc6";
    for (int game = 0; game < 400; ++game) {
        file.write(QByteArray::fromStdString(pgnOf("Player " + std::to_string(game), "Ben", "2020.01.01", "1-0", moves)));
    }
    file.close();
    QString error;
    int asked = 0;
    const auto progress = importPgn(database, path, [&](const ImportProgress&) { return ++asked < 2; }, &error);
    ASSERT_TRUE(progress.has_value());
    EXPECT_GT(progress->added, 10);
    EXPECT_LT(progress->added, 400);
    EXPECT_EQ(database.count(), progress->added);
}

// REQ-DB-01a: games of a later version are not touched.
TEST(DatabaseFileTest, AFileThatIsNoDatabaseIsAnError) {
    QTemporaryDir folder;
    const QString path = folder.filePath("games.db");
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    file.write("This is not a database, only a few words that are longer than its header would be. ............");
    file.close();
    GameDatabase database(path);
    EXPECT_FALSE(database.open());
    EXPECT_FALSE(database.isOpen());
    EXPECT_FALSE(database.error().isEmpty());
}

}  // namespace
}  // namespace tempo::db
