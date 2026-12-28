#include "gui/chess_text.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

#include <QFontMetricsF>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QStyleOption>

#include <QtSvg/QSvgRenderer>

#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {
namespace {

const QString kPieceLetters = QStringLiteral("NBRQK");
constexpr double kPieceHeight = 1.12;
constexpr double kPieceGap = 0.06;
constexpr int kDrawnSide = 256;

/// A dark piece as a stamp: opaque where the drawing is dark, and without the empty room around it.
QImage stampOf(QChar letter) {
    using tempo::core::PieceType;
    constexpr PieceType kTypes[] = {
        PieceType::Knight, PieceType::Bishop, PieceType::Rook, PieceType::Queen, PieceType::King};
    const PieceType type = kTypes[kPieceLetters.indexOf(letter)];
    QSvgRenderer renderer(pieceAssetPath("cburnett", {type, tempo::core::Color::Black}));
    if (!renderer.isValid()) {
        return {};
    }
    QImage drawn(kDrawnSide, kDrawnSide, QImage::Format_ARGB32);
    drawn.fill(Qt::transparent);
    QPainter painter(&drawn);
    renderer.render(&painter);
    painter.end();
    QRect used;
    for (int y = 0; y < drawn.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(drawn.scanLine(y));
        for (int x = 0; x < drawn.width(); ++x) {
            const int alpha = qAlpha(line[x]) * (255 - qGray(line[x])) / 255;
            line[x] = qRgba(255, 255, 255, alpha);
            if (alpha > 40) {
                used = used.united(QRect(x, y, 1, 1));
            }
        }
    }
    return drawn.copy(used);
}

const QImage& stamp(QChar letter) {
    static std::map<QChar, QImage> stamps;
    const auto known = stamps.find(letter);
    return known != stamps.end() ? known->second : stamps.emplace(letter, stampOf(letter)).first->second;
}

double pieceHeight(const QFontMetricsF& metrics) {
    return metrics.capHeight() * kPieceHeight * 1.2;
}

double pieceWidth(const QFontMetricsF& metrics, QChar letter) {
    const QImage& image = stamp(letter);
    return image.isNull() ? metrics.horizontalAdvance(letter)
                          : pieceHeight(metrics) * image.width() / image.height() + metrics.height() * kPieceGap;
}

/// The places of the letters that stand for pieces.
std::vector<qsizetype> pieceLetters(const QString& text) {
    static const QRegularExpression letters(QStringLiteral(
        "(?<![A-Za-z])[NBRQK](?=[a-h1-8]{0,2}x?[a-h][1-8])|(?<==)[NBRQ]"));
    std::vector<qsizetype> places;
    auto found = letters.globalMatch(text);
    while (found.hasNext()) {
        places.push_back(found.next().capturedStart());
    }
    return places;
}

QPixmap tinted(QChar letter, QSize size, const QColor& color, double ratio) {
    static std::map<std::tuple<QChar, int, QRgb>, QPixmap> cache;
    if (cache.size() > 400U) {
        cache.clear();
    }
    const auto key = std::make_tuple(letter, size.height(), color.rgba());
    auto known = cache.find(key);
    if (known == cache.end()) {
        QImage image = stamp(letter).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(image.rect(), color);
        painter.end();
        known = cache.emplace(key, QPixmap::fromImage(image)).first;
    }
    QPixmap pixmap = known->second;
    pixmap.setDevicePixelRatio(ratio);
    return pixmap;
}

}  // namespace

double chessTextWidth(const QFont& font, const QString& text) {
    const QFontMetricsF metrics(font);
    double width = 0.0;
    qsizetype from = 0;
    for (const qsizetype place : pieceLetters(text)) {
        width += metrics.horizontalAdvance(text.mid(from, place - from)) + pieceWidth(metrics, text[place]);
        from = place + 1;
    }
    return width + metrics.horizontalAdvance(text.mid(from));
}

double drawChessText(QPainter& painter, const QRectF& area, const QString& text) {
    const QFontMetricsF metrics(painter.font());
    const double baseline = area.center().y() + (metrics.ascent() - metrics.descent()) / 2.0;
    const double ratio = painter.device()->devicePixelRatioF();
    double x = area.left();
    qsizetype from = 0;
    const auto drawWords = [&](const QString& words) {
        painter.drawText(QPointF(x, baseline), words);
        x += metrics.horizontalAdvance(words);
    };
    for (const qsizetype place : pieceLetters(text)) {
        drawWords(text.mid(from, place - from));
        from = place + 1;
        const QChar letter = text[place];
        const QImage& image = stamp(letter);
        if (image.isNull()) {
            drawWords(letter);
            continue;
        }
        const double height = pieceHeight(metrics);
        const QSize pixels(
            std::max(1, qRound(height * ratio * image.width() / image.height())), std::max(1, qRound(height * ratio)));
        // On whole pixels, because a scaled picture gets soft between them.
        const double left = std::round(x * ratio) / ratio;
        const double top = std::round((baseline - height + metrics.capHeight() * 0.06) * ratio) / ratio;
        painter.drawPixmap(QPointF(left, top), tinted(letter, pixels, painter.pen().color(), ratio));
        x += pieceWidth(metrics, letter);
    }
    drawWords(text.mid(from));
    return x - area.left();
}

QString elidedChessText(const QFont& font, const QString& text, double width) {
    if (chessTextWidth(font, text) <= width) {
        return text;
    }
    const QString dots = QStringLiteral("\u2026");
    QString shorter = text;
    while (!shorter.isEmpty()) {
        const qsizetype space = shorter.lastIndexOf(' ');
        shorter = space < 0 ? shorter.chopped(1) : shorter.left(space);
        if (chessTextWidth(font, shorter + dots) <= width) {
            break;
        }
    }
    return shorter + dots;
}

QStringList wrappedChessText(const QFont& font, const QString& text, double width) {
    QStringList lines;
    for (const QString& paragraph : text.split('\n')) {
        QString line;
        for (const QString& word : paragraph.split(' ')) {
            const QString longer = line.isEmpty() ? word : line + ' ' + word;
            if (!line.isEmpty() && chessTextWidth(font, longer) > width) {
                lines.push_back(line);
                line = word;
            } else {
                line = longer;
            }
        }
        lines.push_back(line);
    }
    return lines;
}

ChessLabel::ChessLabel(QWidget* parent) : QLabel(parent) {
    setTextFormat(Qt::PlainText);
    QSizePolicy policy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

QStringList ChessLabel::linesFor(int width) const {
    if (wordWrap() && width > 0) {
        return wrappedChessText(font(), text(), width);
    }
    return text().split('\n');
}

int ChessLabel::heightForWidth(int width) const {
    return static_cast<int>(linesFor(width).size()) * fontMetrics().lineSpacing() + 2;
}

QSize ChessLabel::sizeHint() const {
    return {static_cast<int>(std::ceil(chessTextWidth(font(), text()))) + 1, heightForWidth(width())};
}

QSize ChessLabel::minimumSizeHint() const {
    return {0, fontMetrics().lineSpacing() + 2};
}

void ChessLabel::paintEvent(QPaintEvent*) {
    QStyleOption option;
    option.initFrom(this);
    QPainter painter(this);
    style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, this);
    painter.setFont(font());
    painter.setPen(palette().color(foregroundRole()));
    QRectF line(0, 1, width(), fontMetrics().lineSpacing());
    for (const QString& words : linesFor(width())) {
        drawChessText(painter, line, wordWrap() ? words : elidedChessText(font(), words, width()));
        line.translate(0, line.height());
    }
}

}  // namespace tempo::gui
