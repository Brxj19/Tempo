#include "gui/game_review.hpp"

#include <algorithm>
#include <cmath>

#include "core/notation.hpp"
#include "gui/analysis_text.hpp"

namespace tempo::gui {
namespace {

constexpr std::size_t kBetterLineMoves = 8;

/// 100 for a move that gives nothing away, falling fast after that. The curve is the one that Lichess
/// publishes at lichess.org/page/accuracy.
double moveAccuracy(double lostChances) {
    return std::clamp(103.1668 * std::exp(-4.354 * lostChances) - 3.1669, 0.0, 100.0);
}

}  // namespace

GameReview::GameReview(const tempo::core::Board& start, const std::vector<tempo::core::Move>& moves)
    : boards_{start}, moves_(moves), positions_(moves.size() + 1), ratings_(moves.size() + 1) {
    boards_.reserve(moves.size() + 1);
    for (const tempo::core::Move& move : moves) {
        boards_.push_back(boards_.back().afterMove(move));
    }
}

void GameReview::setPosition(int ply, const ReviewedPosition& position) {
    positions_.at(static_cast<std::size_t>(ply)) = position;
    rate(ply);
    rate(ply + 1);
}

const std::vector<tempo::core::Board>& GameReview::boards() const {
    return boards_;
}

const std::vector<tempo::core::Move>& GameReview::moves() const {
    return moves_;
}

const std::optional<ReviewedPosition>& GameReview::position(int ply) const {
    static const std::optional<ReviewedPosition> none;
    return ply >= 0 && ply < static_cast<int>(positions_.size()) ? positions_[static_cast<std::size_t>(ply)] : none;
}

bool GameReview::isEmpty() const {
    return positions_.empty();
}

int GameReview::checkedPositions() const {
    return static_cast<int>(std::count_if(
        positions_.begin(), positions_.end(), [](const auto& position) { return position.has_value(); }));
}

bool GameReview::isComplete() const {
    return !isEmpty() && checkedPositions() == static_cast<int>(positions_.size());
}

std::optional<MoveToRate> GameReview::played(int ply) const {
    const auto& before = position(ply - 1);
    const auto& after = position(ply);
    if (ply < 1 || !before.has_value() || !after.has_value()) {
        return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(ply);
    MoveToRate move{boards_[index - 1U], moves_[index - 1U], *before, *after, nullptr, std::nullopt};
    if (ply > 1) {
        move.boardBeforeLast = &boards_[index - 2U];
        move.lastMove = moves_[index - 2U];
    }
    return move;
}

void GameReview::rate(int ply) {
    if (const auto move = played(ply)) {
        ratings_[static_cast<std::size_t>(ply)] = rateMove(*move);
    }
}

MoveRating GameReview::rating(int ply) const {
    return ply >= 0 && ply < static_cast<int>(ratings_.size()) ? ratings_[static_cast<std::size_t>(ply)] : MoveRating::None;
}

QString GameReview::note(int ply) const {
    const MoveRating found = rating(ply);
    if (!isBad(found)) {
        return {};
    }
    const auto& before = position(ply - 1);
    if (before->bestLine.empty()) {
        return ratingName(found) + '.';
    }
    return QStringLiteral("%1. %2 was best.")
        .arg(ratingName(found), QString::fromStdString(tempo::core::moveToSan(
            before->bestLine.front(), boards_[static_cast<std::size_t>(ply - 1)])));
}

QString GameReview::betterLine(int ply) const {
    const auto& before = position(ply - 1);
    return before.has_value()
        ? numberedLine(boards_[static_cast<std::size_t>(ply - 1)], before->bestLine, kBetterLineMoves)
        : QString();
}

PlayerReview GameReview::player(tempo::core::Color color) const {
    PlayerReview review;
    double sum = 0.0;
    double inverse = 0.0;
    int count = 0;
    for (int ply = 1; ply < static_cast<int>(boards_.size()); ++ply) {
        const auto move = played(ply);
        if (boards_[static_cast<std::size_t>(ply - 1)].sideToMove() != color || !move.has_value()) {
            continue;
        }
        ++review.counts[static_cast<std::size_t>(rating(ply))];
        if (rating(ply) == MoveRating::Forced) {
            continue;
        }
        const double accuracy = moveAccuracy(lostChances(*move));
        sum += accuracy;
        inverse += 1.0 / std::max(accuracy, 1.0);
        ++count;
    }
    if (count > 0) {
        // The harmonic mean lets one terrible move count for more than it would in a plain average.
        review.accuracy = (sum / count + count / inverse) / 2.0;
    }
    return review;
}

}  // namespace tempo::gui
