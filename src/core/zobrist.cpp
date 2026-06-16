#include "core/zobrist.hpp"

#include <array>

namespace tempo::core::zobrist {
namespace {

constexpr uint64_t kSeed = 0x9E3779B97F4A7C15ULL;

uint64_t splitMix64(uint64_t& state) {
    uint64_t value = (state += kSeed);
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
}

struct ZobristTables {
    std::array<std::array<uint64_t, 64>, 12> pieceSquares{};
    std::array<uint64_t, 16> castlingRights{};
    std::array<uint64_t, 8> enPassantFiles{};
    uint64_t side = 0;
};

const ZobristTables& tables() {
    static const ZobristTables kTables = [] {
        ZobristTables result;
        uint64_t state = 0xC0DEC0FFEEULL;

        for (auto& pieceRow : result.pieceSquares) {
            for (auto& key : pieceRow) {
                key = splitMix64(state);
            }
        }

        for (auto& key : result.castlingRights) {
            key = splitMix64(state);
        }

        for (auto& key : result.enPassantFiles) {
            key = splitMix64(state);
        }

        result.side = splitMix64(state);
        return result;
    }();

    return kTables;
}

}  // namespace

uint64_t pieceSquare(Piece piece, Square square) {
    const int pieceIndex = pieceKeyIndex(piece);
    if (pieceIndex < 0 || !isValidSquare(square)) {
        return 0;
    }

    return tables().pieceSquares[static_cast<std::size_t>(pieceIndex)][static_cast<std::size_t>(squareIndex(square))];
}

uint64_t castling(CastlingRights rights) {
    return tables().castlingRights[static_cast<std::size_t>(static_cast<std::uint8_t>(rights))];
}

uint64_t enPassantFile(Square square) {
    if (!isValidSquare(square)) {
        return 0;
    }

    return tables().enPassantFiles[static_cast<std::size_t>(fileOf(square))];
}

uint64_t sideToMove() {
    return tables().side;
}

}  // namespace tempo::core::zobrist
