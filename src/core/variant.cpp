#include "core/variant.hpp"

#include <stdexcept>

#include "core/movegen.hpp"

namespace tempo::core {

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
    return generatePseudoLegalMoves(board);
}

const VariantRules& standardRules() {
    static const StandardRules kStandardRules;
    return kStandardRules;
}

}  // namespace tempo::core
