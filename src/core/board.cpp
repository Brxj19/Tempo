#include "core/board.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <vector>

#include "core/movegen.hpp"
#include "core/zobrist.hpp"

namespace tempo::core {
namespace {

constexpr Piece kNoPiece{};

constexpr std::size_t colorIndex(Color color) {
    return color == Color::White ? 0U : 1U;
}

constexpr int homeRank(Color color) {
    return color == Color::White ? 0 : 7;
}

constexpr CastlingRights castlingFlag(Color color, MoveType moveType) {
    if (color == Color::White) {
        return moveType == MoveType::CastleKingSide
            ? CastlingRights::WhiteKingSide
            : CastlingRights::WhiteQueenSide;
    }

    return moveType == MoveType::CastleKingSide
        ? CastlingRights::BlackKingSide
        : CastlingRights::BlackQueenSide;
}

constexpr bool isCastleMoveType(MoveType moveType) {
    return moveType == MoveType::CastleKingSide || moveType == MoveType::CastleQueenSide;
}

uint64_t computeZobristForBoard(const Board& board) {
    uint64_t hash = 0;

    for (int index = 0; index < 64; ++index) {
        const Square square = static_cast<Square>(index);
        const Piece piece = board.pieceAt(square);
        hash ^= zobrist::pieceSquare(piece, square);
    }

    hash ^= zobrist::castling(board.castlingRights());

    if (board.enPassantSquare().has_value()) {
        hash ^= zobrist::enPassantFile(*board.enPassantSquare());
    }

    if (board.sideToMove() == Color::Black) {
        hash ^= zobrist::sideToMove();
    }

    return hash;
}

bool areKingsAdjacent(Square whiteKing, Square blackKing) {
    return std::max(std::abs(fileOf(whiteKing) - fileOf(blackKing)),
        std::abs(rankOf(whiteKing) - rankOf(blackKing))) <= 1;
}

std::vector<std::string> splitFields(const std::string& text) {
    std::istringstream stream(text);
    std::vector<std::string> fields;
    std::string field;

    while (stream >> field) {
        fields.push_back(field);
    }

    return fields;
}

Square squareForCastlingFile(Color color, int file) {
    return makeSquare(file, homeRank(color));
}

}  // namespace

Board::Board() {
    clearForNewPosition();
}

Expected<Board, FenError> Board::fromFen(std::string_view fen) {
    const std::string fenText(fen);
    const std::vector<std::string> fields = splitFields(fenText);
    if (fields.size() != 6) {
        return FenError::InvalidFieldCount;
    }

    Board board;
    board.clearForNewPosition();

    int rank = 7;
    int file = 0;
    int whiteKingCount = 0;
    int blackKingCount = 0;

    for (const char symbol : fields[0]) {
        if (symbol == '/') {
            if (file != 8 || rank == 0) {
                return FenError::InvalidBoard;
            }
            --rank;
            file = 0;
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(symbol)) != 0) {
            file += symbol - '0';
            if (file > 8) {
                return FenError::InvalidBoard;
            }
            continue;
        }

        const auto piece = pieceFromFenChar(symbol);
        if (!piece.has_value() || file >= 8 || rank < 0) {
            return FenError::InvalidBoard;
        }

        const Square square = makeSquare(file, rank);
        board.squares_[static_cast<std::size_t>(squareIndex(square))] = *piece;
        if (piece->type == PieceType::King) {
            if (piece->color == Color::White) {
                ++whiteKingCount;
                board.kingSquares_[colorIndex(Color::White)] = square;
            } else {
                ++blackKingCount;
                board.kingSquares_[colorIndex(Color::Black)] = square;
            }
        }
        if (piece->type == PieceType::Pawn && (rank == 0 || rank == 7)) {
            return FenError::InvalidBoard;
        }

        ++file;
    }

    if (rank != 0 || file != 8) {
        return FenError::InvalidBoard;
    }

    if (whiteKingCount != 1 || blackKingCount != 1) {
        return FenError::InvalidKings;
    }

    if (fields[1] == "w") {
        board.sideToMove_ = Color::White;
    } else if (fields[1] == "b") {
        board.sideToMove_ = Color::Black;
    } else {
        return FenError::InvalidSideToMove;
    }

    board.castlingRights_ = CastlingRights::None;
    bool usesShredderFen = false;
    if (fields[2] != "-") {
        for (const char symbol : fields[2]) {
            switch (symbol) {
            case 'K':
                if (board.kingSquare(Color::White) != Square::E1 ||
                    board.pieceAt(Square::H1) != makePiece(Color::White, PieceType::Rook)) {
                    return FenError::InvalidCastling;
                }
                board.castlingRights_ |= CastlingRights::WhiteKingSide;
                board.setCastlingRookFile(Color::White, MoveType::CastleKingSide, 7);
                break;
            case 'Q':
                if (board.kingSquare(Color::White) != Square::E1 ||
                    board.pieceAt(Square::A1) != makePiece(Color::White, PieceType::Rook)) {
                    return FenError::InvalidCastling;
                }
                board.castlingRights_ |= CastlingRights::WhiteQueenSide;
                board.setCastlingRookFile(Color::White, MoveType::CastleQueenSide, 0);
                break;
            case 'k':
                if (board.kingSquare(Color::Black) != Square::E8 ||
                    board.pieceAt(Square::H8) != makePiece(Color::Black, PieceType::Rook)) {
                    return FenError::InvalidCastling;
                }
                board.castlingRights_ |= CastlingRights::BlackKingSide;
                board.setCastlingRookFile(Color::Black, MoveType::CastleKingSide, 7);
                break;
            case 'q':
                if (board.kingSquare(Color::Black) != Square::E8 ||
                    board.pieceAt(Square::A8) != makePiece(Color::Black, PieceType::Rook)) {
                    return FenError::InvalidCastling;
                }
                board.castlingRights_ |= CastlingRights::BlackQueenSide;
                board.setCastlingRookFile(Color::Black, MoveType::CastleQueenSide, 0);
                break;
            default: {
                if ((symbol < 'A' || symbol > 'H') && (symbol < 'a' || symbol > 'h')) {
                    return FenError::InvalidCastling;
                }

                usesShredderFen = true;
                const Color color = std::isupper(static_cast<unsigned char>(symbol)) != 0
                    ? Color::White
                    : Color::Black;
                const int rookFile = static_cast<int>(std::tolower(static_cast<unsigned char>(symbol)) - 'a');
                const auto kingSquare = board.kingSquare(color);
                if (!kingSquare.has_value() ||
                    fileOf(*kingSquare) == rookFile ||
                    board.pieceAt(squareForCastlingFile(color, rookFile)) != makePiece(color, PieceType::Rook)) {
                    return FenError::InvalidCastling;
                }

                const MoveType moveType = rookFile > fileOf(*kingSquare)
                    ? MoveType::CastleKingSide
                    : MoveType::CastleQueenSide;
                const CastlingRights flag = castlingFlag(color, moveType);
                if (hasCastlingRight(board.castlingRights_, flag)) {
                    return FenError::InvalidCastling;
                }

                board.castlingRights_ |= flag;
                board.setCastlingRookFile(color, moveType, rookFile);
                break;
            }
            }
        }
    }

    if (usesShredderFen) {
        board.variant_ = VariantKind::Chess960;
    }

    if (fields[3] == "-") {
        board.enPassantSquare_.reset();
    } else {
        const auto square = squareFromString(fields[3]);
        if (!square.has_value()) {
            return FenError::InvalidEnPassant;
        }
        const int epRank = rankOf(*square);
        if (epRank != 2 && epRank != 5) {
            return FenError::InvalidEnPassant;
        }
        board.enPassantSquare_ = *square;
    }

    try {
        board.halfmoveClock_ = std::stoi(fields[4]);
    } catch (...) {
        return FenError::InvalidHalfmoveClock;
    }
    if (board.halfmoveClock_ < 0) {
        return FenError::InvalidHalfmoveClock;
    }

    try {
        board.fullmoveNumber_ = std::stoi(fields[5]);
    } catch (...) {
        return FenError::InvalidFullmoveNumber;
    }
    if (board.fullmoveNumber_ <= 0) {
        return FenError::InvalidFullmoveNumber;
    }

    const auto whiteKing = board.kingSquare(Color::White);
    const auto blackKing = board.kingSquare(Color::Black);
    if (!whiteKing.has_value() || !blackKing.has_value() || areKingsAdjacent(*whiteKing, *blackKing)) {
        return FenError::InvalidPosition;
    }

    board.zobrist_ = computeZobristForBoard(board);
    board.initializeRepetitionHistory();

    if (board.isInCheck(oppositeColor(board.sideToMove_))) {
        return FenError::InvalidPosition;
    }

    return board;
}

std::string Board::toFen() const {
    std::ostringstream builder;

    for (int rank = 7; rank >= 0; --rank) {
        int emptyCount = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece piece = pieceAt(makeSquare(file, rank));
            if (piece.isNone()) {
                ++emptyCount;
                continue;
            }

            if (emptyCount > 0) {
                builder << emptyCount;
                emptyCount = 0;
            }

            builder << pieceToFenChar(piece);
        }

        if (emptyCount > 0) {
            builder << emptyCount;
        }

        if (rank > 0) {
            builder << '/';
        }
    }

    builder << ' ' << (sideToMove_ == Color::White ? 'w' : 'b') << ' ';

    std::string castlingText;
    if (!isChess960()) {
        if (hasCastlingRight(castlingRights_, CastlingRights::WhiteKingSide)) {
            castlingText.push_back('K');
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::WhiteQueenSide)) {
            castlingText.push_back('Q');
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::BlackKingSide)) {
            castlingText.push_back('k');
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::BlackQueenSide)) {
            castlingText.push_back('q');
        }
    } else {
        if (hasCastlingRight(castlingRights_, CastlingRights::WhiteKingSide) &&
            kingSideRookFiles_[colorIndex(Color::White)].has_value()) {
            castlingText.push_back(static_cast<char>('A' + *kingSideRookFiles_[colorIndex(Color::White)]));
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::WhiteQueenSide) &&
            queenSideRookFiles_[colorIndex(Color::White)].has_value()) {
            castlingText.push_back(static_cast<char>('A' + *queenSideRookFiles_[colorIndex(Color::White)]));
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::BlackKingSide) &&
            kingSideRookFiles_[colorIndex(Color::Black)].has_value()) {
            castlingText.push_back(static_cast<char>('a' + *kingSideRookFiles_[colorIndex(Color::Black)]));
        }
        if (hasCastlingRight(castlingRights_, CastlingRights::BlackQueenSide) &&
            queenSideRookFiles_[colorIndex(Color::Black)].has_value()) {
            castlingText.push_back(static_cast<char>('a' + *queenSideRookFiles_[colorIndex(Color::Black)]));
        }
    }

    builder << (castlingText.empty() ? "-" : castlingText);
    builder << ' ';
    builder << (enPassantSquare_.has_value() ? squareToString(*enPassantSquare_) : "-");
    builder << ' ' << halfmoveClock_ << ' ' << fullmoveNumber_;
    return builder.str();
}

Color Board::sideToMove() const {
    return sideToMove_;
}

CastlingRights Board::castlingRights() const {
    return castlingRights_;
}

std::optional<Square> Board::enPassantSquare() const {
    return enPassantSquare_;
}

int Board::halfmoveClock() const {
    return halfmoveClock_;
}

int Board::fullmoveNumber() const {
    return fullmoveNumber_;
}

VariantKind Board::variant() const {
    return variant_;
}

bool Board::isChess960() const {
    return variant_ == VariantKind::Chess960;
}

std::vector<Move> Board::legalMoves() const {
    return generateLegalMoves(*this);
}

bool Board::isLegal(Move move) const {
    const std::vector<Move> moves = legalMoves();
    return std::find(moves.begin(), moves.end(), move) != moves.end();
}

Board Board::afterMove(Move move) const {
    Board copy = *this;
    copy.makeMove(move);
    return copy;
}

void Board::makeMove(Move move) {
    const Piece movedPiece = pieceAt(move.from);
    Piece capturedPiece = pieceAt(move.to);

    StateInfo state;
    state.move = move;
    state.movedPiece = movedPiece;
    state.castlingRights = castlingRights_;
    state.enPassantSquare = enPassantSquare_;
    state.halfmoveClock = halfmoveClock_;
    state.fullmoveNumber = fullmoveNumber_;
    state.zobrist = zobrist_;

    const Color movingSide = sideToMove_;

    zobrist_ ^= zobrist::castling(castlingRights_);
    if (enPassantSquare_.has_value()) {
        zobrist_ ^= zobrist::enPassantFile(*enPassantSquare_);
    }

    enPassantSquare_.reset();

    if (move.type == MoveType::EnPassant) {
        const Square capturedSquare = makeSquare(fileOf(move.to), rankOf(move.from));
        capturedPiece = pieceAt(capturedSquare);
        removePiece(capturedSquare);
    }

    if (isCastleMoveType(move.type)) {
        const auto rookFrom = castlingRookSquare(movingSide, move.type);
        if (!rookFrom.has_value()) {
            return;
        }

        state.rookFrom = *rookFrom;
        state.rookTo = castlingRookDestination(movingSide, move.type);
        capturedPiece = Piece{};

        removePiece(move.from);
        removePiece(*rookFrom);
        setPiece(move.to, movedPiece);
        setPiece(state.rookTo, makePiece(movingSide, PieceType::Rook));
    } else if (isPromotionMove(move)) {
        removePiece(move.from);
        if (!capturedPiece.isNone()) {
            removePiece(move.to);
        }
        setPiece(move.to, makePiece(movingSide, move.promotion));
    } else {
        if (!capturedPiece.isNone()) {
            removePiece(move.to);
        }
        movePiece(move.from, move.to);
    }

    state.capturedPiece = capturedPiece;
    updateCastlingRightsForMove(move.from, move.to, movedPiece, capturedPiece);

    if (move.type == MoveType::DoublePawnPush) {
        enPassantSquare_ = makeSquare(fileOf(move.from), (rankOf(move.from) + rankOf(move.to)) / 2);
    }

    const bool pawnMove = movedPiece.type == PieceType::Pawn;
    if (pawnMove || !capturedPiece.isNone()) {
        halfmoveClock_ = 0;
    } else {
        ++halfmoveClock_;
    }

    if (movingSide == Color::Black) {
        ++fullmoveNumber_;
    }

    zobrist_ ^= zobrist::castling(castlingRights_);
    if (enPassantSquare_.has_value()) {
        zobrist_ ^= zobrist::enPassantFile(*enPassantSquare_);
    }

    sideToMove_ = oppositeColor(sideToMove_);
    zobrist_ ^= zobrist::sideToMove();

    moveHistory_.push_back(move);
    stateHistory_.push_back(state);
    repetitionHistory_.push_back(zobrist_);
}

void Board::unmakeMove() {
    if (stateHistory_.empty()) {
        return;
    }

    const StateInfo state = stateHistory_.back();
    stateHistory_.pop_back();

    sideToMove_ = state.movedPiece.color;
    castlingRights_ = state.castlingRights;
    enPassantSquare_ = state.enPassantSquare;
    halfmoveClock_ = state.halfmoveClock;
    fullmoveNumber_ = state.fullmoveNumber;
    zobrist_ = state.zobrist;

    if (!moveHistory_.empty()) {
        moveHistory_.pop_back();
    }
    if (!repetitionHistory_.empty()) {
        repetitionHistory_.pop_back();
    }

    const Move move = state.move;

    if (isCastleMoveType(move.type)) {
        removePiece(move.to);
        removePiece(state.rookTo);
        setPiece(move.from, state.movedPiece);
        setPiece(state.rookFrom, makePiece(sideToMove_, PieceType::Rook));
    } else if (move.type == MoveType::EnPassant) {
        squares_[static_cast<std::size_t>(squareIndex(move.from))] = state.movedPiece;
        squares_[static_cast<std::size_t>(squareIndex(move.to))] = Piece{};
        const Square capturedSquare = makeSquare(fileOf(move.to), rankOf(move.from));
        squares_[static_cast<std::size_t>(squareIndex(capturedSquare))] = state.capturedPiece;
    } else if (isPromotionMove(move)) {
        squares_[static_cast<std::size_t>(squareIndex(move.from))] = state.movedPiece;
        squares_[static_cast<std::size_t>(squareIndex(move.to))] = Piece{};
        if (!state.capturedPiece.isNone()) {
            squares_[static_cast<std::size_t>(squareIndex(move.to))] = state.capturedPiece;
        }
    } else {
        squares_[static_cast<std::size_t>(squareIndex(move.from))] = state.movedPiece;
        squares_[static_cast<std::size_t>(squareIndex(move.to))] = Piece{};
        if (!state.capturedPiece.isNone()) {
            squares_[static_cast<std::size_t>(squareIndex(move.to))] = state.capturedPiece;
        }
    }

    if (state.movedPiece.type == PieceType::King) {
        kingSquares_[colorIndex(sideToMove_)] = move.from;
    }

    zobrist_ = state.zobrist;
}

GameResult Board::result() const {
    const std::vector<Move> moves = legalMoves();
    if (moves.empty()) {
        if (isInCheck(sideToMove_)) {
            return sideToMove_ == Color::White
                ? GameResult::BlackWinsCheckmate
                : GameResult::WhiteWinsCheckmate;
        }

        return GameResult::DrawStalemate;
    }

    if (hasInsufficientMaterial()) {
        return GameResult::DrawInsufficientMaterial;
    }

    const int repetitions = repetitionCount(zobrist_);
    if (repetitions >= 5) {
        return GameResult::DrawFivefoldRepetition;
    }
    if (halfmoveClock_ >= 150) {
        return GameResult::DrawSeventyFiveMoveRule;
    }
    if (repetitions >= 3) {
        return GameResult::DrawThreefoldRepetition;
    }
    if (halfmoveClock_ >= 100) {
        return GameResult::DrawFiftyMoveRule;
    }

    return GameResult::Ongoing;
}

uint64_t Board::zobrist() const {
    return zobrist_;
}

const Piece& Board::pieceAt(Square square) const {
    if (!isValidSquare(square)) {
        return kNoPiece;
    }

    return squares_[static_cast<std::size_t>(squareIndex(square))];
}

bool Board::isSquareOccupied(Square square) const {
    return !pieceAt(square).isNone();
}

bool Board::isSquareAttacked(Square square, Color byColor) const {
    if (!isValidSquare(square)) {
        return false;
    }

    const int forward = byColor == Color::White ? 1 : -1;
    for (const int fileDelta : {-1, 1}) {
        const Square origin = makeSquare(fileOf(square) + fileDelta, rankOf(square) - forward);
        if (isValidSquare(origin)) {
            const Piece piece = pieceAt(origin);
            if (!piece.isNone() && piece.color == byColor && piece.type == PieceType::Pawn) {
                return true;
            }
        }
    }

    constexpr int kKnightOffsets[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
    };
    for (const auto& offset : kKnightOffsets) {
        const Square origin = makeSquare(fileOf(square) + offset[0], rankOf(square) + offset[1]);
        if (!isValidSquare(origin)) {
            continue;
        }
        const Piece piece = pieceAt(origin);
        if (!piece.isNone() && piece.color == byColor && piece.type == PieceType::Knight) {
            return true;
        }
    }

    constexpr int kBishopDirections[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    for (const auto& direction : kBishopDirections) {
        int file = fileOf(square) + direction[0];
        int rank = rankOf(square) + direction[1];
        while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            const Square target = makeSquare(file, rank);
            const Piece piece = pieceAt(target);
            if (!piece.isNone()) {
                if (piece.color == byColor &&
                    (piece.type == PieceType::Bishop || piece.type == PieceType::Queen)) {
                    return true;
                }
                break;
            }
            file += direction[0];
            rank += direction[1];
        }
    }

    constexpr int kRookDirections[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& direction : kRookDirections) {
        int file = fileOf(square) + direction[0];
        int rank = rankOf(square) + direction[1];
        while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            const Square target = makeSquare(file, rank);
            const Piece piece = pieceAt(target);
            if (!piece.isNone()) {
                if (piece.color == byColor &&
                    (piece.type == PieceType::Rook || piece.type == PieceType::Queen)) {
                    return true;
                }
                break;
            }
            file += direction[0];
            rank += direction[1];
        }
    }

    for (int fileDelta = -1; fileDelta <= 1; ++fileDelta) {
        for (int rankDelta = -1; rankDelta <= 1; ++rankDelta) {
            if (fileDelta == 0 && rankDelta == 0) {
                continue;
            }
            const Square origin = makeSquare(fileOf(square) + fileDelta, rankOf(square) + rankDelta);
            if (!isValidSquare(origin)) {
                continue;
            }
            const Piece piece = pieceAt(origin);
            if (!piece.isNone() && piece.color == byColor && piece.type == PieceType::King) {
                return true;
            }
        }
    }

    return false;
}

bool Board::isInCheck(Color color) const {
    const auto square = kingSquare(color);
    if (!square.has_value()) {
        return false;
    }
    return isSquareAttacked(*square, oppositeColor(color));
}

std::optional<Square> Board::kingSquare(Color color) const {
    return kingSquares_[colorIndex(color)];
}

const std::vector<Move>& Board::moveHistory() const {
    return moveHistory_;
}

bool Board::hasInsufficientMaterial() const {
    int whiteKnights = 0;
    int blackKnights = 0;
    std::vector<Square> bishopSquares;

    for (int index = 0; index < 64; ++index) {
        const Piece piece = squares_[static_cast<std::size_t>(index)];
        if (piece.isNone() || piece.type == PieceType::King) {
            continue;
        }

        if (piece.type == PieceType::Pawn || piece.type == PieceType::Rook || piece.type == PieceType::Queen) {
            return false;
        }

        if (piece.type == PieceType::Knight) {
            if (piece.color == Color::White) {
                ++whiteKnights;
            } else {
                ++blackKnights;
            }
        } else if (piece.type == PieceType::Bishop) {
            bishopSquares.push_back(static_cast<Square>(index));
        }
    }

    const int totalKnights = whiteKnights + blackKnights;
    if (bishopSquares.empty() && totalKnights == 0) {
        return true;
    }
    if (bishopSquares.empty() && totalKnights == 1) {
        return true;
    }
    if (bishopSquares.size() == 1 && totalKnights == 0) {
        return true;
    }
    if (totalKnights == 0 && !bishopSquares.empty()) {
        const int colorParity = (fileOf(bishopSquares.front()) + rankOf(bishopSquares.front())) % 2;
        return std::all_of(bishopSquares.begin(), bishopSquares.end(), [colorParity](Square square) {
            return (fileOf(square) + rankOf(square)) % 2 == colorParity;
        });
    }

    return false;
}

std::optional<Square> Board::castlingRookSquare(Color color, MoveType moveType) const {
    const auto file = castlingRookFile(color, moveType);
    if (!file.has_value()) {
        return std::nullopt;
    }

    return squareForCastlingFile(color, *file);
}

Square Board::castlingKingDestination(Color color, MoveType moveType) const {
    const int rank = homeRank(color);
    return moveType == MoveType::CastleKingSide ? makeSquare(6, rank) : makeSquare(2, rank);
}

Square Board::castlingRookDestination(Color color, MoveType moveType) const {
    const int rank = homeRank(color);
    return moveType == MoveType::CastleKingSide ? makeSquare(5, rank) : makeSquare(3, rank);
}

void Board::setPiece(Square square, Piece piece) {
    if (!isValidSquare(square)) {
        return;
    }

    Piece& current = squares_[static_cast<std::size_t>(squareIndex(square))];
    if (!current.isNone()) {
        if (current.type == PieceType::King) {
            kingSquares_[colorIndex(current.color)].reset();
        }
        zobrist_ ^= zobrist::pieceSquare(current, square);
    }
    current = piece;
    if (!piece.isNone()) {
        if (piece.type == PieceType::King) {
            kingSquares_[colorIndex(piece.color)] = square;
        }
        zobrist_ ^= zobrist::pieceSquare(piece, square);
    }
}

void Board::removePiece(Square square) {
    if (!isValidSquare(square)) {
        return;
    }
    setPiece(square, Piece{});
}

void Board::movePiece(Square from, Square to) {
    const Piece piece = pieceAt(from);
    removePiece(from);
    setPiece(to, piece);
}

void Board::updateCastlingRightsForMove(Square from, Square to, Piece movedPiece, Piece capturedPiece) {
    auto removeRights = [this](CastlingRights flag) {
        castlingRights_ = static_cast<CastlingRights>(
            static_cast<std::uint8_t>(castlingRights_) & ~static_cast<std::uint8_t>(flag));
    };

    if (movedPiece.type == PieceType::King) {
        if (movedPiece.color == Color::White) {
            removeRights(CastlingRights::WhiteKingSide);
            removeRights(CastlingRights::WhiteQueenSide);
        } else {
            removeRights(CastlingRights::BlackKingSide);
            removeRights(CastlingRights::BlackQueenSide);
        }
    }

    if (movedPiece.type == PieceType::Rook) {
        const auto kingSideSquare = castlingRookSquare(movedPiece.color, MoveType::CastleKingSide);
        const auto queenSideSquare = castlingRookSquare(movedPiece.color, MoveType::CastleQueenSide);
        if (kingSideSquare.has_value() && from == *kingSideSquare) {
            removeRights(castlingFlag(movedPiece.color, MoveType::CastleKingSide));
        }
        if (queenSideSquare.has_value() && from == *queenSideSquare) {
            removeRights(castlingFlag(movedPiece.color, MoveType::CastleQueenSide));
        }
    }

    if (capturedPiece.type == PieceType::Rook) {
        const auto kingSideSquare = castlingRookSquare(capturedPiece.color, MoveType::CastleKingSide);
        const auto queenSideSquare = castlingRookSquare(capturedPiece.color, MoveType::CastleQueenSide);
        if (kingSideSquare.has_value() && to == *kingSideSquare) {
            removeRights(castlingFlag(capturedPiece.color, MoveType::CastleKingSide));
        }
        if (queenSideSquare.has_value() && to == *queenSideSquare) {
            removeRights(castlingFlag(capturedPiece.color, MoveType::CastleQueenSide));
        }
    }
}

void Board::clearForNewPosition() {
    for (auto& square : squares_) {
        square = Piece{};
    }
    sideToMove_ = Color::White;
    castlingRights_ = CastlingRights::None;
    variant_ = VariantKind::Standard;
    enPassantSquare_.reset();
    halfmoveClock_ = 0;
    fullmoveNumber_ = 1;
    zobrist_ = 0;
    stateHistory_.clear();
    moveHistory_.clear();
    repetitionHistory_.clear();
    kingSquares_[colorIndex(Color::White)].reset();
    kingSquares_[colorIndex(Color::Black)].reset();
    kingSideRookFiles_[colorIndex(Color::White)] = 7;
    queenSideRookFiles_[colorIndex(Color::White)] = 0;
    kingSideRookFiles_[colorIndex(Color::Black)] = 7;
    queenSideRookFiles_[colorIndex(Color::Black)] = 0;
}

void Board::initializeRepetitionHistory() {
    repetitionHistory_.clear();
    repetitionHistory_.push_back(zobrist_);
}

void Board::setCastlingRookFile(Color color, MoveType moveType, std::optional<int> file) {
    if (moveType == MoveType::CastleKingSide) {
        kingSideRookFiles_[colorIndex(color)] = file;
    } else if (moveType == MoveType::CastleQueenSide) {
        queenSideRookFiles_[colorIndex(color)] = file;
    }
}

std::optional<int> Board::castlingRookFile(Color color, MoveType moveType) const {
    if (moveType == MoveType::CastleKingSide) {
        return kingSideRookFiles_[colorIndex(color)];
    }
    if (moveType == MoveType::CastleQueenSide) {
        return queenSideRookFiles_[colorIndex(color)];
    }
    return std::nullopt;
}

int Board::repetitionCount(uint64_t hash) const {
    return static_cast<int>(std::count(repetitionHistory_.begin(), repetitionHistory_.end(), hash));
}

}  // namespace tempo::core
