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
    const double size = std::abs(scoreForWhite.value) / 100.0;
    text_ = scoreForWhite.kind == tempo::engine::SearchScoreKind::Mate
        ? QStringLiteral("M%1").arg(std::abs(scoreForWhite.value))
        : QString::number(size, 'f', size < 9.95 ? 1 : 0);
    update();
}

void EvalBar::setResult(const std::optional<tempo::core::Color>& winner) {
    share_ = !winner.has_value() ? 0.5 : *winner == tempo::core::Color::White ? 1.0 : 0.0;
    text_ = !winner.has_value() ? QStringLiteral("\u00bd")
        : *winner == tempo::core::Color::White ? QStringLiteral("1-0") : QStringLiteral("0-1");
    update();
}

void EvalBar::clearScore() {
    share_ = 0.5;
    text_.clear();
    update();
}

void EvalBar::setFlipped(bool flipped) {
    flipped_ = flipped;
    update();
}

QString EvalBar::text() const {
    return text_;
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
    QColor middle = currentStyleTokens().accent;
    middle.setAlpha(150);
    painter.fillRect(QRectF(0, height() / 2.0 - 1, width(), 2), middle);
    if (!text_.isEmpty()) {
        const bool whiteBetter = share_ >= 0.5;
        QFont small = font();
        small.setPixelSize(text_.size() > 3 ? 8 : 10);
        small.setBold(true);
        painter.setFont(small);
        painter.setPen(whiteBetter ? black : white);
        painter.drawText(rect().adjusted(-2, 3, 2, -3),
            Qt::AlignHCenter | (whiteBetter == flipped_ ? Qt::AlignTop : Qt::AlignBottom), text_);
    }
}

}  // namespace tempo::gui
