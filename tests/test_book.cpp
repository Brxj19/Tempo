#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "match/book.hpp"

namespace tempo::match {
namespace {

struct PolyglotReference {
    const char* fen;
    std::uint64_t key;
};

std::uint16_t encodeRawMove(
    tempo::core::Square from,
    tempo::core::Square to,
    tempo::core::PieceType promotion = tempo::core::PieceType::None) {
    std::uint16_t promotionBits = 0;
    switch (promotion) {
    case tempo::core::PieceType::Knight:
        promotionBits = 1;
        break;
    case tempo::core::PieceType::Bishop:
        promotionBits = 2;
        break;
    case tempo::core::PieceType::Rook:
        promotionBits = 3;
        break;
    case tempo::core::PieceType::Queen:
        promotionBits = 4;
        break;
    case tempo::core::PieceType::None:
    case tempo::core::PieceType::Pawn:
    case tempo::core::PieceType::King:
        promotionBits = 0;
        break;
    }

    return static_cast<std::uint16_t>(
        tempo::core::squareIndex(to) |
        (tempo::core::squareIndex(from) << 6) |
        (promotionBits << 12));
}

void writeUint16Be(std::ofstream& stream, std::uint16_t value) {
    const unsigned char bytes[2] = {
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUint32Be(std::ofstream& stream, std::uint32_t value) {
    const unsigned char bytes[4] = {
        static_cast<unsigned char>((value >> 24U) & 0xffU),
        static_cast<unsigned char>((value >> 16U) & 0xffU),
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void writeUint64Be(std::ofstream& stream, std::uint64_t value) {
    const unsigned char bytes[8] = {
        static_cast<unsigned char>((value >> 56U) & 0xffU),
        static_cast<unsigned char>((value >> 48U) & 0xffU),
        static_cast<unsigned char>((value >> 40U) & 0xffU),
        static_cast<unsigned char>((value >> 32U) & 0xffU),
        static_cast<unsigned char>((value >> 24U) & 0xffU),
        static_cast<unsigned char>((value >> 16U) & 0xffU),
        static_cast<unsigned char>((value >> 8U) & 0xffU),
        static_cast<unsigned char>(value & 0xffU)};
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

std::filesystem::path createSyntheticBook() {
    const auto path = std::filesystem::temp_directory_path() / "tempo_test_polyglot.bin";
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    const auto board = tempo::core::standardRules().initialBoard();
    const std::uint64_t key = PolyglotBook::hash(board);

    struct EntrySpec {
        std::uint16_t rawMove;
        std::uint16_t weight;
        std::uint32_t learn;
    };

    const std::vector<EntrySpec> entries = {
        {encodeRawMove(tempo::core::Square::E2, tempo::core::Square::E4), 30, 1},
        {encodeRawMove(tempo::core::Square::D2, tempo::core::Square::D4), 10, 2},
        {encodeRawMove(tempo::core::Square::G1, tempo::core::Square::F3), 20, 3},
    };

    for (const EntrySpec& entry : entries) {
        writeUint64Be(stream, key);
        writeUint16Be(stream, entry.rawMove);
        writeUint16Be(stream, entry.weight);
        writeUint32Be(stream, entry.learn);
    }

    return path;
}

TEST(BookTest, PolyglotReferenceHashesMatchPublishedValues) {
    // Source: python-chess polyglot reference tests, which mirror the published
    // Polyglot zobrist reference-key set.
    const std::vector<PolyglotReference> references = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 0x463b96181691fc9cULL},
        {"rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1", 0x823c9b50fd114196ULL},
        {"rnbqkbnr/ppp1pppp/8/3p4/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2", 0x0756b94461c50fb0ULL},
        {"rnbqkbnr/ppp1pppp/8/3pP3/8/8/PPPP1PPP/RNBQKBNR b KQkq - 0 2", 0x662fafb965db29d4ULL},
        {"rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3", 0x22a48b5a8e47ff78ULL},
        {"rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPPKPPP/RNBQ1BNR b kq - 1 3", 0x652a607ca3f242c1ULL},
        {"rnbq1bnr/ppp1pkpp/8/3pPp2/8/8/PPPPKPPP/RNBQ1BNR w - - 2 4", 0x00fdd303c946bdd9ULL},
        {"rnbqkbnr/p1pppppp/8/8/PpP4P/8/1P1PPPP1/RNBQKBNR b KQkq c3 0 3", 0x3c8123ea7b067637ULL},
        {"rnbqkbnr/p1pppppp/8/8/P6P/R1p5/1P1PPPP1/1NBQKBNR b Kkq - 1 4", 0x5c3f9b829b279560ULL},
    };

    for (const PolyglotReference& reference : references) {
        auto board = tempo::core::Board::fromFen(reference.fen);
        ASSERT_TRUE(board.hasValue()) << reference.fen;
        EXPECT_EQ(PolyglotBook::hash(board.value()), reference.key) << reference.fen;
    }
}

TEST(BookTest, LoadsEntriesAndValidatesDecodedMoves) {
    const std::filesystem::path path = createSyntheticBook();
    auto loaded = PolyglotBook::load(path.string());
    ASSERT_TRUE(loaded.hasValue()) << loaded.error();

    const auto board = tempo::core::standardRules().initialBoard();
    auto entries = loaded.value().entriesFor(board);
    ASSERT_TRUE(entries.hasValue()) << entries.error();
    ASSERT_EQ(entries.value().size(), 3U);

    for (const PolyglotBookEntry& entry : entries.value()) {
        EXPECT_TRUE(board.isLegal(entry.move));
    }
}

TEST(BookTest, SelectionModesAreDeterministicAndRespectWeights) {
    const std::filesystem::path path = createSyntheticBook();
    auto loaded = PolyglotBook::load(path.string());
    ASSERT_TRUE(loaded.hasValue()) << loaded.error();

    const auto board = tempo::core::standardRules().initialBoard();

    BookConfig bestWeight;
    bestWeight.path = path.string();
    bestWeight.selectionMode = BookSelectionMode::BestWeight;
    auto bestMove = loaded.value().chooseMove(board, bestWeight, 0);
    ASSERT_TRUE(bestMove.hasValue()) << bestMove.error();
    ASSERT_TRUE(bestMove.value().has_value());
    EXPECT_EQ(tempo::core::moveToUci(*bestMove.value(), board), "e2e4");

    BookConfig weighted;
    weighted.path = path.string();
    weighted.selectionMode = BookSelectionMode::WeightedRandom;
    weighted.seed = 42;
    weighted.maxDepthPlies = 8;

    auto moveOne = loaded.value().chooseMove(board, weighted, 2);
    auto moveTwo = loaded.value().chooseMove(board, weighted, 2);
    ASSERT_TRUE(moveOne.hasValue()) << moveOne.error();
    ASSERT_TRUE(moveTwo.hasValue()) << moveTwo.error();
    ASSERT_TRUE(moveOne.value().has_value());
    ASSERT_TRUE(moveTwo.value().has_value());
    EXPECT_EQ(*moveOne.value(), *moveTwo.value());
}

}  // namespace
}  // namespace tempo::match
