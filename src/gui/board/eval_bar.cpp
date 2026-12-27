#include "gui/board/eval_bar.hpp"

#include <cmath>

#include <QPainter>
#include <QPainterPath>

#include "gui/style_manager.hpp"

namespace tempo::gui {

tempo::engine::SearchScore whiteScore(
    const tempo::engine::SearchScore& score,
    tempo::core::Color sideToMove) {
    tempo::engine::SearchScore result = score;
    if (sideToMove == tempo::core::Color::Black) {
        result.value = -result.value;
    }
    return result;
}

double whiteShare(const tempo::engine::SearchScore& scoreForWhite) {
    if (scoreForWhite.kind == tempo::engine::SearchScoreKind::Mate) {
        return scoreForWhite.value > 0 ? 1.0 : 0.0;
    }
    // One pawn matters much near equality and little when a side is already winning.
    return 1.0 / (1.0 + std::exp(-0.0037 * scoreForWhite.value));
}

EvalBar::EvalBar(QWidget* parent) : QWidget(parent) {
    setAccessibleName(QStringLiteral("Evaluation bar"));
}

void EvalBar::setScore(const tempo::engine::SearchScore& scoreForWhite) {
    share_ = whiteShare(scoreForWhite);
    update();
}

void EvalBar::clearScore() {
    share_ = 0.5;
    update();
}

void EvalBar::setFlipped(bool flipped) {
    flipped_ = flipped;
    update();
}

double EvalBar::share() const {
    return share_;
}

void EvalBar::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath outline;
    outline.addRoundedRect(QRectF(rect()), 3, 3);
    painter.setClipPath(outline);

    const double whiteHeight = height() * share_;
    const QColor white(QStringLiteral("#f4f2ee"));
    const QColor black(QStringLiteral("#403d39"));
    painter.fillRect(rect(), black);
    painter.fillRect(
        QRectF(0, flipped_ ? 0.0 : height() - whiteHeight, width(), whiteHeight),
        white);
    painter.fillRect(QRectF(0, height() / 2.0 - 1, width(), 2), currentStyleTokens().accent);
}

}  // namespace tempo::gui
