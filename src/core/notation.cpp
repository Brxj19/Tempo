#include "core/notation.hpp"

#include <algorithm>
#include <cctype>
#include <optional>
#include <string>

namespace tempo::core {
namespace {

PieceType pieceTypeFromSanLetter(char letter) {
    switch (letter) {
    case 'K':
        return PieceType::King;
    case 'Q':
        return PieceType::Queen;
    case 'R':
        return PieceType::Rook;
    case 'B':
        return PieceType::Bishop;
    case 'N':
        return PieceType::Knight;
    case 'P':
        return PieceType::Pawn;
    default:
        return PieceType::None;
    }
}

struct SanParts {
    PieceType piece = PieceType::Pawn;
    std::optional<int> fromFile;
    std::optional<int> fromRank;
    int toFile = 0;
    int toRank = 0;
    std::optional<PieceType> promotion;
};

bool isFileLetter(char ch) {
    return ch >= 'a' && ch <= 'h';
}

bool isRankDigit(char ch) {
    return ch >= '1' && ch <= '8';
}

/// Takes the move apart from its end, because the square it goes to is the only part that is always there.
std::optional<SanParts> parseSan(std::string_view text) {
    SanParts parts;
    if (!text.empty()) {
        const PieceType promotion = pieceTypeFromSanLetter(text.back());
        if (promotion != PieceType::None) {
            parts.promotion = promotion;
            text.remove_suffix(1U);
            if (!text.empty() && text.back() == '=') {
                text.remove_suffix(1U);
            }
        }
    }
    if (text.size() < 2U || !isRankDigit(text.back()) || !isFileLetter(text[text.size() - 2U])) {
        return std::nullopt;
    }
    parts.toRank = text.back() - '1';
    parts.toFile = text[text.size() - 2U] - 'a';
    text.remove_suffix(2U);

    if (!text.empty() && (text.back() == 'x' || text.back() == ':' || text.back() == '-')) {
        text.remove_suffix(1U);
    }
    if (!text.empty() && isRankDigit(text.back())) {
        parts.fromRank = text.back() - '1';
        text.remove_suffix(1U);
    }
    if (!text.empty() && isFileLetter(text.back())) {
        parts.fromFile = text.back() - 'a';
        text.remove_suffix(1U);
    }
    if (!text.empty()) {
        parts.piece = pieceTypeFromSanLetter(text.back());
        text.remove_suffix(1U);
    }
    if (parts.piece == PieceType::None || !text.empty()) {
        return std::nullopt;
    }
    return parts;
}

bool isCastling(const Move& move) {
    return move.type == MoveType::CastleKingSide || move.type == MoveType::CastleQueenSide;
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
            // In Chess960 the king can castle to a square that it can also just step to
            if (candidate.from == move.from) {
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
    while (!san.empty() && std::isspace(static_cast<unsigned char>(san.front())) != 0) {
        san.remove_prefix(1U);
    }
    const std::size_t end = san.find_last_not_of("+#!? \t\r\n");
    san = san.substr(0, end == std::string_view::npos ? 0U : end + 1U);

    std::string castling(san);
    std::replace(castling.begin(), castling.end(), '0', 'O');
    if (castling == "O-O" || castling == "O-O-O") {
        const MoveType type = castling == "O-O" ? MoveType::CastleKingSide : MoveType::CastleQueenSide;
        for (const Move& move : board.legalMoves()) {
            if (move.type == type) {
                return move;
            }
        }
        return std::string("not possible in this position");
    }

    const std::optional<SanParts> parts = parseSan(san);
    if (!parts.has_value()) {
        return std::string("not a move");
    }

    std::optional<Move> found;
    for (const Move& move : board.legalMoves()) {
        const bool promotes = isPromotionMove(move);
        if (isCastling(move) || board.pieceAt(move.from).type != parts->piece ||
            fileOf(move.to) != parts->toFile || rankOf(move.to) != parts->toRank ||
            (parts->fromFile.has_value() && fileOf(move.from) != *parts->fromFile) ||
            (parts->fromRank.has_value() && rankOf(move.from) != *parts->fromRank) ||
            promotes != parts->promotion.has_value() || (promotes && move.promotion != *parts->promotion)) {
            continue;
        }
        if (found.has_value()) {
            return std::string("more than one piece can move there");
        }
        found = move;
    }
    if (!found.has_value()) {
        return std::string("not possible in this position");
    }
    return *found;
}

std::string moveToUci(const Move& move, const Board& board) {
    if (board.isChess960() &&
        (move.type == MoveType::CastleKingSide || move.type == MoveType::CastleQueenSide)) {
        const auto rookSquare = board.castlingRookSquare(board.sideToMove(), move.type);
        if (rookSquare.has_value()) {
            return squareToString(move.from) + squareToString(*rookSquare);
        }
    }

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

    for (const Move& move : board.legalMoves()) {
        if (moveToUci(move, board) == uci) {
            return move;
        }
    }

    return std::string("Illegal UCI move for the current position");
}

std::string moveToLan(const Move& move, const Board& board) {
    return moveToUci(move, board);
}

Expected<Move, std::string> moveFromLan(std::string_view lan, const Board& board) {
    return moveFromUci(lan, board);
}

}  // namespace tempo::core
