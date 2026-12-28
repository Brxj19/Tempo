#include "gui/panels/opening_label.hpp"

#include <QEvent>
#include <QFontMetrics>
#include <QPainter>

#include "gui/rating_icon.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kLineGap = 3;
constexpr int kCodeGap = 10;
constexpr int kBadgePadding = 3;

}  // namespace

OpeningLabel::OpeningLabel(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("opening_label"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setOpening(std::nullopt);
}

void OpeningLabel::setOpening(const std::optional<tempo::pgn::OpeningName>& opening) {
    if (!opening.has_value()) {
        eco_.clear();
        family_.clear();
        variation_ = QStringLiteral("No opening yet");
        setToolTip({});
        setAccessibleName(variation_);
        update();
        return;
    }
    const QString name = QString::fromUtf8(opening->name.data(), static_cast<qsizetype>(opening->name.size()));
    eco_ = QString::fromUtf8(opening->eco.data(), static_cast<qsizetype>(opening->eco.size()));
    family_ = name.section(QStringLiteral(": "), 0, 0);
    variation_ = name.section(QStringLiteral(": "), 1);
    const QString all = eco_ + ' ' + name;
    setToolTip(all);
    setAccessibleName(QStringLiteral("Opening: ") + all);
    update();
}

void OpeningLabel::setTwoLines(bool twoLines) {
    twoLines_ = twoLines;
    updateGeometry();
    update();
}

QSize OpeningLabel::sizeHint() const {
    const int first = QFontMetrics(familyFont()).height() + 2 * kBadgePadding;
    return {200, twoLines_ ? first + kLineGap + fontMetrics().height() : first};
}

QSize OpeningLabel::minimumSizeHint() const {
    return {0, sizeHint().height()};
}

QFont OpeningLabel::familyFont() const {
    QFont bold = font();
    bold.setBold(true);
    bold.setPointSizeF(bold.pointSizeF() * 1.12);
    return bold;
}

void OpeningLabel::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto drawLine = [&](const QRect& area, const QString& text) {
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter,
            painter.fontMetrics().elidedText(text, Qt::ElideRight, area.width()));
    };
    const int height = QFontMetrics(familyFont()).height() + 2 * kBadgePadding;
    if (family_.isEmpty()) {
        painter.setPen(tokens.textMuted);
        drawLine(QRect(0, 0, width(), height), variation_);
        return;
    }
    QFont badgeFont = font();
    badgeFont.setBold(true);
    painter.setFont(badgeFont);
    const QRect badge(0, 0, painter.fontMetrics().horizontalAdvance(eco_) + 14, height);
    painter.setPen(Qt::NoPen);
    painter.setBrush(ratingColor(MoveRating::Book));
    painter.drawRoundedRect(badge, tokens.radiusSmall + 1, tokens.radiusSmall + 1);
    painter.setPen(Qt::white);
    painter.drawText(badge, Qt::AlignCenter, eco_);

    painter.setFont(familyFont());
    painter.setPen(tokens.textPrimary);
    const QRect name(badge.right() + 1 + kCodeGap, 0, width() - badge.width() - kCodeGap, height);
    drawLine(name, twoLines_ || variation_.isEmpty() ? family_ : family_ + QStringLiteral(": ") + variation_);
    if (twoLines_) {
        painter.setFont(font());
        painter.setPen(tokens.textSecondary);
        drawLine(QRect(0, height + kLineGap, width(), fontMetrics().height()), variation_);
    }
}

void OpeningLabel::changeEvent(QEvent* event) {
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateGeometry();
    }
    QWidget::changeEvent(event);
}

}  // namespace tempo::gui
