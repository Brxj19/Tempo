#include "gui/rating_icon.hpp"

#include <cmath>

#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr double kPi = 3.14159265358979323846;

/// All signs are drawn on a field from -1 to 1.
QPainterPath starPath() {
    QPolygonF star;
    for (int point = 0; point < 10; ++point) {
        const double angle = kPi * point / 5.0 - kPi / 2.0;
        const double reach = point % 2 == 0 ? 0.68 : 0.29;
        star.push_back({reach * std::cos(angle), reach * std::sin(angle) + 0.03});
    }
    QPainterPath path;
    path.addPolygon(star);
    path.closeSubpath();
    return path;
}

QPainterPath bookPath() {
    QPainterPath path;
    for (const double side : {-1.0, 1.0}) {
        path.moveTo(0.05 * side, -0.30);
        path.quadTo(0.28 * side, -0.50, 0.60 * side, -0.42);
        path.lineTo(0.60 * side, 0.36);
        path.quadTo(0.28 * side, 0.28, 0.05 * side, 0.48);
        path.closeSubpath();
    }
    return path;
}

QPainterPath checkPath(double shift) {
    QPainterPath path;
    path.moveTo(-0.42 + shift, 0.04);
    path.lineTo(-0.12 + shift, 0.34);
    path.lineTo(0.44 + shift, -0.34);
    return path;
}

QPainterPath signPath(const QString& sign) {
    QFont font(QStringLiteral("sans-serif"));
    font.setPixelSize(100);
    font.setWeight(QFont::Black);
    QPainterPath path;
    path.addText(0, 0, font, sign);
    const QRectF box = path.boundingRect();
    const double scale = 1.05 / box.height();
    QTransform transform;
    transform.scale(scale * (sign.size() > 1 ? 0.92 : 1.0), scale * (sign.size() > 1 ? 0.92 : 1.0));
    transform.translate(-box.center().x(), -box.center().y());
    return transform.map(path);
}

}  // namespace

QColor ratingColor(MoveRating rating) {
    switch (rating) {
    case MoveRating::Brilliant: return QColor(QStringLiteral("#1fb3a0"));
    case MoveRating::Great: return QColor(QStringLiteral("#4a8fd8"));
    case MoveRating::Best: return QColor(QStringLiteral("#5fa648"));
    case MoveRating::Excellent: return QColor(QStringLiteral("#86b553"));
    case MoveRating::Good: return QColor(QStringLiteral("#8fa287"));
    case MoveRating::Book: return QColor(QStringLiteral("#ad8566"));
    case MoveRating::Forced: return QColor(QStringLiteral("#8b8680"));
    case MoveRating::Inaccuracy: return QColor(QStringLiteral("#dfae35"));
    case MoveRating::Mistake: return QColor(QStringLiteral("#e58a35"));
    case MoveRating::Blunder: return QColor(QStringLiteral("#d9534f"));
    case MoveRating::Interesting: return QColor(QStringLiteral("#9a7bd0"));
    case MoveRating::None: break;
    }
    return {};
}

QColor ratingTextColor(MoveRating rating) {
    const QColor color = ratingColor(rating);
    const bool light = currentStyleTokens().surface.lightness() > 128;
    return light && color.isValid() ? color.darker(rating == MoveRating::Inaccuracy ? 150 : 128) : color;
}

void drawRatingIcon(QPainter& painter, const QRectF& area, MoveRating rating) {
    if (rating == MoveRating::None) {
        return;
    }
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(ratingColor(rating));
    painter.drawEllipse(area);
    painter.translate(area.center());
    painter.scale(area.width() / 2.0, area.height() / 2.0);
    painter.setBrush(Qt::white);
    const QPen line(Qt::white, 0.24, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    switch (rating) {
    case MoveRating::Best:
        painter.drawPath(starPath());
        break;
    case MoveRating::Book:
        painter.drawPath(bookPath());
        break;
    case MoveRating::Good:
        painter.strokePath(checkPath(0.0), line);
        break;
    case MoveRating::Excellent:
        painter.setClipRect(QRectF(-1, -1, 2, 2));
        painter.strokePath(checkPath(-0.22), line);
        painter.strokePath(checkPath(0.24), line);
        break;
    case MoveRating::Forced:
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Qt::white, 0.22, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        painter.drawRect(QRectF(-0.34, -0.34, 0.68, 0.68));
        break;
    default:
        painter.drawPath(signPath(ratingMark(rating)));
        break;
    }
    painter.restore();
}

QPixmap ratingPixmap(MoveRating rating, int side, double devicePixelRatio) {
    QPixmap pixmap(qRound(side * devicePixelRatio), qRound(side * devicePixelRatio));
    pixmap.setDevicePixelRatio(devicePixelRatio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    drawRatingIcon(painter, QRectF(0, 0, side, side), rating);
    return pixmap;
}

}  // namespace tempo::gui
