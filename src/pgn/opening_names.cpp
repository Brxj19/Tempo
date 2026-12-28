#include "pgn/opening_names.hpp"

#include <algorithm>
#include <unordered_map>

#include "core/notation.hpp"
#include "core/variant.hpp"
#include "core/zobrist.hpp"

namespace tempo::pgn {
namespace {

struct OpeningLine {
    std::string_view eco;
    std::string_view name;
    /// Four characters for each move. Nobody promotes in an opening with a name.
    std::string_view moves;
};

constexpr OpeningLine kLines[] = {
#include "pgn/opening_names.inc"
};

constexpr std::size_t kMoveLength = 4;

/// The board notes the square behind every double step. Only the pieces count here, so that a position
/// is the same whichever pawn moved last.
std::uint64_t positionKey(const tempo::core::Board& board) {
    std::uint64_t key = board.zobrist();
    if (const auto square = board.enPassantSquare()) {
        key ^= tempo::core::zobrist::enPassantFile(*square);
    }
    return key;
}

/// Positions that are only on the way to a name have an empty one.
std::unordered_map<std::uint64_t, OpeningName> buildIndex() {
    std::unordered_map<std::uint64_t, OpeningName> index;
    index.reserve(2U * std::size(kLines));
    // Neighbours in the list share most of their moves, so only the different ones are played.
    std::vector<tempo::core::Board> boards{tempo::core::standardRules().initialBoard()};
    std::string_view played;
    for (const OpeningLine& line : kLines) {
        const auto common = static_cast<std::size_t>(
            std::mismatch(played.begin(), played.end(), line.moves.begin(), line.moves.end()).first - played.begin());
        boards.resize(common / kMoveLength + 1U);
        for (std::size_t at = (boards.size() - 1U) * kMoveLength; at < line.moves.size(); at += kMoveLength) {
            tempo::core::Board next = boards.back();
            const auto move = tempo::core::moveFromUci(line.moves.substr(at, kMoveLength), next);
            if (!move.hasValue()) {
                break;
            }
            next.makeMove(move.value());
            index.try_emplace(positionKey(next));
            boards.push_back(std::move(next));
        }
        played = line.moves.substr(0, (boards.size() - 1U) * kMoveLength);
        if (played.size() == line.moves.size()) {
            // One position has two names, by two move orders. The later line, which starts with 1. e4, is the usual one.
            index.insert_or_assign(positionKey(boards.back()), OpeningName{line.eco, line.name});
        }
    }
    return index;
}

const std::unordered_map<std::uint64_t, OpeningName>& openingIndex() {
    static const std::unordered_map<std::uint64_t, OpeningName> index = buildIndex();
    return index;
}

}  // namespace

std::optional<OpeningName> openingNameAt(const tempo::core::Board& board) {
    const auto found = openingIndex().find(positionKey(board));
    return found == openingIndex().end() || found->second.name.empty()
        ? std::nullopt : std::optional<OpeningName>(found->second);
}

bool isOpeningPosition(const tempo::core::Board& board) {
    return openingIndex().count(positionKey(board)) > 0U;
}

std::optional<OpeningName> openingNameOf(const std::vector<tempo::core::Board>& positions, std::size_t ply) {
    for (std::size_t at = std::min(ply + 1U, positions.size()); at > 0U; --at) {
        if (const auto name = openingNameAt(positions[at - 1U])) {
            return name;
        }
    }
    return std::nullopt;
}

}  // namespace tempo::pgn
