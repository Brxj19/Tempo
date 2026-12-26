#include <gtest/gtest.h>

#include <string>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "tui/evaluation.hpp"
#include "tui/game_record.hpp"

namespace {

using tempo::core::Board;
using tempo::tui::GameRecord;
using tempo::tui::parseTypedMove;
using tempo::tui::Score;
using tempo::tui::scoreFromEngine;

Board boardFrom(const std::string& fen) {
    auto board = Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue()) << fen;
    return board.value();
}

std::string typed(const Board& board, const std::string& text) {
    const auto move = parseTypedMove(board, text);
    return move.has_value() ? tempo::core::moveToUci(*move, board) : "none";
}

GameRecord gameOf(std::initializer_list<const char*> moves) {
    GameRecord game;
    for (const char* text : moves) {
        const auto move = parseTypedMove(game.last(), text);
        EXPECT_TRUE(move.has_value()) << text;
        if (move.has_value()) {
            game.play(*move);
        }
    }
    return game;
}

TEST(TuiTypedMoves, AcceptsWhatPeopleType) {
    const Board start = tempo::core::standardRules().initialBoard();
    EXPECT_EQ(typed(start, "e4"), "e2e4");
    EXPECT_EQ(typed(start, "nf3"), "g1f3");
    EXPECT_EQ(typed(start, "g1f3"), "g1f3");
    EXPECT_EQ(typed(start, " Nf3+ "), "g1f3");
    EXPECT_EQ(typed(start, "Ke2"), "none");
    EXPECT_EQ(typed(start, ""), "none");

    const Board castling = boardFrom("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    EXPECT_EQ(typed(castling, "0-0"), "e1g1");
    EXPECT_EQ(typed(castling, "o-o-o"), "e1c1");

    const Board promotion = boardFrom("7k/P7/8/8/8/8/8/K7 w - - 0 1");
    EXPECT_EQ(typed(promotion, "a8=Q"), "a7a8q");
    EXPECT_EQ(typed(promotion, "a8n"), "a7a8n");
    EXPECT_EQ(typed(promotion, "a8"), "none");  // it doesn't say which piece
}

TEST(TuiTypedMoves, TellsBishopsFromPawns) {
    const Board board = boardFrom("4k3/8/8/8/2n5/1P6/4B3/4K3 w - - 0 1");
    EXPECT_EQ(typed(board, "Bc4"), "e2c4");
    EXPECT_EQ(typed(board, "bc4"), "b3c4");
    EXPECT_EQ(typed(board, "Bxc4"), "e2c4");
    EXPECT_EQ(typed(board, "BC4"), "none");
}

TEST(TuiGameRecord, KnowsWhyAGameIsOver) {
    const GameRecord mate = gameOf({"f3", "e5", "g4", "Qh4"});
    EXPECT_EQ(mate.ending(3), "");
    EXPECT_EQ(mate.ending(4), "Black wins by checkmate");
    EXPECT_EQ(mate.result(), "0-1");

    const GameRecord repetition = gameOf({"Nf3", "Nf6", "Ng1", "Ng8", "Nf3", "Nf6", "Ng1", "Ng8"});
    EXPECT_EQ(repetition.ending(8), "Draw by repetition");
    EXPECT_EQ(repetition.result(), "1/2-1/2");

    GameRecord resigned = gameOf({"e4"});
    resigned.resultOverride = "1-0";
    EXPECT_EQ(resigned.ending(1), "White wins, Black resigned");
    EXPECT_EQ(resigned.ending(0), "");
}

TEST(TuiGameRecord, TakesMovesBackWithoutChangingCopies) {
    GameRecord game = gameOf({"e4", "e5", "Nf3"});
    const GameRecord copy = game;
    game.truncate(1);
    EXPECT_EQ(game.length(), 1);
    EXPECT_EQ(game.movesUntil(1).size(), 1U);
    EXPECT_EQ(copy.length(), 3);
    EXPECT_EQ(copy.san(2), "Nf3");
}

TEST(TuiGameRecord, SurvivesPgn) {
    GameRecord game = gameOf({"f3", "e5", "g4", "Qh4"});
    game.white = "Ana";
    const auto read = GameRecord::fromPgn(game.toPgn());
    ASSERT_TRUE(read.hasValue()) << read.error();
    EXPECT_EQ(read.value().white, "Ana");
    EXPECT_EQ(read.value().length(), 4);
    EXPECT_EQ(read.value().san(3), "Qh4#");
    EXPECT_EQ(read.value().ending(4), "Black wins by checkmate");

    // from a position that was set up, with Black to move
    GameRecord later(boardFrom("4k3/8/8/8/8/8/4p3/2K5 b - - 0 40"));
    later.play(*parseTypedMove(later.last(), "e1=Q"));
    const auto readLater = GameRecord::fromPgn(later.toPgn());
    ASSERT_TRUE(readLater.hasValue()) << readLater.error();
    EXPECT_EQ(readLater.value().at(0).toFen(), later.at(0).toFen());
    EXPECT_EQ(readLater.value().san(0), "e1=Q+");
}

TEST(TuiGameRecord, ReportsBrokenPgn) {
    EXPECT_FALSE(GameRecord::fromPgn("1. e4 e5 2. Ke4 *\n").hasValue());
    EXPECT_FALSE(GameRecord::fromPgn("").hasValue());
}

TEST(TuiGameRecord, WritesEngineLines) {
    const GameRecord game = gameOf({"e4", "e5", "Nf3"});
    EXPECT_EQ(tempo::tui::lineToSan(game.at(1), {game.move(1), game.move(2)}, 5), "1... e5 2. Nf3");
    EXPECT_EQ(tempo::tui::lineToSan(game.at(0), game.movesUntil(3), 2), "1. e4 e5");
}

TEST(TuiEvaluation, ShowsScoresFromWhitesSide) {
    using tempo::core::Color;
    using tempo::engine::SearchScoreKind;
    EXPECT_EQ(Score().text(), "-");
    EXPECT_EQ(scoreFromEngine({SearchScoreKind::Centipawns, 35}, Color::White).text(), "+0.35");
    EXPECT_EQ(scoreFromEngine({SearchScoreKind::Centipawns, 35}, Color::Black).text(), "-0.35");
    EXPECT_EQ(scoreFromEngine({SearchScoreKind::Mate, 3}, Color::Black).text(), "-M3");
    EXPECT_EQ(scoreFromEngine({SearchScoreKind::Mate, -2}, Color::Black).text(), "M2");

    const GameRecord mate = gameOf({"f3", "e5", "g4", "Qh4"});
    EXPECT_FALSE(scoreOfEnding(mate, 3).known);
    EXPECT_EQ(scoreOfEnding(mate, 4).text(), "0-1");
}

TEST(TuiEvaluation, MarksBadMoves) {
    const auto pawns = [](int value) { return Score{true, false, value}; };
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(-40), true, false), "");
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(-60), true, false), "?!");
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(120), false, false), "?");
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(-400), true, false), "??");
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(-400), true, true), "");
    EXPECT_EQ(tempo::tui::moveMark(pawns(0), pawns(400), true, false), "");
    EXPECT_EQ(tempo::tui::moveMark(Score(), pawns(-400), true, false), "");
}

}  // namespace
