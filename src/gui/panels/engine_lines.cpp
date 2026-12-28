#include "gui/panels/engine_lines.hpp"

#include <algorithm>
#include <tuple>

#include <QPainter>

#include "gui/analysis_text.hpp"
#include "gui/chess_text.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kBadgeWidth = 46;
constexpr int kGap = 10;
constexpr std::size_t kShownMoves = 12;

}  // namespace

QString compactNumber(quint64 value) {
    if (value < 1000) {
        return QString::number(value);
    }
    if (value < 1000000) {
        return QStringLiteral("%1k").arg(static_cast<double>(value) / 1e3, 0, 'f', value < 10000 ? 1 : 0);
    }
    if (value < 1000000000) {
        return QStringLiteral("%1M").arg(static_cast<double>(value) / 1e6, 0, 'f', 1);
    }
    return QStringLiteral("%1G").arg(static_cast<double>(value) / 1e9, 0, 'f', 1);
}

QString searchDetails(const EngineOutputLine& line) {
    QStringList parts{QStringLiteral("Depth %1").arg(line.depth)};
    if (line.nps.has_value() && *line.nps > 0) {
        parts.push_back(QStringLiteral("%1 positions per second").arg(compactNumber(*line.nps)));
    }
    return parts.join(QStringLiteral(" \u00b7 "));
}

EngineLines::EngineLines(QWidget* parent) : QWidget(parent) {
    setAccessibleName(QStringLiteral("Engine lines"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void EngineLines::clear() {
    rows_.clear();
    updateGeometry();
    update();
}

void EngineLines::setLine(const EngineOutputLine& line, const std::optional<tempo::core::Board>& board) {
    Row row;
    row.source = line.source;
    row.multiPv = line.multiPv;
    row.details = searchDetails(line);
    row.score = line.whiteScore.has_value() ? shortScore(*line.whiteScore) : line.score;
    row.whiteBetter = !line.whiteScore.has_value() || line.whiteScore->value >= 0;
    row.moves = board.has_value() ? numberedLine(*board, line.pv, kShownMoves) : line.pvSan;
    const auto known = std::find_if(rows_.begin(), rows_.end(), [&](const Row& other) {
        return other.source == row.source && other.multiPv == row.multiPv;
    });
    if (known != rows_.end()) {
        *known = row;
    } else {
        // The engines in the order in which they spoke first, each with its best line on top.
        const auto sameEngine = [&](const Row& other) { return other.source == row.source; };
        auto place = std::find_if(rows_.begin(), rows_.end(), sameEngine);
        place = place == rows_.end() ? place : std::find_if(place, rows_.end(), [&](const Row& other) {
            return !sameEngine(other) || other.multiPv > row.multiPv;
        });
        rows_.insert(place, row);
        updateGeometry();
    }
    setToolTip(plainText());
    setAccessibleDescription(plainText());
    update();
}

void EngineLines::setNamesShown(bool shown) {
    namesShown_ = shown;
    updateGeometry();
}

int EngineLines::count() const {
    return static_cast<int>(rows_.size());
}

QString EngineLines::plainText() const {
    QStringList lines;
    for (const Row& row : rows_) {
        lines.push_back((namesShown_ ? row.source + QStringLiteral("  ") : QString()) + row.score +
            QStringLiteral("  ") + row.moves);
    }
    return lines.join('\n');
}

int EngineLines::rowHeight() const {
    return fontMetrics().height() + 14;
}

int EngineLines::nameHeight() const {
    return fontMetrics().height() + 8;
}

bool EngineLines::startsEngine(std::size_t row) const {
    return row == 0U || rows_[row].source != rows_[row - 1U].source;
}

QSize EngineLines::sizeHint() const {
    int height = 0;
    for (std::size_t row = 0; row < rows_.size(); ++row) {
        height += rowHeight() + (namesShown_ && startsEngine(row) ? nameHeight() : 0);
    }
    return {260, height};
}

QSize EngineLines::minimumSizeHint() const {
    return {120, sizeHint().height()};
}

void EngineLines::paintEvent(QPaintEvent*) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QFont bold = font();
    bold.setBold(true);
    int y = 0;
    for (std::size_t index = 0; index < rows_.size(); ++index) {
        const Row& row = rows_[index];
        if (namesShown_ && startsEngine(index)) {
            painter.setFont(bold);
            painter.setPen(tokens.textPrimary);
            const int nameWidth = std::min(painter.fontMetrics().horizontalAdvance(row.source), width() / 2);
            painter.drawText(QRect(0, y, nameWidth, nameHeight()), Qt::AlignLeft | Qt::AlignVCenter,
                painter.fontMetrics().elidedText(row.source, Qt::ElideRight, nameWidth));
            painter.setFont(font());
            painter.setPen(tokens.textMuted);
            const int left = nameWidth + kGap;
            painter.drawText(QRect(left, y, width() - left, nameHeight()), Qt::AlignLeft | Qt::AlignVCenter,
                fontMetrics().elidedText(row.details, Qt::ElideRight, width() - left));
            y += nameHeight();
        }
        painter.setPen(QPen(tokens.border, 1));
        painter.drawLine(0, y, width(), y);

        // White's colour when White is better, and Black's when Black is.
        const QRectF badge(0.5, y + 5.5, kBadgeWidth, rowHeight() - 10);
        painter.setPen(QPen(tokens.border, 1));
        painter.setBrush(row.whiteBetter ? QColor(QStringLiteral("#e9e6e1")) : QColor(QStringLiteral("#403d39")));
        painter.drawRoundedRect(badge, tokens.radiusSmall, tokens.radiusSmall);
        painter.setFont(bold);
        painter.setPen(row.whiteBetter ? QColor(QStringLiteral("#1e1c1a")) : QColor(QStringLiteral("#f4f2ee")));
        painter.drawText(badge, Qt::AlignCenter, row.score);

        painter.setFont(font());
        double x = kBadgeWidth + kGap;
        const QString moves = elidedChessText(font(), row.moves, width() - x);
        const double space = fontMetrics().horizontalAdvance(' ');
        for (const QString& word : moves.split(' ')) {
            const bool number = !word.isEmpty() && word.front().isDigit() && word.endsWith('.');
            painter.setPen(number ? tokens.textMuted : tokens.textPrimary);
            x += drawChessText(painter, QRectF(x, y, width() - x, rowHeight()), word) + space;
        }
        y += rowHeight();
    }
}

}  // namespace tempo::gui
