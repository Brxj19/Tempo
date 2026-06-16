#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/expected.hpp"
#include "core/move.hpp"
#include "core/types.hpp"

namespace tempo::core {

class Board {
public:
    struct StateInfo {
        Move move;
        Piece movedPiece;
        Piece capturedPiece;
        Square rookFrom = Square::None;
        Square rookTo = Square::None;
        CastlingRights castlingRights = CastlingRights::None;
        std::optional<Square> enPassantSquare;
        int halfmoveClock = 0;
        int fullmoveNumber = 1;
        uint64_t zobrist = 0;
    };

    Board();

    static Expected<Board, FenError> fromFen(std::string_view fen);

    [[nodiscard]] std::string toFen() const;
    [[nodiscard]] Color sideToMove() const;
    [[nodiscard]] CastlingRights castlingRights() const;
    [[nodiscard]] std::optional<Square> enPassantSquare() const;
    [[nodiscard]] int halfmoveClock() const;
    [[nodiscard]] int fullmoveNumber() const;
    [[nodiscard]] VariantKind variant() const;
    [[nodiscard]] bool isChess960() const;

    [[nodiscard]] std::vector<Move> legalMoves() const;
    [[nodiscard]] bool isLegal(Move move) const;
    [[nodiscard]] Board afterMove(Move move) const;
    void makeMove(Move move);
    void unmakeMove();

    [[nodiscard]] GameResult result() const;
    [[nodiscard]] uint64_t zobrist() const;

    [[nodiscard]] const Piece& pieceAt(Square square) const;
    [[nodiscard]] bool isSquareOccupied(Square square) const;
    [[nodiscard]] bool isSquareAttacked(Square square, Color byColor) const;
    [[nodiscard]] bool isInCheck(Color color) const;
    [[nodiscard]] std::optional<Square> kingSquare(Color color) const;
    [[nodiscard]] const std::vector<Move>& moveHistory() const;
    [[nodiscard]] bool hasInsufficientMaterial() const;
    [[nodiscard]] std::optional<Square> castlingRookSquare(Color color, MoveType moveType) const;
    [[nodiscard]] Square castlingKingDestination(Color color, MoveType moveType) const;
    [[nodiscard]] Square castlingRookDestination(Color color, MoveType moveType) const;

private:
    friend class StandardRules;
    friend class Chess960Rules;
    friend std::vector<Move> generateChess960PseudoLegalMoves(const Board& board);

    void setPiece(Square square, Piece piece);
    void removePiece(Square square);
    void movePiece(Square from, Square to);
    void updateCastlingRightsForMove(Square from, Square to, Piece movedPiece, Piece capturedPiece);
    void clearForNewPosition();
    void initializeRepetitionHistory();
    void setCastlingRookFile(Color color, MoveType moveType, std::optional<int> file);
    [[nodiscard]] std::optional<int> castlingRookFile(Color color, MoveType moveType) const;
    [[nodiscard]] int repetitionCount(uint64_t hash) const;

    std::array<Piece, 64> squares_{};
    Color sideToMove_ = Color::White;
    CastlingRights castlingRights_ = CastlingRights::None;
    VariantKind variant_ = VariantKind::Standard;
    std::optional<Square> enPassantSquare_;
    int halfmoveClock_ = 0;
    int fullmoveNumber_ = 1;
    uint64_t zobrist_ = 0;
    std::vector<StateInfo> stateHistory_;
    std::vector<Move> moveHistory_;
    std::vector<uint64_t> repetitionHistory_;
    std::array<std::optional<Square>, 2> kingSquares_{};
    std::array<std::optional<int>, 2> kingSideRookFiles_{};
    std::array<std::optional<int>, 2> queenSideRookFiles_{};
};

}  // namespace tempo::core
