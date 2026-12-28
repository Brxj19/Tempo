#include "gui/toggle_switch.hpp"

#include <QPainter>

#include "gui/style_manager.hpp"

namespace tempo::gui {

ToggleSwitch::ToggleSwitch(QWidget* parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize ToggleSwitch::sizeHint() const {
    return QSize(42, 24);
}

void ToggleSwitch::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF track = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
    painter.setPen(QPen(hasFocus() ? tokens.accent : isChecked() ? tokens.positive : tokens.textMuted, 1.5));
    painter.setBrush(isChecked() ? tokens.positive : tokens.surfaceRaised);
    painter.drawRoundedRect(track, track.height() / 2, track.height() / 2);

    const double side = track.height() - 6;
    const double left = isChecked() ? track.right() - 3 - side : track.left() + 3;
    painter.setPen(Qt::NoPen);
    painter.setBrush(isChecked() ? QColor(Qt::white) : tokens.textSecondary);
    painter.drawEllipse(QRectF(left, track.top() + 3, side, side));
}

}  // namespace tempo::gui
