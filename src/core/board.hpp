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

private:
    friend class StandardRules;

    void setPiece(Square square, Piece piece);
    void removePiece(Square square);
    void movePiece(Square from, Square to);
    void updateCastlingRightsForMove(Square from, Square to, Piece movedPiece, Piece capturedPiece);
    void clearForNewPosition();
    void initializeRepetitionHistory();
    [[nodiscard]] int repetitionCount(uint64_t hash) const;

    std::array<Piece, 64> squares_{};
    Color sideToMove_ = Color::White;
    CastlingRights castlingRights_ = CastlingRights::None;
    std::optional<Square> enPassantSquare_;
    int halfmoveClock_ = 0;
    int fullmoveNumber_ = 1;
    uint64_t zobrist_ = 0;
    std::vector<StateInfo> stateHistory_;
    std::vector<Move> moveHistory_;
    std::vector<uint64_t> repetitionHistory_;
    std::array<std::optional<Square>, 2> kingSquares_{};
};

}  // namespace tempo::core
