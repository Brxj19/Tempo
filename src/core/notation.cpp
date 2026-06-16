#include "core/notation.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace tempo::core {
namespace {

std::string normalizeSan(std::string text) {
    text.erase(std::remove_if(text.begin(), text.end(), [](char ch) {
        return std::isspace(static_cast<unsigned char>(ch)) != 0;
    }), text.end());

    std::replace(text.begin(), text.end(), '0', 'O');

    while (!text.empty() && (text.back() == '+' || text.back() == '#')) {
        text.pop_back();
    }

    return text;
}

char promotionSuffix(PieceType promotion) {
    switch (promotion) {
    case PieceType::Queen:
        return 'q';
    case PieceType::Rook:
        return 'r';
    case PieceType::Bishop:
        return 'b';
    case PieceType::Knight:
        return 'n';
    default:
        return '\0';
    }
}

}  // namespace

std::string moveToSan(const Move& move, const Board& board) {
    const Piece piece = board.pieceAt(move.from);
    if (move.type == MoveType::CastleKingSide) {
        Board next = board.afterMove(move);
        std::string san = "O-O";
        const GameResult result = next.result();
        if (result == GameResult::WhiteWinsCheckmate || result == GameResult::BlackWinsCheckmate) {
            san.push_back('#');
        } else if (next.isInCheck(next.sideToMove())) {
            san.push_back('+');
        }
        return san;
    }
    if (move.type == MoveType::CastleQueenSide) {
        Board next = board.afterMove(move);
        std::string san = "O-O-O";
        const GameResult result = next.result();
        if (result == GameResult::WhiteWinsCheckmate || result == GameResult::BlackWinsCheckmate) {
            san.push_back('#');
        } else if (next.isInCheck(next.sideToMove())) {
            san.push_back('+');
        }
        return san;
    }

    std::string san;
    const char pieceLetter = pieceTypeToSanLetter(piece.type);
    if (pieceLetter != '\0') {
        san.push_back(pieceLetter);
    }

    const std::vector<Move> legalMoves = board.legalMoves();
    if (piece.type != PieceType::Pawn) {
        std::vector<Move> conflicts;
        for (const Move& candidate : legalMoves) {
            if (candidate == move) {
                continue;
            }
            const Piece candidatePiece = board.pieceAt(candidate.from);
            if (candidatePiece.type == piece.type && candidate.to == move.to) {
                conflicts.push_back(candidate);
            }
        }

        if (!conflicts.empty()) {
            const bool fileConflict = std::any_of(conflicts.begin(), conflicts.end(), [&](const Move& candidate) {
                return fileOf(candidate.from) == fileOf(move.from);
            });
            const bool rankConflict = std::any_of(conflicts.begin(), conflicts.end(), [&](const Move& candidate) {
                return rankOf(candidate.from) == rankOf(move.from);
            });

            if (!fileConflict) {
                san.push_back(static_cast<char>('a' + fileOf(move.from)));
            } else if (!rankConflict) {
                san.push_back(static_cast<char>('1' + rankOf(move.from)));
            } else {
                san.push_back(static_cast<char>('a' + fileOf(move.from)));
                san.push_back(static_cast<char>('1' + rankOf(move.from)));
            }
        }
    } else if (isCaptureMove(move)) {
        san.push_back(static_cast<char>('a' + fileOf(move.from)));
    }

    if (isCaptureMove(move)) {
        san.push_back('x');
    }

    san += squareToString(move.to);

    if (isPromotionMove(move)) {
        san.push_back('=');
        san.push_back(pieceTypeToSanLetter(move.promotion));
    }

    Board next = board.afterMove(move);
    const GameResult result = next.result();
    if (result == GameResult::WhiteWinsCheckmate || result == GameResult::BlackWinsCheckmate) {
        san.push_back('#');
    } else if (next.isInCheck(next.sideToMove())) {
        san.push_back('+');
    }

    return san;
}

Expected<Move, std::string> moveFromSan(std::string_view san, const Board& board) {
    const std::string normalized = normalizeSan(std::string(san));
    for (const Move& move : board.legalMoves()) {
        if (normalizeSan(moveToSan(move, board)) == normalized) {
            return move;
        }
    }

    return std::string("Illegal SAN move for the current position");
}

std::string moveToUci(const Move& move) {
    std::string text = squareToString(move.from) + squareToString(move.to);
    if (isPromotionMove(move)) {
        text.push_back(promotionSuffix(move.promotion));
    }
    return text;
}

Expected<Move, std::string> moveFromUci(std::string_view uci, const Board& board) {
    if (uci.size() != 4 && uci.size() != 5) {
        return std::string("UCI text must be 4 or 5 characters");
    }

    const auto from = squareFromString(uci.substr(0, 2));
    const auto to = squareFromString(uci.substr(2, 2));
    if (!from.has_value() || !to.has_value()) {
        return std::string("UCI squares are invalid");
    }

    PieceType promotion = PieceType::None;
    if (uci.size() == 5) {
        switch (static_cast<char>(std::tolower(static_cast<unsigned char>(uci[4])))) {
        case 'q':
            promotion = PieceType::Queen;
            break;
        case 'r':
            promotion = PieceType::Rook;
            break;
        case 'b':
            promotion = PieceType::Bishop;
            break;
        case 'n':
            promotion = PieceType::Knight;
            break;
        default:
            return std::string("UCI promotion piece is invalid");
        }
    }

    for (const Move& move : board.legalMoves()) {
        if (move.from == *from && move.to == *to && move.promotion == promotion) {
            return move;
        }
    }

    return std::string("Illegal UCI move for the current position");
}

std::string moveToLan(const Move& move, const Board&) {
    return moveToUci(move);
}

Expected<Move, std::string> moveFromLan(std::string_view lan, const Board& board) {
    return moveFromUci(lan, board);
}

}  // namespace tempo::core
