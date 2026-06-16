#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "core/board.hpp"
#include "core/movegen.hpp"
#include "core/variant.hpp"

namespace tempo::core {
namespace {

struct PerftCase {
    const char* name;
    const char* fen;
    std::vector<std::uint64_t> counts;
};

Board boardFromFenOrDie(const char* fen) {
    auto board = Board::fromFen(fen);
    EXPECT_TRUE(board.hasValue()) << fen;
    return board.value();
}

std::uint64_t perft(Board& board, int depth) {
    if (depth == 0) {
        return 1;
    }

    const Color movingSide = board.sideToMove();
    const std::vector<Move> pseudoMoves = generatePseudoLegalMoves(board);
    if (depth == 1) {
        std::uint64_t count = 0;
        for (const Move& move : pseudoMoves) {
            board.makeMove(move);
            if (!board.isInCheck(movingSide)) {
                ++count;
            }
            board.unmakeMove();
        }
        return count;
    }

    std::uint64_t nodes = 0;
    for (const Move& move : pseudoMoves) {
        board.makeMove(move);
        if (!board.isInCheck(movingSide)) {
            nodes += perft(board, depth - 1);
        }
        board.unmakeMove();
    }

    return nodes;
}

}  // namespace

TEST(PerftTest, MatchesPublishedReferenceSuite) {
    const std::vector<PerftCase> cases = {
        {
            "start",
            "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
            {20ULL, 400ULL, 8902ULL, 197281ULL, 4865609ULL}
        },
        {
            "kiwipete",
            "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
            {48ULL, 2039ULL, 97862ULL, 4085603ULL}
        },
        {
            "position3",
            "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
            {14ULL, 191ULL, 2812ULL, 43238ULL}
        },
        {
            "position4",
            "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
            {6ULL, 264ULL, 9467ULL}
        },
        {
            "position5",
            "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
            {44ULL, 1486ULL, 62379ULL}
        },
        {
            "position6",
            "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
            {46ULL, 2079ULL, 89890ULL}
        }
    };

    for (const PerftCase& testCase : cases) {
        auto board = boardFromFenOrDie(testCase.fen);
        for (std::size_t depthIndex = 0; depthIndex < testCase.counts.size(); ++depthIndex) {
            const int depth = static_cast<int>(depthIndex) + 1;
            EXPECT_EQ(perft(board, depth), testCase.counts[depthIndex]) << testCase.name << " depth " << depth;
        }
    }
}

TEST(PerftTest, Chess960Sp518MatchesStandardAnchors) {
    Board board = Chess960Rules(518).initialBoard();
    const std::vector<std::uint64_t> counts = {20ULL, 400ULL, 8902ULL, 197281ULL, 4865609ULL};

    EXPECT_TRUE(board.isChess960());

    for (std::size_t depthIndex = 0; depthIndex < counts.size(); ++depthIndex) {
        const int depth = static_cast<int>(depthIndex) + 1;
        EXPECT_EQ(perft(board, depth), counts[depthIndex]) << "SP-518 depth " << depth;
    }
}

TEST(PerftTest, MatchesPublishedChess960ReferencePositions) {
    // Source: Chessprogramming Wiki, "Chess960 Perft Results"
    // https://www.chessprogramming.org/Chess960_Perft_Results
    const std::vector<PerftCase> cases = {
        {
            "frc-position-1",
            "bqnb1rkr/pp3ppp/3ppn2/2p5/5P2/P2P4/NPP1P1PP/BQ1BNRKR w HFhf - 2 9",
            {21ULL, 528ULL, 12189ULL}
        },
        {
            "frc-position-2",
            "2nnrbkr/p1qppppp/8/1ppb4/6PP/3PP3/PPP2P2/BQNNRBKR w HEhe - 1 9",
            {21ULL, 807ULL, 18002ULL}
        },
        {
            "frc-position-3",
            "b1q1rrkb/pppppppp/3nn3/8/P7/1PPP4/4PPPP/BQNNRKRB w GE - 1 9",
            {20ULL, 479ULL, 10471ULL}
        }
    };

    for (const PerftCase& testCase : cases) {
        auto board = boardFromFenOrDie(testCase.fen);
        EXPECT_TRUE(board.isChess960()) << testCase.name;
        for (std::size_t depthIndex = 0; depthIndex < testCase.counts.size(); ++depthIndex) {
            const int depth = static_cast<int>(depthIndex) + 1;
            EXPECT_EQ(perft(board, depth), testCase.counts[depthIndex]) << testCase.name << " depth " << depth;
        }
    }
}

}  // namespace tempo::core
