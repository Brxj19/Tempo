#include "match/book.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <numeric>

#include "core/types.hpp"

namespace tempo::match {
namespace {

constexpr std::array<std::uint64_t, 781> kPolyglotRandomArray = {
#include "match/polyglot_random.inc"
};

constexpr std::size_t kExpectedPolyglotRandomCount = 781;

constexpr int kPolyglotCastlingOffset = 768;
constexpr int kPolyglotEnPassantOffset = 772;
constexpr int kPolyglotTurnOffset = 780;

std::uint16_t readUint16Be(const unsigned char* bytes) {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[0]) << 8U) |
                                      static_cast<std::uint16_t>(bytes[1]));
}

std::uint32_t readUint32Be(const unsigned char* bytes) {
    return (static_cast<std::uint32_t>(bytes[0]) << 24U) |
           (static_cast<std::uint32_t>(bytes[1]) << 16U) |
           (static_cast<std::uint32_t>(bytes[2]) << 8U) |
           static_cast<std::uint32_t>(bytes[3]);
}

std::uint64_t readUint64Be(const unsigned char* bytes) {
    return (static_cast<std::uint64_t>(bytes[0]) << 56U) |
           (static_cast<std::uint64_t>(bytes[1]) << 48U) |
           (static_cast<std::uint64_t>(bytes[2]) << 40U) |
           (static_cast<std::uint64_t>(bytes[3]) << 32U) |
           (static_cast<std::uint64_t>(bytes[4]) << 24U) |
           (static_cast<std::uint64_t>(bytes[5]) << 16U) |
           (static_cast<std::uint64_t>(bytes[6]) << 8U) |
           static_cast<std::uint64_t>(bytes[7]);
}

std::uint64_t splitMix64(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31U);
}

bool hasAdjacentPawnForEnPassant(const tempo::core::Board& board, tempo::core::Square epSquare) {
    const int direction = board.sideToMove() == tempo::core::Color::White ? -1 : 1;
    const int originRank = tempo::core::rankOf(epSquare) + direction;
    if (originRank < 0 || originRank >= 8) {
        return false;
    }

    for (const int fileDelta : {-1, 1}) {
        const int file = tempo::core::fileOf(epSquare) + fileDelta;
        if (file < 0 || file >= 8) {
            continue;
        }
        const tempo::core::Square pawnSquare = tempo::core::makeSquare(file, originRank);
        const tempo::core::Piece piece = board.pieceAt(pawnSquare);
        if (piece.type == tempo::core::PieceType::Pawn && piece.color == board.sideToMove()) {
            return true;
        }
    }

    return false;
}

int polyglotPieceIndex(tempo::core::Piece piece) {
    if (piece.isNone()) {
        return -1;
    }

    const int colorOffset = piece.color == tempo::core::Color::White ? 1 : 0;
    return tempo::core::pieceTypeIndex(piece.type) * 2 + colorOffset;
}

tempo::core::PieceType promotionFromPolyglot(std::uint16_t rawMove) {
    switch ((rawMove >> 12U) & 0x7U) {
    case 0:
        return tempo::core::PieceType::None;
    case 1:
        return tempo::core::PieceType::Knight;
    case 2:
        return tempo::core::PieceType::Bishop;
    case 3:
        return tempo::core::PieceType::Rook;
    case 4:
        return tempo::core::PieceType::Queen;
    default:
        return tempo::core::PieceType::None;
    }
}

std::uint64_t selectionSeed(std::uint64_t baseSeed, std::uint64_t key, int ply) {
    return splitMix64(baseSeed ^ key ^ (static_cast<std::uint64_t>(ply) << 32U));
}

}  // namespace

PolyglotBook::PolyglotBook(std::vector<RawEntry> entries)
    : entries_(std::move(entries)) {}

tempo::core::Expected<PolyglotBook, std::string> PolyglotBook::load(std::string_view path) {
    std::ifstream stream(std::string(path), std::ios::binary);
    if (!stream.is_open()) {
        return std::string("Failed to open Polyglot book file");
    }

    std::vector<unsigned char> bytes(
        (std::istreambuf_iterator<char>(stream)),
        std::istreambuf_iterator<char>());
    if (!stream.good() && !stream.eof()) {
        return std::string("Failed to read Polyglot book file");
    }
    if (bytes.size() % 16U != 0U) {
        return std::string("Invalid Polyglot book file size");
    }

    std::vector<RawEntry> entries;
    entries.reserve(bytes.size() / 16U);
    for (std::size_t offset = 0; offset < bytes.size(); offset += 16U) {
        RawEntry entry;
        entry.key = readUint64Be(bytes.data() + offset);
        entry.move = readUint16Be(bytes.data() + offset + 8U);
        entry.weight = readUint16Be(bytes.data() + offset + 10U);
        entry.learn = readUint32Be(bytes.data() + offset + 12U);
        entries.push_back(entry);
    }

    std::sort(entries.begin(), entries.end(), [](const RawEntry& lhs, const RawEntry& rhs) {
        if (lhs.key != rhs.key) {
            return lhs.key < rhs.key;
        }
        return lhs.move < rhs.move;
    });

    return PolyglotBook(std::move(entries));
}

std::uint64_t PolyglotBook::hash(const tempo::core::Board& board) {
    static_assert(std::size(kPolyglotRandomArray) == kExpectedPolyglotRandomCount,
                  "Polyglot random array must contain 781 values");

    std::uint64_t value = 0;
    for (int index = 0; index < 64; ++index) {
        const auto square = static_cast<tempo::core::Square>(index);
        const tempo::core::Piece piece = board.pieceAt(square);
        const int pieceIndex = polyglotPieceIndex(piece);
        if (pieceIndex >= 0) {
            value ^= kPolyglotRandomArray[64 * pieceIndex + index];
        }
    }

    if (tempo::core::hasCastlingRight(
            board.castlingRights(), tempo::core::CastlingRights::WhiteKingSide)) {
        value ^= kPolyglotRandomArray[kPolyglotCastlingOffset];
    }
    if (tempo::core::hasCastlingRight(
            board.castlingRights(), tempo::core::CastlingRights::WhiteQueenSide)) {
        value ^= kPolyglotRandomArray[kPolyglotCastlingOffset + 1];
    }
    if (tempo::core::hasCastlingRight(
            board.castlingRights(), tempo::core::CastlingRights::BlackKingSide)) {
        value ^= kPolyglotRandomArray[kPolyglotCastlingOffset + 2];
    }
    if (tempo::core::hasCastlingRight(
            board.castlingRights(), tempo::core::CastlingRights::BlackQueenSide)) {
        value ^= kPolyglotRandomArray[kPolyglotCastlingOffset + 3];
    }

    if (board.enPassantSquare().has_value() &&
        hasAdjacentPawnForEnPassant(board, *board.enPassantSquare())) {
        value ^= kPolyglotRandomArray[
            kPolyglotEnPassantOffset + tempo::core::fileOf(*board.enPassantSquare())];
    }

    if (board.sideToMove() == tempo::core::Color::White) {
        value ^= kPolyglotRandomArray[kPolyglotTurnOffset];
    }

    return value;
}

tempo::core::Expected<tempo::core::Move, std::string> PolyglotBook::decodeMove(
    std::uint16_t rawMove,
    const tempo::core::Board& board) {
    const auto fromSquare = static_cast<tempo::core::Square>((rawMove >> 6U) & 0x3fU);
    const auto toSquare = static_cast<tempo::core::Square>(rawMove & 0x3fU);
    const tempo::core::PieceType promotion = promotionFromPolyglot(rawMove);

    for (const tempo::core::Move& move : board.legalMoves()) {
        if (move.from != fromSquare || move.promotion != promotion) {
            continue;
        }

        if (move.type == tempo::core::MoveType::CastleKingSide ||
            move.type == tempo::core::MoveType::CastleQueenSide) {
            const auto rookSquare = board.castlingRookSquare(board.sideToMove(), move.type);
            if (rookSquare.has_value() && *rookSquare == toSquare) {
                return move;
            }
            continue;
        }

        if (move.to == toSquare) {
            return move;
        }
    }

    return std::string("Polyglot move is illegal in the current position");
}

tempo::core::Expected<std::vector<PolyglotBookEntry>, std::string> PolyglotBook::entriesFor(
    const tempo::core::Board& board) const {
    const std::uint64_t key = hash(board);
    const auto rangeBegin = std::lower_bound(
        entries_.begin(),
        entries_.end(),
        key,
        [](const RawEntry& entry, std::uint64_t needle) {
            return entry.key < needle;
        });
    const auto rangeEnd = std::upper_bound(
        rangeBegin,
        entries_.end(),
        key,
        [](std::uint64_t needle, const RawEntry& entry) {
            return needle < entry.key;
        });

    std::vector<PolyglotBookEntry> decoded;
    decoded.reserve(static_cast<std::size_t>(std::distance(rangeBegin, rangeEnd)));
    for (auto it = rangeBegin; it != rangeEnd; ++it) {
        auto move = decodeMove(it->move, board);
        if (!move.hasValue()) {
            return move.error();
        }
        decoded.push_back(PolyglotBookEntry{it->key, move.value(), it->weight, it->learn});
    }

    return decoded;
}

tempo::core::Expected<std::optional<tempo::core::Move>, std::string> PolyglotBook::chooseMove(
    const tempo::core::Board& board,
    const BookConfig& config,
    int currentPly) const {
    if (config.maxDepthPlies.has_value() && currentPly >= *config.maxDepthPlies) {
        return std::optional<tempo::core::Move>{};
    }

    auto entries = entriesFor(board);
    if (!entries.hasValue()) {
        return entries.error();
    }
    if (entries.value().empty()) {
        return std::optional<tempo::core::Move>{};
    }

    if (config.selectionMode == BookSelectionMode::BestWeight) {
        const auto best = std::max_element(
            entries.value().begin(),
            entries.value().end(),
            [](const PolyglotBookEntry& lhs, const PolyglotBookEntry& rhs) {
                if (lhs.weight != rhs.weight) {
                    return lhs.weight < rhs.weight;
                }
                return lhs.learn < rhs.learn;
            });
        return std::optional<tempo::core::Move>{best->move};
    }

    const std::uint64_t totalWeight = std::accumulate(
        entries.value().begin(),
        entries.value().end(),
        std::uint64_t{0},
        [](std::uint64_t sum, const PolyglotBookEntry& entry) {
            return sum + entry.weight;
        });
    if (totalWeight == 0) {
        return std::optional<tempo::core::Move>{entries.value().front().move};
    }

    std::uint64_t threshold =
        selectionSeed(config.seed, hash(board), currentPly) % totalWeight;
    for (const PolyglotBookEntry& entry : entries.value()) {
        if (threshold < entry.weight) {
            return std::optional<tempo::core::Move>{entry.move};
        }
        threshold -= entry.weight;
    }

    return std::optional<tempo::core::Move>{entries.value().back().move};
}

}  // namespace tempo::match
