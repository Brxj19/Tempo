#include "gui/move_rating.hpp"

#include <algorithm>
#include <array>

#include "gui/board/eval_bar.hpp"
#include "pgn/opening_names.hpp"

namespace tempo::gui {
namespace {

using tempo::core::Board;
using tempo::core::Color;
using tempo::core::Move;
using tempo::core::PieceType;
using tempo::core::Square;
using tempo::engine::SearchScore;

constexpr double kExcellent = 0.02;
constexpr double kInaccuracy = 0.05;
constexpr double kMistake = 0.10;
constexpr double kBlunder = 0.15;
/// The other moves lose at least this much when a move is the only good one.
constexpr double kOnlyMove = 0.10;
/// With more than this the game is won anyway, and a sacrifice proves nothing.
constexpr double kWon = 0.90;
/// A sacrifice that leaves the player with less than this was no good idea.
constexpr double kNotWorse = 0.45;
/// In pawns. The exchange, a rook for a knight or a bishop, is the smallest sacrifice.
constexpr int kSacrifice = 2;
constexpr std::array<int, 7> kPieceValues{0, 1, 3, 3, 5, 9, 100};

/// PGN numbers: $1 is "!", $2 "?", $3 "!!", $4 "??", $5 "!?" and $6 "?!".
constexpr std::array<MoveRating, 7> kNags{
    MoveRating::None, MoveRating::Great, MoveRating::Mistake, MoveRating::Brilliant,
    MoveRating::Blunder, MoveRating::Interesting, MoveRating::Inaccuracy};

int valueOf(PieceType type) {
    return kPieceValues[static_cast<std::size_t>(type)];
}

double share(const SearchScore& scoreForWhite, Color side) {
    const double white = whiteShare(scoreForWhite);
    return side == Color::White ? white : 1.0 - white;
}

double chancesLost(const SearchScore& before, const SearchScore& after, Color mover) {
    return std::max(0.0, share(before, mover) - share(after, mover));
}

MoveRating badRating(double lost) {
    return lost >= kBlunder ? MoveRating::Blunder
        : lost >= kMistake  ? MoveRating::Mistake
        : lost >= kInaccuracy ? MoveRating::Inaccuracy
                              : MoveRating::None;
}

bool isMateAgainst(const SearchScore& scoreForWhite, Color side) {
    return scoreForWhite.kind == tempo::engine::SearchScoreKind::Mate &&
        (scoreForWhite.value > 0) == (side == Color::Black);
}

int capturedValue(const Board& board, const Move& move) {
    if (move.type == tempo::core::MoveType::EnPassant) {
        return valueOf(PieceType::Pawn);
    }
    // Castling in Chess960 can end on the square of the own rook.
    const tempo::core::Piece& taken = board.pieceAt(move.to);
    return taken.isNone() || taken.color == board.sideToMove() ? 0 : valueOf(taken.type);
}

/// What the side to move wins on this square, when both sides take back with their cheapest piece as long as it pays.
int gainOn(const Board& board, Square square) {
    std::optional<Move> cheapest;
    for (const Move& move : board.legalMoves()) {
        if (move.to == square && capturedValue(board, move) > 0 &&
            (!cheapest.has_value() ||
             valueOf(board.pieceAt(move.from).type) < valueOf(board.pieceAt(cheapest->from).type))) {
            cheapest = move;
        }
    }
    if (!cheapest.has_value()) {
        return 0;
    }
    return std::max(0, capturedValue(board, *cheapest) - gainOn(board.afterMove(*cheapest), square));
}

/// What the other side can win after this move, less what the move won itself.
int materialOffered(const Board& before, const Move& move) {
    const Color mover = before.sideToMove();
    const Board after = before.afterMove(move);
    int offered = 0;
    for (int index = 0; index < 64; ++index) {
        const auto square = static_cast<Square>(index);
        const tempo::core::Piece& piece = after.pieceAt(square);
        const bool counts = !piece.isNone() && piece.color == mover && piece.type != PieceType::Pawn &&
            piece.type != PieceType::King;
        if (counts && after.isSquareAttacked(square, tempo::core::oppositeColor(mover))) {
            offered = std::max(offered, gainOn(after, square));
        }
    }
    return offered - capturedValue(before, move);
}

bool takesBack(const MoveToRate& played) {
    return played.boardBeforeLast != nullptr && played.lastMove.has_value() &&
        played.lastMove->to == played.move.to &&
        capturedValue(*played.boardBeforeLast, *played.lastMove) > 0 &&
        capturedValue(played.before, played.move) > 0;
}

/// The game was won with other moves too.
bool wonAnyway(const MoveToRate& played) {
    const Color mover = played.before.sideToMove();
    return share(played.positionBefore.secondForWhite.value_or(played.positionBefore.scoreForWhite), mover) >= kWon;
}

}  // namespace

double lostChances(const MoveToRate& played) {
    if (!played.positionBefore.bestLine.empty() && played.positionBefore.bestLine.front() == played.move) {
        return 0.0;  // Two searches never agree in full, but the engine would have played the same.
    }
    return chancesLost(
        played.positionBefore.scoreForWhite, played.positionAfter.scoreForWhite, played.before.sideToMove());
}

MoveRating rateMove(const MoveToRate& played) {
    if (played.before.legalMoves().size() == 1U) {
        return MoveRating::Forced;
    }
    const Color mover = played.before.sideToMove();
    const double lost = lostChances(played);
    const bool best = !played.positionBefore.bestLine.empty() && played.positionBefore.bestLine.front() == played.move;
    if (const MoveRating bad = badRating(lost); isBad(bad)) {
        return bad;
    }
    if (!best && isMateAgainst(played.positionAfter.scoreForWhite, mover) &&
        !isMateAgainst(played.positionBefore.scoreForWhite, mover)) {
        return MoveRating::Mistake;
    }
    if (tempo::pgn::isOpeningPosition(played.before.afterMove(played.move))) {
        return MoveRating::Book;
    }
    if (lost < kExcellent && !wonAnyway(played) &&
        share(played.positionAfter.scoreForWhite, mover) >= kNotWorse && isSacrifice(played.before, played.move)) {
        return MoveRating::Brilliant;
    }
    if (best) {
        const auto& second = played.positionBefore.secondForWhite;
        const bool only = second.has_value() &&
            chancesLost(played.positionBefore.scoreForWhite, *second, mover) >= kOnlyMove;
        return only && !takesBack(played) ? MoveRating::Great : MoveRating::Best;
    }
    return lost < kExcellent ? MoveRating::Excellent : MoveRating::Good;
}

MoveRating ratingFor(const SearchScore& before, const SearchScore& after, Color mover) {
    return badRating(chancesLost(before, after, mover));
}

bool isSacrifice(const Board& before, const Move& move) {
    if (materialOffered(before, move) < kSacrifice) {
        return false;
    }
    // When two pieces are attacked at once, giving up the smaller one is no choice.
    const std::vector<Move> moves = before.legalMoves();
    return std::any_of(moves.begin(), moves.end(), [&](const Move& other) {
        return other != move && materialOffered(before, other) < kSacrifice;
    });
}

bool isBad(MoveRating rating) {
    return rating == MoveRating::Inaccuracy || rating == MoveRating::Mistake || rating == MoveRating::Blunder;
}

QString ratingName(MoveRating rating) {
    switch (rating) {
    case MoveRating::Brilliant: return QStringLiteral("Brilliant");
    case MoveRating::Great: return QStringLiteral("Great");
    case MoveRating::Best: return QStringLiteral("Best");
    case MoveRating::Excellent: return QStringLiteral("Excellent");
    case MoveRating::Good: return QStringLiteral("Good");
    case MoveRating::Book: return QStringLiteral("Book");
    case MoveRating::Forced: return QStringLiteral("Forced");
    case MoveRating::Inaccuracy: return QStringLiteral("Inaccuracy");
    case MoveRating::Mistake: return QStringLiteral("Mistake");
    case MoveRating::Blunder: return QStringLiteral("Blunder");
    case MoveRating::Interesting: return QStringLiteral("Interesting");
    case MoveRating::None: break;
    }
    return {};
}

QString markName(MoveRating mark) {
    switch (mark) {
    case MoveRating::Great: return QStringLiteral("Good");
    case MoveRating::Inaccuracy: return QStringLiteral("Doubtful");
    default: return ratingName(mark);
    }
}

QString ratingMark(MoveRating rating) {
    switch (rating) {
    case MoveRating::Brilliant: return QStringLiteral("!!");
    case MoveRating::Great: return QStringLiteral("!");
    case MoveRating::Inaccuracy: return QStringLiteral("?!");
    case MoveRating::Mistake: return QStringLiteral("?");
    case MoveRating::Blunder: return QStringLiteral("??");
    case MoveRating::Interesting: return QStringLiteral("!?");
    default: return {};
    }
}

MoveRating ratingFromNag(int nag) {
    return nag >= 0 && nag < static_cast<int>(kNags.size()) ? kNags[static_cast<std::size_t>(nag)] : MoveRating::None;
}

int nagFor(MoveRating mark) {
    const auto found = std::find(kNags.begin(), kNags.end(), mark);
    return found == kNags.end() ? 0 : static_cast<int>(found - kNags.begin());
}

}  // namespace tempo::gui
