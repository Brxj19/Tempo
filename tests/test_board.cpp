#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/notation.hpp"

namespace tempo::core {
namespace {

Board boardFromFenOrDie(const char* fen) {
    auto board = Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue());
    return board.value();
}

Move moveFromUciOrDie(const Board& board, const char* uci) {
    auto move = moveFromUci(uci, board);
    EXPECT_TRUE(move.hasValue()) << uci;
    return move.value();
}

}  // namespace

TEST(BoardTest, FenRoundTripPreservesCanonicalText) {
    const std::vector<const char*> fens = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r2k1r2/8/8/8/8/8/8/R2K1R2 w FAfa - 0 1",
        "8/8/8/KPp4r/8/8/8/7k w - c6 0 1",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10"
    };

    for (const char* fen : fens) {
        const auto board = Board::fromFen(fen);
        ASSERT_TRUE(board.hasValue()) << fen;
        EXPECT_EQ(board.value().toFen(), fen);
    }
}

TEST(BoardTest, Chess960ShredderFenCastlingRightsRoundTrip) {
    const Board board = boardFromFenOrDie("r2k1r2/8/8/8/8/8/8/R2K1R2 w FAfa - 0 1");
    EXPECT_TRUE(board.isChess960());
    EXPECT_EQ(board.toFen(), "r2k1r2/8/8/8/8/8/8/R2K1R2 w FAfa - 0 1");
}

TEST(BoardTest, MakeAndUnmakeRestoreFenHashAndHistory) {
    auto board = boardFromFenOrDie("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    const std::string originalFen = board.toFen();
    const uint64_t originalHash = board.zobrist();

    const std::vector<const char*> moves = {"e2e4", "e7e5", "g1f3", "b8c6", "f1b5"};
    for (const char* uci : moves) {
        const Move move = moveFromUciOrDie(board, uci);
        board.makeMove(move);
    }

    for (std::size_t index = 0; index < moves.size(); ++index) {
        board.unmakeMove();
    }

    EXPECT_EQ(board.toFen(), originalFen);
    EXPECT_EQ(board.zobrist(), originalHash);
    EXPECT_TRUE(board.moveHistory().empty());
}

TEST(BoardTest, ResultDetectsCheckmateStalemateAndDrawRules) {
    const Board checkmate = boardFromFenOrDie("rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3");
    EXPECT_EQ(checkmate.result(), GameResult::BlackWinsCheckmate);

    const Board stalemate = boardFromFenOrDie("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    EXPECT_EQ(stalemate.result(), GameResult::DrawStalemate);

    const Board insufficient = boardFromFenOrDie("8/8/8/8/8/2k5/8/3K4 w - - 0 1");
    EXPECT_EQ(insufficient.result(), GameResult::DrawInsufficientMaterial);

    const Board fiftyMove = boardFromFenOrDie("8/8/8/8/8/2k5/8/3K3R w - - 100 1");
    EXPECT_EQ(fiftyMove.result(), GameResult::DrawFiftyMoveRule);

    const Board seventyFiveMove = boardFromFenOrDie("8/8/8/8/8/2k5/8/3K3R w - - 150 1");
    EXPECT_EQ(seventyFiveMove.result(), GameResult::DrawSeventyFiveMoveRule);
}

TEST(BoardTest, ResultDetectsThreefoldRepetition) {
    auto board = boardFromFenOrDie("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    const std::vector<const char*> cycle = {"g1f3", "g8f6", "f3g1", "f6g8"};

    for (int repetition = 0; repetition < 2; ++repetition) {
        for (const char* uci : cycle) {
            board.makeMove(moveFromUciOrDie(board, uci));
        }
    }

    EXPECT_EQ(board.result(), GameResult::DrawThreefoldRepetition);
}

}  // namespace tempo::core
