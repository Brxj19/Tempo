#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/notation.hpp"
#include "core/variant.hpp"

namespace tempo::core {
namespace {

Board boardFromFenOrDie(const char* fen) {
    auto board = Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue()) << fen;
    return board.value();
}

Move moveFromUciOrDie(const Board& board, const char* uci) {
    auto move = moveFromUci(uci, board);
    EXPECT_TRUE(move.hasValue()) << uci;
    return move.value();
}

}  // namespace

TEST(NotationTest, UciAndLanRoundTripLegalMoves) {
    const Board board = boardFromFenOrDie("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    for (const Move& move : board.legalMoves()) {
        const std::string uci = moveToUci(move, board);
        auto parsedUci = moveFromUci(uci, board);
        ASSERT_TRUE(parsedUci.hasValue()) << uci;
        EXPECT_EQ(parsedUci.value(), move);

        const std::string lan = moveToLan(move, board);
        auto parsedLan = moveFromLan(lan, board);
        ASSERT_TRUE(parsedLan.hasValue()) << lan;
        EXPECT_EQ(parsedLan.value(), move);
    }
}

TEST(NotationTest, SanUsesDisambiguationWhenNeeded) {
    const Board board = boardFromFenOrDie("4k3/8/8/8/8/8/8/1N2KN2 w - - 0 1");
    const Move queenKnight = Move{Square::B1, Square::D2, PieceType::None, MoveType::Quiet};
    const Move kingKnight = Move{Square::F1, Square::D2, PieceType::None, MoveType::Quiet};

    EXPECT_EQ(moveToSan(queenKnight, board), "Nbd2");
    EXPECT_EQ(moveToSan(kingKnight, board), "Nfd2");
}

TEST(NotationTest, SanRoundTripIncludesCheckmateMarker) {
    const Board board = boardFromFenOrDie("rnbqkbnr/pppp1ppp/8/4p3/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq g3 0 2");
    const Move move = moveFromUciOrDie(board, "d8h4");
    const std::string san = moveToSan(move, board);

    EXPECT_EQ(san, "Qh4#");

    auto parsed = moveFromSan(san, board);
    ASSERT_TRUE(parsed.hasValue());
    EXPECT_EQ(parsed.value(), move);
}

TEST(NotationTest, PromotionNotationRoundTrips) {
    const Board board = boardFromFenOrDie("8/Pk6/8/8/8/8/8/K7 w - - 0 1");
    const Move move = Move{Square::A7, Square::A8, PieceType::Queen, MoveType::Promotion};

    EXPECT_EQ(moveToUci(move, board), "a7a8q");
    EXPECT_EQ(moveToSan(move, board), "a8=Q+");

    auto parsedUci = moveFromUci("a7a8q", board);
    ASSERT_TRUE(parsedUci.hasValue());
    EXPECT_EQ(parsedUci.value(), move);
}

TEST(NotationTest, Chess960UciCastlingUsesKingCapturesRookEncoding) {
    const Board board = boardFromFenOrDie("4k3/8/8/8/8/8/8/R2K1R2 w FA - 0 1");
    const Move kingSideCastle = Move{Square::D1, Square::G1, PieceType::None, MoveType::CastleKingSide};
    const Move queenSideCastle = Move{Square::D1, Square::C1, PieceType::None, MoveType::CastleQueenSide};

    EXPECT_EQ(moveToUci(kingSideCastle, board), "d1f1");
    EXPECT_EQ(moveToUci(queenSideCastle, board), "d1a1");

    auto parsedKingSide = moveFromUci("d1f1", board);
    ASSERT_TRUE(parsedKingSide.hasValue());
    EXPECT_EQ(parsedKingSide.value(), kingSideCastle);

    auto parsedQueenSide = moveFromUci("d1a1", board);
    ASSERT_TRUE(parsedQueenSide.hasValue());
    EXPECT_EQ(parsedQueenSide.value(), queenSideCastle);
}

TEST(NotationTest, StandardUciCastlingEncodingIsUnchanged) {
    const Board board = boardFromFenOrDie("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    const Move kingSideCastle = Move{Square::E1, Square::G1, PieceType::None, MoveType::CastleKingSide};
    const Move queenSideCastle = Move{Square::E1, Square::C1, PieceType::None, MoveType::CastleQueenSide};

    EXPECT_EQ(moveToUci(kingSideCastle, board), "e1g1");
    EXPECT_EQ(moveToUci(queenSideCastle, board), "e1c1");

    auto parsedKingSide = moveFromUci("e1g1", board);
    ASSERT_TRUE(parsedKingSide.hasValue());
    EXPECT_EQ(parsedKingSide.value(), kingSideCastle);

    auto parsedQueenSide = moveFromUci("e1c1", board);
    ASSERT_TRUE(parsedQueenSide.hasValue());
    EXPECT_EQ(parsedQueenSide.value(), queenSideCastle);
}

}  // namespace tempo::core
