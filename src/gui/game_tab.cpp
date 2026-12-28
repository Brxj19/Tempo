#include "gui/game_tab.hpp"

#include "core/variant.hpp"

namespace tempo::gui {

using tempo::core::Color;
using tempo::match::GameOutcome;
using tempo::match::PlayerKind;

void GameTab::syncTree() {
    tree.setGame(request.startPosition.board, state.snapshot.moves);
    node = tree.existing(node);
}

void GameTab::setEvaluation(int evaluated, const ReviewedPosition& position) {
    Evaluation& evaluation = evaluations[evaluated];
    evaluation.zobrist = tree.node(evaluated).board.zobrist();
    evaluation.position = position;
    const auto rate = [&](int rated) {
        const int before = tree.node(rated).parent;
        const auto known = evaluations.find(rated);
        const ReviewedPosition* first = before < 0 ? nullptr : evaluationAt(before);
        const ReviewedPosition* second = evaluationAt(rated);
        if (known == evaluations.end() || first == nullptr || second == nullptr) {
            return;
        }
        MoveToRate played{tree.node(before).board, tree.node(rated).move, *first, *second, nullptr, std::nullopt};
        if (const int earlier = tree.node(before).parent; earlier >= 0) {
            played.boardBeforeLast = &tree.node(earlier).board;
            played.lastMove = tree.node(before).move;
        }
        known->second.rating = rateMove(played);
    };
    rate(evaluated);
    for (const int child : tree.node(evaluated).children) {
        rate(child);
    }
}

const ReviewedPosition* GameTab::evaluationAt(int evaluated) const {
    if (tree.inGame(evaluated)) {
        if (const auto& position = review.position(tree.node(evaluated).ply); position.has_value()) {
            return &*position;
        }
    }
    const auto found = evaluations.find(evaluated);
    // The numbers of the positions start again with another start position.
    return found == evaluations.end() || found->second.zobrist != tree.node(evaluated).board.zobrist()
        ? nullptr : &found->second.position;
}

MoveRating GameTab::ratingAt(int rated) const {
    if (tree.inGame(rated)) {
        if (const MoveRating rating = review.rating(tree.node(rated).ply); rating != MoveRating::None) {
            return rating;
        }
    }
    const auto found = evaluations.find(rated);
    return found == evaluations.end() || evaluationAt(rated) == nullptr ? MoveRating::None : found->second.rating;
}

MoveRating GameTab::shownRatingAt(int rated) const {
    for (const int nag : tree.node(rated).nags) {
        if (const MoveRating mark = ratingFromNag(nag); mark != MoveRating::None) {
            return mark;
        }
    }
    return ratingAt(rated);
}

std::map<int, MoveRating> GameTab::ratings() const {
    std::map<int, MoveRating> found;
    for (const auto& [rated, evaluation] : evaluations) {
        if (tree.existing(rated) == rated) {
            found[rated] = ratingAt(rated);
        }
    }
    return found;
}

ReviewProgress GameTab::reviewProgress() const {
    return {reviewRunning, review.checkedPositions() + variationsReviewed,
        static_cast<int>(review.moves().size()) + 1 + variationsToReview};
}

bool GameTab::atGameEnd() const {
    return node == tree.lastGameNode();
}

bool GameTab::isRecord() const {
    return managed || (importedGame.has_value() && !state.snapshot.moves.empty());
}

bool GameTab::isRunning() const {
    return managed && state.snapshot.result.outcome == GameOutcome::Ongoing;
}

std::optional<Color> GameTab::humanSide() const {
    const bool whiteHuman = request.white.kind == PlayerKind::Human;
    if (whiteHuman == (request.black.kind == PlayerKind::Human)) {
        return std::nullopt;
    }
    return whiteHuman ? Color::White : Color::Black;
}

bool GameTab::isHotseat() const {
    return request.white.kind == PlayerKind::Human && request.black.kind == PlayerKind::Human;
}

bool GameTab::isYourTurn() const {
    return isRunning() && humanSide().has_value() && state.interactive;
}

bool GameTab::isUntouched() const {
    return !managed && state.snapshot.moves.empty() && drawings.empty() && !importedGame.has_value() &&
        request.startPosition.board.zobrist() == tempo::core::standardRules().initialBoard().zobrist();
}

QString GameTab::title() const {
    const QString white = QString::fromStdString(request.white.name.empty() ? "White" : request.white.name);
    const QString black = QString::fromStdString(request.black.name.empty() ? "Black" : request.black.name);
    QString text;
    if (const std::optional<Color> human = humanSide()) {
        text = QStringLiteral("vs %1").arg(*human == Color::White ? black : white);
    } else if (!managed && !importedGame.has_value() && request.white.kind == PlayerKind::Human) {
        return QStringLiteral("Free board");
    } else {
        text = QStringLiteral("%1 \u2013 %2").arg(white, black);
    }
    switch (state.snapshot.result.outcome) {
    case GameOutcome::WhiteWin:
        return text + QStringLiteral("  1\u20130");
    case GameOutcome::BlackWin:
        return text + QStringLiteral("  0\u20131");
    case GameOutcome::Draw:
        return text + (state.snapshot.result.termination == tempo::match::GameTermination::Stopped
            ? QStringLiteral("  stopped") : QStringLiteral("  \u00bd\u2013\u00bd"));
    default:
        return text;
    }
}

}  // namespace tempo::gui
