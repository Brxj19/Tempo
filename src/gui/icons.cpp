#include "gui/icons.hpp"

#include <QPainter>
#include <QPixmap>

#include <QtSvg/QSvgRenderer>

namespace tempo::gui {
namespace {

constexpr int kIconSide = 20;

/// The drawings are lines on a 24 by 24 field.
QByteArray drawing(UiIcon icon) {
    switch (icon) {
    case UiIcon::NewGame:
        return "<path d='M12 5v14M5 12h14'/>";
    case UiIcon::Tournament:
        return "<path d='M7 4h10v5a5 5 0 0 1-10 0zM7 6H4v1a3 3 0 0 0 3 3M17 6h3v1a3 3 0 0 1-3 3M12 14v4M8 20h8'/>";
    case UiIcon::Engine:
        return "<rect x='6' y='6' width='12' height='12' rx='2'/><rect x='10' y='10' width='4' height='4'/>"
               "<path d='M9 3v3M15 3v3M9 18v3M15 18v3M3 9h3M3 15h3M18 9h3M18 15h3'/>";
    case UiIcon::Analyse:
        return "<circle cx='11' cy='11' r='6.5'/><path d='M16 16l5 5'/>";
    case UiIcon::Stop:
        return "<rect x='6' y='6' width='12' height='12' rx='2'/>";
    case UiIcon::Resign:
        return "<path d='M6 21V4M6 4h12l-3 4.5 3 4.5H6'/>";
    case UiIcon::Flip:
        return "<path d='M8 20V5M4 9l4-4 4 4M16 4v15M12 15l4 4 4-4'/>";
    case UiIcon::Preferences:
        return "<path d='M4 7h9M19 7h1M4 17h1M11 17h9'/><circle cx='16' cy='7' r='2.6'/><circle cx='8' cy='17' r='2.6'/>";
    case UiIcon::First:
        return "<path d='M6 5v14M18 5l-8 7 8 7'/>";
    case UiIcon::Previous:
        return "<path d='M15 5l-8 7 8 7'/>";
    case UiIcon::Next:
        return "<path d='M9 5l8 7-8 7'/>";
    case UiIcon::Last:
        return "<path d='M18 5v14M6 5l8 7-8 7'/>";
    case UiIcon::Database:
        return "<ellipse cx='12' cy='6' rx='7.5' ry='2.8'/>"
               "<path d='M4.5 6v12c0 1.5 3.4 2.8 7.5 2.8s7.5-1.3 7.5-2.8V6M4.5 12c0 1.5 3.4 2.8 7.5 2.8s7.5-1.3 7.5-2.8'/>";
    }
    return {};
}

QPixmap render(UiIcon icon, const QColor& color, int scale) {
    const QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><g fill='none' stroke='" +
        color.name().toUtf8() +
        "' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>" + drawing(icon) + "</g></svg>";
    QSvgRenderer renderer(svg);
    QPixmap pixmap(kIconSide * scale, kIconSide * scale);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    renderer.render(&painter);
    painter.end();
    pixmap.setDevicePixelRatio(scale);
    return pixmap;
}

}  // namespace

QIcon uiIcon(UiIcon icon, const QColor& color, const QColor& disabledColor) {
    QIcon result;
    for (const int scale : {1, 2, 3}) {
        result.addPixmap(render(icon, color, scale), QIcon::Normal);
        result.addPixmap(render(icon, disabledColor, scale), QIcon::Disabled);
    }
    return result;
}

}  // namespace tempo::gui
