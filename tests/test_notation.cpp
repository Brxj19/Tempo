#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/notation.hpp"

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
        const std::string uci = moveToUci(move);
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

    EXPECT_EQ(moveToUci(move), "a7a8q");
    EXPECT_EQ(moveToSan(move, board), "a8=Q+");

    auto parsedUci = moveFromUci("a7a8q", board);
    ASSERT_TRUE(parsedUci.hasValue());
    EXPECT_EQ(parsedUci.value(), move);
}

}  // namespace tempo::core
