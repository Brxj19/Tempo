#include "core/movegen.hpp"

#include <vector>

namespace tempo::core {
namespace {

void addPromotionMoves(std::vector<Move>& moves, Square from, Square to, bool isCapture) {
    const MoveType type = isCapture ? MoveType::PromotionCapture : MoveType::Promotion;
    moves.push_back(Move{from, to, PieceType::Queen, type});
    moves.push_back(Move{from, to, PieceType::Rook, type});
    moves.push_back(Move{from, to, PieceType::Bishop, type});
    moves.push_back(Move{from, to, PieceType::Knight, type});
}

void addSlidingMoves(std::vector<Move>& moves, const Board& board, Square from, Color side, const int directions[][2], int directionCount) {
    for (int directionIndex = 0; directionIndex < directionCount; ++directionIndex) {
        int file = fileOf(from) + directions[directionIndex][0];
        int rank = rankOf(from) + directions[directionIndex][1];

        while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            const Square to = makeSquare(file, rank);
            const Piece target = board.pieceAt(to);
            if (target.isNone()) {
                moves.push_back(Move{from, to, PieceType::None, MoveType::Quiet});
            } else {
                if (target.color != side) {
                    moves.push_back(Move{from, to, PieceType::None, MoveType::Capture});
                }
                break;
            }

            file += directions[directionIndex][0];
            rank += directions[directionIndex][1];
        }
    }
}

}  // namespace

std::vector<Move> generatePseudoLegalMoves(const Board& board) {
    std::vector<Move> moves;
    const Color side = board.sideToMove();
    const Color enemy = oppositeColor(side);

    constexpr int kKnightOffsets[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
    };
    constexpr int kBishopDirections[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    constexpr int kRookDirections[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    for (int index = 0; index < 64; ++index) {
        const Square from = static_cast<Square>(index);
        const Piece piece = board.pieceAt(from);
        if (piece.isNone() || piece.color != side) {
            continue;
        }

        switch (piece.type) {
        case PieceType::Pawn: {
            const int step = side == Color::White ? 1 : -1;
            const int startRank = side == Color::White ? 1 : 6;
            const int promotionRank = side == Color::White ? 6 : 1;
            const int nextRank = rankOf(from) + step;

            const Square oneForward = makeSquare(fileOf(from), nextRank);
            if (isValidSquare(oneForward) && !board.isSquareOccupied(oneForward)) {
                if (rankOf(from) == promotionRank) {
                    addPromotionMoves(moves, from, oneForward, false);
                } else {
                    moves.push_back(Move{from, oneForward, PieceType::None, MoveType::Quiet});
                    const Square twoForward = makeSquare(fileOf(from), rankOf(from) + 2 * step);
                    if (rankOf(from) == startRank && !board.isSquareOccupied(twoForward)) {
                        moves.push_back(Move{from, twoForward, PieceType::None, MoveType::DoublePawnPush});
                    }
                }
            }

            for (const int fileDelta : {-1, 1}) {
                const Square captureSquare = makeSquare(fileOf(from) + fileDelta, nextRank);
                if (!isValidSquare(captureSquare)) {
                    continue;
                }

                const Piece target = board.pieceAt(captureSquare);
                if (!target.isNone() && target.color == enemy) {
                    if (rankOf(from) == promotionRank) {
                        addPromotionMoves(moves, from, captureSquare, true);
                    } else {
                        moves.push_back(Move{from, captureSquare, PieceType::None, MoveType::Capture});
                    }
                } else if (board.enPassantSquare().has_value() && *board.enPassantSquare() == captureSquare) {
                    moves.push_back(Move{from, captureSquare, PieceType::None, MoveType::EnPassant});
                }
            }
            break;
        }

        case PieceType::Knight:
            for (const auto& offset : kKnightOffsets) {
                const Square to = makeSquare(fileOf(from) + offset[0], rankOf(from) + offset[1]);
                if (!isValidSquare(to)) {
                    continue;
                }
                const Piece target = board.pieceAt(to);
                if (target.isNone()) {
                    moves.push_back(Move{from, to, PieceType::None, MoveType::Quiet});
                } else if (target.color != side) {
                    moves.push_back(Move{from, to, PieceType::None, MoveType::Capture});
                }
            }
            break;

        case PieceType::Bishop:
            addSlidingMoves(moves, board, from, side, kBishopDirections, 4);
            break;

        case PieceType::Rook:
            addSlidingMoves(moves, board, from, side, kRookDirections, 4);
            break;

        case PieceType::Queen: {
            addSlidingMoves(moves, board, from, side, kBishopDirections, 4);
            addSlidingMoves(moves, board, from, side, kRookDirections, 4);
            break;
        }

        case PieceType::King:
            for (int fileDelta = -1; fileDelta <= 1; ++fileDelta) {
                for (int rankDelta = -1; rankDelta <= 1; ++rankDelta) {
                    if (fileDelta == 0 && rankDelta == 0) {
                        continue;
                    }
                    const Square to = makeSquare(fileOf(from) + fileDelta, rankOf(from) + rankDelta);
                    if (!isValidSquare(to)) {
                        continue;
                    }
                    const Piece target = board.pieceAt(to);
                    if (target.isNone()) {
                        moves.push_back(Move{from, to, PieceType::None, MoveType::Quiet});
                    } else if (target.color != side) {
                        moves.push_back(Move{from, to, PieceType::None, MoveType::Capture});
                    }
                }
            }

            if (side == Color::White && from == Square::E1 && !board.isInCheck(Color::White)) {
                if (hasCastlingRight(board.castlingRights(), CastlingRights::WhiteKingSide) &&
                    !board.isSquareOccupied(Square::F1) &&
                    !board.isSquareOccupied(Square::G1) &&
                    !board.isSquareAttacked(Square::F1, enemy) &&
                    !board.isSquareAttacked(Square::G1, enemy) &&
                    board.pieceAt(Square::H1) == makePiece(Color::White, PieceType::Rook)) {
                    moves.push_back(Move{Square::E1, Square::G1, PieceType::None, MoveType::CastleKingSide});
                }

                if (hasCastlingRight(board.castlingRights(), CastlingRights::WhiteQueenSide) &&
                    !board.isSquareOccupied(Square::D1) &&
                    !board.isSquareOccupied(Square::C1) &&
                    !board.isSquareOccupied(Square::B1) &&
                    !board.isSquareAttacked(Square::D1, enemy) &&
                    !board.isSquareAttacked(Square::C1, enemy) &&
                    board.pieceAt(Square::A1) == makePiece(Color::White, PieceType::Rook)) {
                    moves.push_back(Move{Square::E1, Square::C1, PieceType::None, MoveType::CastleQueenSide});
                }
            } else if (side == Color::Black && from == Square::E8 && !board.isInCheck(Color::Black)) {
                if (hasCastlingRight(board.castlingRights(), CastlingRights::BlackKingSide) &&
                    !board.isSquareOccupied(Square::F8) &&
                    !board.isSquareOccupied(Square::G8) &&
                    !board.isSquareAttacked(Square::F8, enemy) &&
                    !board.isSquareAttacked(Square::G8, enemy) &&
                    board.pieceAt(Square::H8) == makePiece(Color::Black, PieceType::Rook)) {
                    moves.push_back(Move{Square::E8, Square::G8, PieceType::None, MoveType::CastleKingSide});
                }

                if (hasCastlingRight(board.castlingRights(), CastlingRights::BlackQueenSide) &&
                    !board.isSquareOccupied(Square::D8) &&
                    !board.isSquareOccupied(Square::C8) &&
                    !board.isSquareOccupied(Square::B8) &&
                    !board.isSquareAttacked(Square::D8, enemy) &&
                    !board.isSquareAttacked(Square::C8, enemy) &&
                    board.pieceAt(Square::A8) == makePiece(Color::Black, PieceType::Rook)) {
                    moves.push_back(Move{Square::E8, Square::C8, PieceType::None, MoveType::CastleQueenSide});
                }
            }
            break;

        case PieceType::None:
            break;
        }
    }

    return moves;
}

std::vector<Move> generateLegalMoves(const Board& board) {
    const Color movingSide = board.sideToMove();
    const std::vector<Move> pseudoMoves = generatePseudoLegalMoves(board);
    std::vector<Move> legalMoves;
    legalMoves.reserve(pseudoMoves.size());

    Board workingBoard = board;
    for (const Move& move : pseudoMoves) {
        workingBoard.makeMove(move);
        if (!workingBoard.isInCheck(movingSide)) {
            legalMoves.push_back(move);
        }
        workingBoard.unmakeMove();
    }

    return legalMoves;
}

}  // namespace tempo::core
