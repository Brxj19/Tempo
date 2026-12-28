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

TEST(NotationTest, SanIsReadInTheFormsThatOtherProgramsWrite) {
    const auto read = [](const char* fen, std::string_view san) {
        const auto board = Board::fromFen(fen);
        const auto move = moveFromSan(san, board.value());
        return move.hasValue() ? moveToUci(move.value(), board.value()) : std::string("-");
    };
    const char* start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    EXPECT_EQ(read(start, "e4!"), "e2e4");
    EXPECT_EQ(read(start, "Ngf3"), "g1f3");
    EXPECT_EQ(read(start, "Ng1f3"), "g1f3");
    EXPECT_EQ(read(start, "e2-e4"), "e2e4");
    EXPECT_EQ(read(start, "Nbf3"), "-");
    EXPECT_EQ(read(start, "Bf3"), "-");
    EXPECT_EQ(read(start, "Hello"), "-");
    EXPECT_EQ(read(start, ""), "-");
    EXPECT_EQ(read(start, "O-O"), "-");

    const char* promotion = "1n5k/P7/8/8/8/8/8/K7 w - - 0 1";
    EXPECT_EQ(read(promotion, "a8Q"), "a7a8q");
    EXPECT_EQ(read(promotion, "a8=N"), "a7a8n");
    EXPECT_EQ(read(promotion, "axb8=R+"), "a7b8r");
    EXPECT_EQ(read(promotion, "a8"), "-");

    EXPECT_EQ(read("6k1/8/8/8/8/8/K7/R6R w - - 0 1", "Rd1"), "-");
}

TEST(NotationTest, Chess960KingStepNextToCastlingIsPlainSan) {
    // The king on d1 can step to c1 and can also castle to it
    const auto board = Board::fromFen("4k3/8/8/8/8/8/8/R2K4 w A - 0 1");
    ASSERT_TRUE(board.hasValue());
    int kingMoves = 0;
    for (const Move& move : board.value().legalMoves()) {
        const std::string san = moveToSan(move, board.value());
        kingMoves += san == "Kc1" ? 1 : 0;
        const auto parsed = moveFromSan(san, board.value());
        ASSERT_TRUE(parsed.hasValue()) << san;
        EXPECT_TRUE(parsed.value() == move) << san;
    }
    EXPECT_EQ(kingMoves, 1);
}

}  // namespace tempo::core
