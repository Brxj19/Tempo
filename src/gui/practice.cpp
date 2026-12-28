#include "gui/practice.hpp"

#include "core/notation.hpp"
#include "gui/analysis_text.hpp"

namespace tempo::gui {
namespace {

QString pieceName(tempo::core::PieceType type) {
    using tempo::core::PieceType;
    switch (type) {
    case PieceType::Pawn: return QStringLiteral("pawn");
    case PieceType::Knight: return QStringLiteral("knight");
    case PieceType::Bishop: return QStringLiteral("bishop");
    case PieceType::Rook: return QStringLiteral("rook");
    case PieceType::Queen: return QStringLiteral("queen");
    case PieceType::King: return QStringLiteral("king");
    case PieceType::None: break;
    }
    return QStringLiteral("piece");
}

}  // namespace

Practice::Practice(const GameReview& review, tempo::core::Color side)
    : review_(review), side_(side), mistakes_(mistakes(review, side)) {}

std::vector<int> Practice::mistakes(const GameReview& review, tempo::core::Color side) {
    std::vector<int> found;
    for (int ply = 1; ply <= static_cast<int>(review.moves().size()); ++ply) {
        const MoveVerdict verdict = review.verdict(ply);
        if (review.boards()[static_cast<std::size_t>(ply - 1)].sideToMove() == side &&
            (verdict == MoveVerdict::Mistake || verdict == MoveVerdict::Blunder) &&
            !review.position(ply - 1)->bestLine.empty()) {
            found.push_back(ply);
        }
    }
    return found;
}

tempo::core::Color Practice::side() const {
    return side_;
}

Practice::Step Practice::step() const {
    return step_;
}

int Practice::ply() const {
    return mistakes_[index_] - 1;
}

tempo::core::Move Practice::badMove() const {
    return review_.moves()[static_cast<std::size_t>(ply())];
}

tempo::core::Move Practice::bestMove() const {
    return review_.position(ply())->bestLine.front();
}

tempo::core::Board Practice::board() const {
    const tempo::core::Board& before = review_.boards()[static_cast<std::size_t>(ply())];
    return tried_.has_value() ? before.afterMove(*tried_) : before;
}

std::optional<tempo::core::Move> Practice::triedMove() const {
    return tried_;
}

bool Practice::hasNext() const {
    return index_ + 1 < mistakes_.size();
}

void Practice::tryMove(const tempo::core::Move& move) {
    if (step_ != Step::Asking) {
        return;
    }
    if (move == badMove()) {
        remark_ = QStringLiteral("%1 is the move from the game. Try another one.").arg(san(move));
        return;
    }
    tried_ = move;
    if (move == bestMove()) {
        step_ = Step::Solved;
        ++solved_;
        remark_ = QStringLiteral("Correct! %1 is the best move.").arg(san(move));
    } else {
        step_ = Step::Checking;
    }
}

void Practice::judge(const tempo::engine::SearchScore& scoreForWhite) {
    if (step_ != Step::Checking) {
        return;
    }
    const MoveVerdict verdict = verdictFor(review_.position(ply())->scoreForWhite, scoreForWhite, side_);
    if (verdict == MoveVerdict::Fine) {
        step_ = Step::Solved;
        ++solved_;
        remark_ = QStringLiteral("Good! %1 works well too. The engine likes %2 best.").arg(san(*tried_), san(bestMove()));
    } else {
        step_ = Step::Asking;
        remark_ = QStringLiteral("%1 is not good enough. Try again.").arg(san(*tried_));
        tried_.reset();
    }
}

void Practice::giveHint() {
    if (step_ == Step::Asking) {
        const tempo::core::Square from = bestMove().from;
        remark_ = QStringLiteral("Hint: look at the %1 on %2.")
            .arg(pieceName(board().pieceAt(from).type), QString::fromStdString(tempo::core::squareToString(from)));
    }
}

void Practice::showAnswer() {
    if (step_ == Step::Asking) {
        step_ = Step::AnswerShown;
        remark_ = QStringLiteral("%1 was best.\n%2").arg(san(bestMove()), review_.betterLine(ply() + 1));
    }
}

void Practice::next() {
    if (hasNext() && step_ != Step::Checking) {
        ++index_;
        step_ = Step::Asking;
        tried_.reset();
        remark_.clear();
    }
}

QString Practice::title() const {
    return QStringLiteral("Mistake %1 of %2").arg(index_ + 1).arg(mistakes_.size());
}

QString Practice::text() const {
    switch (step_) {
    case Step::Asking: return remark_.isEmpty() ? question() : question() + QStringLiteral("\n\n") + remark_;
    case Step::Checking: return QStringLiteral("Checking %1...").arg(san(*tried_));
    case Step::Solved:
    case Step::AnswerShown: break;
    }
    return hasNext() ? remark_
                     : remark_ + QStringLiteral("\n\nThat was the last one. You solved %1 of %2.")
                           .arg(solved_).arg(mistakes_.size());
}

QString Practice::san(const tempo::core::Move& move) const {
    return QString::fromStdString(
        tempo::core::moveToSan(move, review_.boards()[static_cast<std::size_t>(ply())]));
}

QString Practice::question() const {
    const QString side = side_ == tempo::core::Color::White ? QStringLiteral("White") : QStringLiteral("Black");
    return QStringLiteral("%1 played %2. Find a better move for %1 on the board.")
        .arg(side, numberedLine(review_.boards()[static_cast<std::size_t>(ply())], {badMove()}, 1));
}

}  // namespace tempo::gui
