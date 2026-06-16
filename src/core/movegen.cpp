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

void addCommonPseudoLegalMoves(std::vector<Move>& moves, const Board& board) {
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

        case PieceType::Queen:
            addSlidingMoves(moves, board, from, side, kBishopDirections, 4);
            addSlidingMoves(moves, board, from, side, kRookDirections, 4);
            break;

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
            break;

        case PieceType::None:
            break;
        }
    }
}

bool canCastleStandard(const Board& board, Color side, MoveType moveType) {
    const Color enemy = oppositeColor(side);
    const Square kingSquare = side == Color::White ? Square::E1 : Square::E8;
    if (board.kingSquare(side) != kingSquare || board.isInCheck(side)) {
        return false;
    }

    if (moveType == MoveType::CastleKingSide) {
        const Square rookSquare = side == Color::White ? Square::H1 : Square::H8;
        const Square fSquare = side == Color::White ? Square::F1 : Square::F8;
        const Square gSquare = side == Color::White ? Square::G1 : Square::G8;
        return board.pieceAt(rookSquare) == makePiece(side, PieceType::Rook) &&
            !board.isSquareOccupied(fSquare) &&
            !board.isSquareOccupied(gSquare) &&
            !board.isSquareAttacked(fSquare, enemy) &&
            !board.isSquareAttacked(gSquare, enemy);
    }

    const Square rookSquare = side == Color::White ? Square::A1 : Square::A8;
    const Square bSquare = side == Color::White ? Square::B1 : Square::B8;
    const Square cSquare = side == Color::White ? Square::C1 : Square::C8;
    const Square dSquare = side == Color::White ? Square::D1 : Square::D8;
    return board.pieceAt(rookSquare) == makePiece(side, PieceType::Rook) &&
        !board.isSquareOccupied(bSquare) &&
        !board.isSquareOccupied(cSquare) &&
        !board.isSquareOccupied(dSquare) &&
        !board.isSquareAttacked(dSquare, enemy) &&
        !board.isSquareAttacked(cSquare, enemy);
}

void addCastlingMoves(std::vector<Move>& moves, const Board& board, bool chess960) {
    const Color side = board.sideToMove();
    const auto kingStart = board.kingSquare(side);
    if (!kingStart.has_value()) {
        return;
    }

    const auto tryCastle = [&](MoveType moveType) {
        const CastlingRights rights = side == Color::White
            ? (moveType == MoveType::CastleKingSide ? CastlingRights::WhiteKingSide : CastlingRights::WhiteQueenSide)
            : (moveType == MoveType::CastleKingSide ? CastlingRights::BlackKingSide : CastlingRights::BlackQueenSide);

        if (!hasCastlingRight(board.castlingRights(), rights)) {
            return;
        }

        const bool legal = !chess960 && canCastleStandard(board, side, moveType);
        if (legal) {
            moves.push_back(Move{*kingStart, board.castlingKingDestination(side, moveType), PieceType::None, moveType});
        }
    };

    tryCastle(MoveType::CastleKingSide);
    tryCastle(MoveType::CastleQueenSide);
}

}  // namespace

std::vector<Move> generatePseudoLegalMoves(const Board& board) {
    return board.isChess960() ? generateChess960PseudoLegalMoves(board) : generateStandardPseudoLegalMoves(board);
}

std::vector<Move> generateStandardPseudoLegalMoves(const Board& board) {
    std::vector<Move> moves;
    addCommonPseudoLegalMoves(moves, board);
    addCastlingMoves(moves, board, false);
    return moves;
}

std::vector<Move> generateChess960PseudoLegalMoves(const Board& board) {
    std::vector<Move> moves;
    addCommonPseudoLegalMoves(moves, board);

    const Color side = board.sideToMove();
    const Color enemy = oppositeColor(side);
    const auto kingStart = board.kingSquare(side);
    if (!kingStart.has_value() || board.isInCheck(side)) {
        return moves;
    }

    const auto tryCastle = [&](MoveType moveType, CastlingRights rights) {
        if (!hasCastlingRight(board.castlingRights(), rights)) {
            return;
        }

        const auto rookStart = board.castlingRookSquare(side, moveType);
        if (!rookStart.has_value() ||
            board.pieceAt(*kingStart) != makePiece(side, PieceType::King) ||
            board.pieceAt(*rookStart) != makePiece(side, PieceType::Rook)) {
            return;
        }

        const Square kingDestination = board.castlingKingDestination(side, moveType);
        const Square rookDestination = board.castlingRookDestination(side, moveType);

        const int minBetween = std::min(fileOf(*kingStart), fileOf(*rookStart));
        const int maxBetween = std::max(fileOf(*kingStart), fileOf(*rookStart));
        for (int file = minBetween + 1; file < maxBetween; ++file) {
            const Square square = makeSquare(file, rankOf(*kingStart));
            if (board.isSquareOccupied(square)) {
                return;
            }
        }

        const int kingStep = fileOf(kingDestination) >= fileOf(*kingStart) ? 1 : -1;
        if (*kingStart != kingDestination) {
            for (int file = fileOf(*kingStart) + kingStep;; file += kingStep) {
                const Square square = makeSquare(file, rankOf(*kingStart));
                if (square != *rookStart && board.isSquareOccupied(square)) {
                    return;
                }
                if (file == fileOf(kingDestination)) {
                    break;
                }
            }
        }

        const int rookStep = fileOf(rookDestination) >= fileOf(*rookStart) ? 1 : -1;
        if (*rookStart != rookDestination) {
            for (int file = fileOf(*rookStart) + rookStep;; file += rookStep) {
                const Square square = makeSquare(file, rankOf(*rookStart));
                if (square != *kingStart && square != kingDestination && board.isSquareOccupied(square)) {
                    return;
                }
                if (file == fileOf(rookDestination)) {
                    break;
                }
            }
        }

        Board probe = board;
        probe.removePiece(*kingStart);
        probe.removePiece(*rookStart);

        if (*kingStart == kingDestination) {
            probe.setPiece(kingDestination, makePiece(side, PieceType::King));
            if (probe.isSquareAttacked(kingDestination, enemy)) {
                return;
            }
        } else {
            for (int file = fileOf(*kingStart) + kingStep;; file += kingStep) {
                const Square square = makeSquare(file, rankOf(*kingStart));
                probe.setPiece(square, makePiece(side, PieceType::King));
                const bool attacked = probe.isSquareAttacked(square, enemy);
                probe.removePiece(square);
                if (attacked) {
                    return;
                }
                if (file == fileOf(kingDestination)) {
                    break;
                }
            }
        }

        moves.push_back(Move{*kingStart, kingDestination, PieceType::None, moveType});
    };

    tryCastle(MoveType::CastleKingSide, side == Color::White ? CastlingRights::WhiteKingSide : CastlingRights::BlackKingSide);
    tryCastle(MoveType::CastleQueenSide, side == Color::White ? CastlingRights::WhiteQueenSide : CastlingRights::BlackQueenSide);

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
