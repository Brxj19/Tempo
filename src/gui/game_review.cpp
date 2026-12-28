#include "gui/game_review.hpp"

#include <algorithm>
#include <cmath>

#include "core/notation.hpp"
#include "gui/analysis_text.hpp"
#include "gui/board/eval_bar.hpp"

namespace tempo::gui {
namespace {

constexpr double kInaccuracy = 0.05;
constexpr double kMistake = 0.10;
constexpr double kBlunder = 0.15;
constexpr std::size_t kBetterLineMoves = 8;

QString verdictName(MoveVerdict verdict) {
    switch (verdict) {
    case MoveVerdict::Inaccuracy: return QStringLiteral("Inaccuracy");
    case MoveVerdict::Mistake: return QStringLiteral("Mistake");
    case MoveVerdict::Blunder: return QStringLiteral("Blunder");
    case MoveVerdict::Fine: break;
    }
    return {};
}

double chancesLost(
    const tempo::engine::SearchScore& before,
    const tempo::engine::SearchScore& after,
    tempo::core::Color mover) {
    const double change = whiteShare(after) - whiteShare(before);
    return std::max(0.0, mover == tempo::core::Color::White ? -change : change);
}

MoveVerdict verdictForLoss(double lost) {
    return lost >= kBlunder ? MoveVerdict::Blunder
        : lost >= kMistake  ? MoveVerdict::Mistake
        : lost >= kInaccuracy ? MoveVerdict::Inaccuracy
                              : MoveVerdict::Fine;
}

/// 100 for a move that gives nothing away, falling fast after that. The curve is the one that Lichess
/// publishes at lichess.org/page/accuracy.
double moveAccuracy(double lostChances) {
    return std::clamp(103.1668 * std::exp(-4.354 * lostChances) - 3.1669, 0.0, 100.0);
}

}  // namespace

GameReview::GameReview(const tempo::core::Board& start, const std::vector<tempo::core::Move>& moves)
    : boards_{start}, moves_(moves), positions_(moves.size() + 1) {
    boards_.reserve(moves.size() + 1);
    for (const tempo::core::Move& move : moves) {
        boards_.push_back(boards_.back().afterMove(move));
    }
}

void GameReview::setPosition(int ply, const ReviewedPosition& position) {
    positions_.at(static_cast<std::size_t>(ply)) = position;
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

std::optional<double> GameReview::lostChances(int ply) const {
    const auto& before = position(ply - 1);
    const auto& after = position(ply);
    if (ply < 1 || !before.has_value() || !after.has_value()) {
        return std::nullopt;
    }
    if (!before->bestLine.empty() && before->bestLine.front() == moves_[static_cast<std::size_t>(ply - 1)]) {
        return 0.0;  // Two searches never agree in full, but the engine would have played the same.
    }
    return chancesLost(
        before->scoreForWhite, after->scoreForWhite, boards_[static_cast<std::size_t>(ply - 1)].sideToMove());
}

MoveVerdict GameReview::verdict(int ply) const {
    return verdictForLoss(lostChances(ply).value_or(0.0));
}

QString GameReview::note(int ply) const {
    const MoveVerdict found = verdict(ply);
    if (found == MoveVerdict::Fine) {
        return {};
    }
    const auto& before = position(ply - 1);
    if (before->bestLine.empty()) {
        return verdictName(found) + '.';
    }
    return QStringLiteral("%1. %2 was best.")
        .arg(verdictName(found), QString::fromStdString(tempo::core::moveToSan(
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
        const auto lost = lostChances(ply);
        if (boards_[static_cast<std::size_t>(ply - 1)].sideToMove() != color || !lost.has_value()) {
            continue;
        }
        const MoveVerdict found = verdict(ply);
        review.inaccuracies += found == MoveVerdict::Inaccuracy ? 1 : 0;
        review.mistakes += found == MoveVerdict::Mistake ? 1 : 0;
        review.blunders += found == MoveVerdict::Blunder ? 1 : 0;
        const double accuracy = moveAccuracy(*lost);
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

MoveVerdict verdictFor(
    const tempo::engine::SearchScore& before,
    const tempo::engine::SearchScore& after,
    tempo::core::Color mover) {
    return verdictForLoss(chancesLost(before, after, mover));
}

QString verdictMark(MoveVerdict verdict) {
    switch (verdict) {
    case MoveVerdict::Inaccuracy: return QStringLiteral("?!");
    case MoveVerdict::Mistake: return QStringLiteral("?");
    case MoveVerdict::Blunder: return QStringLiteral("??");
    case MoveVerdict::Fine: break;
    }
    return {};
}

}  // namespace tempo::gui
