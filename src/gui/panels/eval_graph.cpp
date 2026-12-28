#include "gui/panels/eval_graph.hpp"

#include <algorithm>

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "gui/board/eval_bar.hpp"
#include "gui/rating_icon.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr double kDotRadius = 4.5;

}  // namespace

EvalGraph::EvalGraph(QWidget* parent) : QWidget(parent) {
    setAccessibleName(QStringLiteral("Evaluation graph"));
    setToolTip(QStringLiteral("The score through the game. Click to go to a move."));
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize EvalGraph::sizeHint() const {
    return QSize(240, 76);
}

void EvalGraph::setReview(const GameReview& review) {
    review_ = review;
    update();
}

void EvalGraph::setCurrentPly(int ply) {
    currentPly_ = ply;
    update();
}

double EvalGraph::xOf(int ply) const {
    const double last = std::max<double>(1.0, static_cast<double>(review_.moves().size()));
    return kDotRadius + (width() - 2 * kDotRadius) * ply / last;
}

void EvalGraph::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath outline;
    outline.addRoundedRect(QRectF(rect()), tokens.radiusSmall, tokens.radiusSmall);
    painter.setClipPath(outline);
    painter.fillRect(rect(), QColor(QStringLiteral("#403d39")));

    QPolygonF curve;
    std::vector<std::pair<QPointF, MoveRating>> dots;
    for (int ply = 0; ply <= static_cast<int>(review_.moves().size()); ++ply) {
        const auto& position = review_.position(ply);
        if (!position.has_value()) {
            continue;
        }
        const QPointF point(xOf(ply), height() * (1.0 - whiteShare(position->scoreForWhite)));
        curve.push_back(point);
        const MoveRating rating = review_.rating(ply);
        if (isBad(rating) || rating == MoveRating::Brilliant || rating == MoveRating::Great) {
            dots.push_back({point, rating});
        }
    }
    if (!curve.isEmpty()) {
        QPolygonF area = curve;
        area.push_front(QPointF(curve.front().x(), height()));
        area.push_back(QPointF(curve.back().x(), height()));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(QStringLiteral("#d8d5cf")));
        painter.drawPolygon(area);
    }
    painter.setPen(QPen(tokens.textMuted, 1));
    painter.drawLine(QPointF(0, height() / 2.0), QPointF(width(), height() / 2.0));
    painter.setPen(QPen(tokens.accent, 2));
    painter.drawLine(QPointF(xOf(currentPly_), 0), QPointF(xOf(currentPly_), height()));
    for (const auto& [point, rating] : dots) {
        painter.setPen(QPen(QColor(QStringLiteral("#403d39")), 1));
        painter.setBrush(ratingColor(rating));
        const double y = std::clamp(point.y(), kDotRadius + 1, height() - kDotRadius - 1);
        painter.drawEllipse(QPointF(point.x(), y), kDotRadius, kDotRadius);
    }
}

void EvalGraph::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        selectAt(event->position().x());
    }
}

void EvalGraph::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::LeftButton) != 0) {
        selectAt(event->position().x());
    }
}

void EvalGraph::selectAt(double x) {
    const int last = static_cast<int>(review_.moves().size());
    const double share = (x - kDotRadius) / std::max(1.0, width() - 2 * kDotRadius);
    const int ply = std::clamp(qRound(share * last), 0, last);
    if (ply != currentPly_) {
        emit plySelected(ply);
    }
}

}  // namespace tempo::gui
