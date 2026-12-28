#include "gui/panels/opening_label.hpp"

#include <QEvent>
#include <QFontMetrics>
#include <QPainter>

#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kLineGap = 2;
constexpr int kCodeGap = 8;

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

QSize OpeningLabel::sizeHint() const {
    return {200, QFontMetrics(familyFont()).height() + kLineGap + fontMetrics().height()};
}

QSize OpeningLabel::minimumSizeHint() const {
    return {0, sizeHint().height()};
}

QFont OpeningLabel::familyFont() const {
    QFont bold = font();
    bold.setBold(true);
    return bold;
}

void OpeningLabel::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    const auto drawLine = [&](const QRect& area, const QString& text) {
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter,
            painter.fontMetrics().elidedText(text, Qt::ElideRight, area.width()));
    };
    QRect line(0, 0, width(), QFontMetrics(familyFont()).height());
    painter.setPen(tokens.textSecondary);
    painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, eco_);
    const int nameLeft = eco_.isEmpty() ? 0 : fontMetrics().horizontalAdvance(eco_) + kCodeGap;
    painter.setFont(familyFont());
    painter.setPen(tokens.textPrimary);
    drawLine(line.adjusted(nameLeft, 0, 0, 0), family_);

    const int secondLine = family_.isEmpty() ? 0 : line.bottom() + 1 + kLineGap;
    line = QRect(nameLeft, secondLine, width() - nameLeft, fontMetrics().height());
    painter.setFont(font());
    painter.setPen(tokens.textSecondary);
    drawLine(line, variation_);
}

void OpeningLabel::changeEvent(QEvent* event) {
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateGeometry();
    }
    QWidget::changeEvent(event);
}

}  // namespace tempo::gui
