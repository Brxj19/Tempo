#include <algorithm>
#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/variant.hpp"

namespace tempo::core {
namespace {

Board boardFromFenOrDie(const char* fen) {
    auto board = Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue()) << fen;
    return board.value();
}

bool containsMove(const std::vector<Move>& moves, Move move) {
    return std::find(moves.begin(), moves.end(), move) != moves.end();
}

}  // namespace

TEST(MoveGenTest, StartPositionHasTwentyLegalMoves) {
    const Board board = boardFromFenOrDie("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    EXPECT_EQ(board.legalMoves().size(), 20U);
}

TEST(MoveGenTest, CastlingThroughCheckIsRejected) {
    const Board board = boardFromFenOrDie("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
    const std::vector<Move> legalMoves = board.legalMoves();

    EXPECT_FALSE(containsMove(legalMoves, Move{Square::E1, Square::G1, PieceType::None, MoveType::CastleKingSide}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::E1, Square::C1, PieceType::None, MoveType::CastleQueenSide}));
}

TEST(MoveGenTest, EnPassantThatExposesTheKingIsRejected) {
    const Board board = boardFromFenOrDie("7k/8/8/KPp4r/8/8/8/8 w - c6 0 1");
    const std::vector<Move> legalMoves = board.legalMoves();

    EXPECT_FALSE(containsMove(legalMoves, Move{Square::B5, Square::C6, PieceType::None, MoveType::EnPassant}));
}

TEST(MoveGenTest, PromotionsGenerateAllFourPieces) {
    const Board board = boardFromFenOrDie("7k/P7/8/8/8/8/8/K7 w - - 0 1");
    const std::vector<Move> legalMoves = board.legalMoves();

    EXPECT_TRUE(containsMove(legalMoves, Move{Square::A7, Square::A8, PieceType::Queen, MoveType::Promotion}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::A7, Square::A8, PieceType::Rook, MoveType::Promotion}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::A7, Square::A8, PieceType::Bishop, MoveType::Promotion}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::A7, Square::A8, PieceType::Knight, MoveType::Promotion}));
}

TEST(MoveGenTest, PinnedPieceCannotLeaveThePinLineSideways) {
    const Board board = boardFromFenOrDie("4r2k/8/8/8/8/8/4R3/4K3 w - - 0 1");
    const std::vector<Move> legalMoves = board.legalMoves();

    EXPECT_FALSE(containsMove(legalMoves, Move{Square::E2, Square::D2, PieceType::None, MoveType::Quiet}));
    EXPECT_FALSE(containsMove(legalMoves, Move{Square::E2, Square::F2, PieceType::None, MoveType::Quiet}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::E2, Square::E8, PieceType::None, MoveType::Capture}));
}

TEST(MoveGenTest, Chess960CastlingWorksWithArbitraryKingAndRookFiles) {
    const Board board = boardFromFenOrDie("4k3/8/8/8/8/8/8/R2K1R2 w FA - 0 1");
    const std::vector<Move> legalMoves = board.legalMoves();

    EXPECT_TRUE(containsMove(legalMoves, Move{Square::D1, Square::G1, PieceType::None, MoveType::CastleKingSide}));
    EXPECT_TRUE(containsMove(legalMoves, Move{Square::D1, Square::C1, PieceType::None, MoveType::CastleQueenSide}));
}

TEST(MoveGenTest, Chess960CastlingAllowsKingToStayPut) {
    Board board = boardFromFenOrDie("7k/8/8/8/8/8/8/R1K1R3 w EA - 0 1");
    const Move castle = Move{Square::C1, Square::C1, PieceType::None, MoveType::CastleQueenSide};
    const std::vector<Move> legalMoves = board.legalMoves();

    ASSERT_TRUE(containsMove(legalMoves, castle));

    board.makeMove(castle);
    EXPECT_EQ(board.pieceAt(Square::C1), makePiece(Color::White, PieceType::King));
    EXPECT_EQ(board.pieceAt(Square::D1), makePiece(Color::White, PieceType::Rook));
    EXPECT_TRUE(board.pieceAt(Square::A1).isNone());
}

TEST(MoveGenTest, Chess960CastlingHandlesRookAlreadyOnDestinationSquare) {
    Board board = boardFromFenOrDie("4k3/8/8/8/8/8/8/R2K1R2 w FA - 0 1");
    const Move castle = Move{Square::D1, Square::G1, PieceType::None, MoveType::CastleKingSide};
    const std::vector<Move> legalMoves = board.legalMoves();

    ASSERT_TRUE(containsMove(legalMoves, castle));

    board.makeMove(castle);
    EXPECT_EQ(board.pieceAt(Square::G1), makePiece(Color::White, PieceType::King));
    EXPECT_EQ(board.pieceAt(Square::F1), makePiece(Color::White, PieceType::Rook));
}

TEST(MoveGenTest, Chess960CastlingRejectsIntermediateAndDestinationAttacks) {
    const Board intermediateAttacked = boardFromFenOrDie("4k3/8/8/8/8/8/4r3/2K4R w H - 0 1");
    const std::vector<Move> intermediateMoves = intermediateAttacked.legalMoves();
    EXPECT_FALSE(containsMove(intermediateMoves, Move{Square::C1, Square::G1, PieceType::None, MoveType::CastleKingSide}));

    const Board destinationAttacked = boardFromFenOrDie("4k3/8/8/8/8/8/6r1/2K4R w H - 0 1");
    const std::vector<Move> destinationMoves = destinationAttacked.legalMoves();
    EXPECT_FALSE(containsMove(destinationMoves, Move{Square::C1, Square::G1, PieceType::None, MoveType::CastleKingSide}));
}

}  // namespace tempo::core
