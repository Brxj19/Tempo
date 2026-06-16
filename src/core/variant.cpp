#include "core/variant.hpp"

#include <array>
#include <stdexcept>
#include <string>

#include "core/movegen.hpp"

namespace tempo::core {
namespace {

constexpr std::array<int, 4> kLightSquareFiles = {1, 3, 5, 7};
constexpr std::array<int, 4> kDarkSquareFiles = {0, 2, 4, 6};
constexpr std::array<std::array<int, 2>, 10> kKnightPatterns = {{
    {{0, 1}}, {{0, 2}}, {{0, 3}}, {{0, 4}}, {{1, 2}},
    {{1, 3}}, {{1, 4}}, {{2, 3}}, {{2, 4}}, {{3, 4}}
}};

std::string buildBackRank(int startingPosition) {
    if (startingPosition < 0 || startingPosition >= 960) {
        throw std::out_of_range("Chess960 starting position must be in [0, 959]");
    }

    std::array<char, 8> pieces{};
    pieces.fill('\0');

    int value = startingPosition;
    pieces[static_cast<std::size_t>(kLightSquareFiles[static_cast<std::size_t>(value % 4)])] = 'B';
    value /= 4;
    pieces[static_cast<std::size_t>(kDarkSquareFiles[static_cast<std::size_t>(value % 4)])] = 'B';
    value /= 4;

    std::array<int, 8> empties{};
    int emptyCount = 0;
    for (int file = 0; file < 8; ++file) {
        if (pieces[static_cast<std::size_t>(file)] == '\0') {
            empties[static_cast<std::size_t>(emptyCount++)] = file;
        }
    }

    pieces[static_cast<std::size_t>(empties[static_cast<std::size_t>(value % 6)])] = 'Q';
    value /= 6;

    emptyCount = 0;
    for (int file = 0; file < 8; ++file) {
        if (pieces[static_cast<std::size_t>(file)] == '\0') {
            empties[static_cast<std::size_t>(emptyCount++)] = file;
        }
    }

    const auto knightPattern = kKnightPatterns[static_cast<std::size_t>(value)];
    pieces[static_cast<std::size_t>(empties[static_cast<std::size_t>(knightPattern[0])])] = 'N';
    pieces[static_cast<std::size_t>(empties[static_cast<std::size_t>(knightPattern[1])])] = 'N';

    emptyCount = 0;
    for (int file = 0; file < 8; ++file) {
        if (pieces[static_cast<std::size_t>(file)] == '\0') {
            empties[static_cast<std::size_t>(emptyCount++)] = file;
        }
    }

    pieces[static_cast<std::size_t>(empties[0])] = 'R';
    pieces[static_cast<std::size_t>(empties[1])] = 'K';
    pieces[static_cast<std::size_t>(empties[2])] = 'R';

    return std::string(pieces.begin(), pieces.end());
}

std::string lowercase(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return text;
}

std::string buildCastlingRights(const std::string& backRank) {
    const int kingFile = static_cast<int>(backRank.find('K'));
    const int queenRookFile = static_cast<int>(backRank.find('R'));
    const int kingRookFile = static_cast<int>(backRank.rfind('R'));

    std::string rights;
    rights.push_back(static_cast<char>('A' + kingRookFile));
    rights.push_back(static_cast<char>('A' + queenRookFile));
    rights.push_back(static_cast<char>('a' + kingRookFile));
    rights.push_back(static_cast<char>('a' + queenRookFile));

    if (kingFile <= queenRookFile || kingFile >= kingRookFile) {
        throw std::logic_error("Generated Chess960 back rank is invalid");
    }

    return rights;
}

}  // namespace

std::string StandardRules::name() const {
    return "Standard";
}

Board StandardRules::initialBoard() const {
    auto board = Board::fromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    if (!board) {
        throw std::runtime_error("Failed to construct the standard initial board");
    }

    return board.value();
}

bool StandardRules::isCastlingMove(const Board&, Move move) const {
    return move.type == MoveType::CastleKingSide || move.type == MoveType::CastleQueenSide;
}

std::vector<Move> StandardRules::generatePseudoLegal(const Board& board) const {
    return generateStandardPseudoLegalMoves(board);
}

Chess960Rules::Chess960Rules(int startingPosition) : startingPosition_(startingPosition) {}

int Chess960Rules::startingPosition() const {
    return startingPosition_;
}

std::string Chess960Rules::name() const {
    return "Chess960";
}

Board Chess960Rules::initialBoard() const {
    const std::string whiteBackRank = buildBackRank(startingPosition_);
    const std::string blackBackRank = lowercase(whiteBackRank);
    const std::string castlingRights = buildCastlingRights(whiteBackRank);

    auto board = Board::fromFen(
        blackBackRank + "/pppppppp/8/8/8/8/PPPPPPPP/" + whiteBackRank + " w " + castlingRights + " - 0 1");
    if (!board) {
        throw std::runtime_error("Failed to construct the Chess960 initial board");
    }

    return board.value();
}

bool Chess960Rules::isCastlingMove(const Board&, Move move) const {
    return move.type == MoveType::CastleKingSide || move.type == MoveType::CastleQueenSide;
}

std::vector<Move> Chess960Rules::generatePseudoLegal(const Board& board) const {
    return generateChess960PseudoLegalMoves(board);
}

const VariantRules& standardRules() {
    static const StandardRules kStandardRules;
    return kStandardRules;
}

}  // namespace tempo::core
