#pragma once

#include <cctype>
#include <cstdint>
#include <optional>
#include <string>

namespace tempo::core {

enum class Color : std::uint8_t {
    White,
    Black
};

[[nodiscard]] constexpr Color oppositeColor(Color color) {
    return color == Color::White ? Color::Black : Color::White;
}

enum class PieceType : std::uint8_t {
    None,
    Pawn,
    Knight,
    Bishop,
    Rook,
    Queen,
    King
};

enum class VariantKind : std::uint8_t {
    Standard,
    Chess960
};

enum class Square : int {
    A1 = 0, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8,
    None = -1
};

enum class CastlingRights : std::uint8_t {
    None = 0,
    WhiteKingSide = 1U << 0U,
    WhiteQueenSide = 1U << 1U,
    BlackKingSide = 1U << 2U,
    BlackQueenSide = 1U << 3U
};

enum class GameResult : std::uint8_t {
    Ongoing,
    WhiteWinsCheckmate,
    BlackWinsCheckmate,
    DrawStalemate,
    DrawInsufficientMaterial,
    DrawThreefoldRepetition,
    DrawFivefoldRepetition,
    DrawFiftyMoveRule,
    DrawSeventyFiveMoveRule
};

enum class FenError : std::uint8_t {
    InvalidFieldCount,
    InvalidBoard,
    InvalidSideToMove,
    InvalidCastling,
    InvalidEnPassant,
    InvalidHalfmoveClock,
    InvalidFullmoveNumber,
    InvalidKings,
    InvalidPosition
};

struct Piece {
    PieceType type = PieceType::None;
    Color color = Color::White;

    [[nodiscard]] constexpr bool isNone() const {
        return type == PieceType::None;
    }
};

[[nodiscard]] constexpr bool operator==(const Piece& lhs, const Piece& rhs) {
    return lhs.type == rhs.type && (lhs.type == PieceType::None || lhs.color == rhs.color);
}

[[nodiscard]] constexpr bool operator!=(const Piece& lhs, const Piece& rhs) {
    return !(lhs == rhs);
}

[[nodiscard]] constexpr CastlingRights operator|(CastlingRights lhs, CastlingRights rhs) {
    return static_cast<CastlingRights>(
        static_cast<std::uint8_t>(lhs) | static_cast<std::uint8_t>(rhs));
}

[[nodiscard]] constexpr CastlingRights operator&(CastlingRights lhs, CastlingRights rhs) {
    return static_cast<CastlingRights>(
        static_cast<std::uint8_t>(lhs) & static_cast<std::uint8_t>(rhs));
}

inline CastlingRights& operator|=(CastlingRights& lhs, CastlingRights rhs) {
    lhs = lhs | rhs;
    return lhs;
}

inline CastlingRights& operator&=(CastlingRights& lhs, CastlingRights rhs) {
    lhs = lhs & rhs;
    return lhs;
}

[[nodiscard]] constexpr bool hasCastlingRight(CastlingRights rights, CastlingRights flag) {
    return static_cast<std::uint8_t>(rights & flag) != 0U;
}

[[nodiscard]] constexpr int squareIndex(Square square) {
    return static_cast<int>(square);
}

[[nodiscard]] constexpr bool isValidSquare(Square square) {
    return square != Square::None && squareIndex(square) >= 0 && squareIndex(square) < 64;
}

[[nodiscard]] constexpr int fileOf(Square square) {
    return squareIndex(square) % 8;
}

[[nodiscard]] constexpr int rankOf(Square square) {
    return squareIndex(square) / 8;
}

[[nodiscard]] constexpr Square makeSquare(int file, int rank) {
    return (file < 0 || file >= 8 || rank < 0 || rank >= 8)
        ? Square::None
        : static_cast<Square>(rank * 8 + file);
}

[[nodiscard]] inline std::string squareToString(Square square) {
    if (!isValidSquare(square)) {
        return "-";
    }

    std::string text(2, 'a');
    text[0] = static_cast<char>('a' + fileOf(square));
    text[1] = static_cast<char>('1' + rankOf(square));
    return text;
}

[[nodiscard]] inline std::optional<Square> squareFromString(std::string_view text) {
    if (text.size() != 2 || text[0] < 'a' || text[0] > 'h' || text[1] < '1' || text[1] > '8') {
        return std::nullopt;
    }

    return makeSquare(text[0] - 'a', text[1] - '1');
}

[[nodiscard]] inline Piece makePiece(Color color, PieceType type) {
    return Piece{type, color};
}

[[nodiscard]] inline char pieceTypeToSanLetter(PieceType type) {
    switch (type) {
    case PieceType::Knight:
        return 'N';
    case PieceType::Bishop:
        return 'B';
    case PieceType::Rook:
        return 'R';
    case PieceType::Queen:
        return 'Q';
    case PieceType::King:
        return 'K';
    case PieceType::Pawn:
    case PieceType::None:
        return '\0';
    }

    return '\0';
}

[[nodiscard]] inline char pieceToFenChar(Piece piece) {
    char symbol = ' ';
    switch (piece.type) {
    case PieceType::Pawn:
        symbol = 'p';
        break;
    case PieceType::Knight:
        symbol = 'n';
        break;
    case PieceType::Bishop:
        symbol = 'b';
        break;
    case PieceType::Rook:
        symbol = 'r';
        break;
    case PieceType::Queen:
        symbol = 'q';
        break;
    case PieceType::King:
        symbol = 'k';
        break;
    case PieceType::None:
        return ' ';
    }

    return piece.color == Color::White ? static_cast<char>(std::toupper(symbol)) : symbol;
}

[[nodiscard]] inline std::optional<Piece> pieceFromFenChar(char symbol) {
    const bool isUpper = std::isupper(static_cast<unsigned char>(symbol)) != 0;
    const Color color = isUpper ? Color::White : Color::Black;
    const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(symbol)));

    switch (lower) {
    case 'p':
        return makePiece(color, PieceType::Pawn);
    case 'n':
        return makePiece(color, PieceType::Knight);
    case 'b':
        return makePiece(color, PieceType::Bishop);
    case 'r':
        return makePiece(color, PieceType::Rook);
    case 'q':
        return makePiece(color, PieceType::Queen);
    case 'k':
        return makePiece(color, PieceType::King);
    default:
        return std::nullopt;
    }
}

[[nodiscard]] inline int pieceTypeIndex(PieceType type) {
    return static_cast<int>(type) - 1;
}

[[nodiscard]] inline int pieceKeyIndex(Piece piece) {
    if (piece.isNone()) {
        return -1;
    }

    const int colorOffset = piece.color == Color::White ? 0 : 6;
    return colorOffset + pieceTypeIndex(piece.type);
}

}  // namespace tempo::core
