#include "gui/panels/move_text.hpp"

#include <algorithm>
#include <cmath>

#include <QFontMetrics>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QToolTip>

#include "gui/analysis_text.hpp"
#include "gui/chess_text.hpp"
#include "gui/rating_icon.hpp"
#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kMargin = 8;
constexpr int kMovePadding = 5;
constexpr int kLinePadding = 4;
constexpr int kBoxGap = 5;
constexpr int kBoxPadding = 8;
constexpr int kBarWidth = 3;
constexpr int kIconGap = 4;

const QString kBackText = QStringLiteral("Back to the game");
const QString kDots = QStringLiteral("\u22ef");

}  // namespace

MoveText::MoveText(QWidget* parent) : QAbstractScrollArea(parent) {
    setObjectName(QStringLiteral("move_text"));
    setAccessibleName(QStringLiteral("Move list"));
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // The arrow keys go through the moves in the whole window.
    setFocusPolicy(Qt::NoFocus);
    viewport()->setMouseTracking(true);
}

void MoveText::setBlocks(std::vector<MoveBlock> blocks, int currentNode) {
    const bool moved = currentNode != currentNode_ || blocks.size() != blocks_.size();
    blocks_ = std::move(blocks);
    currentNode_ = currentNode;
    hovered_ = {};
    layOut();
    if (moved) {
        showCurrentMove();
    }
    setAccessibleDescription(plainText());
}

QString MoveText::plainText() const {
    QStringList lines;
    for (const MoveBlock& block : blocks_) {
        QString line;
        for (const MoveToken& token : block.tokens) {
            // Brackets stand close to the moves inside them.
            const bool close = line.isEmpty() || line.endsWith('(') || token.text == QLatin1String(")");
            line += (close ? QString() : QStringLiteral(" ")) + token.text.trimmed() + ratingMark(token.rating);
        }
        lines.push_back(line);
    }
    return lines.join('\n');
}

int MoveText::currentNode() const {
    return currentNode_;
}

QRect MoveText::moveRect(int node) const {
    for (const Piece& piece : pieces_) {
        if (piece.part == Part::Move && tokenOf(piece).node == node) {
            return piece.area.translated(-offset());
        }
    }
    return {};
}

QRect MoveText::noteRect(int ply) const {
    for (const Piece& piece : pieces_) {
        if (piece.part == Part::Note && blocks_[piece.block].notePly == ply) {
            return piece.area.translated(-offset());
        }
    }
    return {};
}

QRect MoveText::backRect() const {
    const auto back = std::find_if(pieces_.begin(), pieces_.end(), [](const Piece& piece) {
        return piece.part == Part::Back;
    });
    return back == pieces_.end() ? QRect() : back->area.translated(-offset());
}

QPoint MoveText::offset() const {
    return {0, verticalScrollBar()->value()};
}

const MoveToken& MoveText::tokenOf(const Piece& piece) const {
    return blocks_[piece.block].tokens[piece.token];
}

QFont MoveText::fontOf(const MoveBlock& block, const MoveToken& token) const {
    QFont chosen = font();
    if (block.kind == MoveBlock::Kind::Game && token.node >= 0) {
        chosen.setWeight(QFont::DemiBold);
    }
    return chosen;
}

int MoveText::iconSide() const {
    return fontMetrics().height() * 9 / 10;
}

void MoveText::layOut() {
    pieces_.clear();
    lines_.clear();
    boxes_.clear();
    const int lineHeight = fontMetrics().height() + 2 * kLinePadding;
    const int space = fontMetrics().horizontalAdvance(' ');
    const int width = viewport()->width();
    int y = kMargin;
    for (std::size_t index = 0; index < blocks_.size(); ++index) {
        const MoveBlock& block = blocks_[index];
        const bool boxed = block.kind != MoveBlock::Kind::Game;
        const int left = kMargin + (boxed ? kBarWidth + kBoxPadding : 0);
        const int right = width - kMargin - (boxed ? kBoxPadding : 0);
        const int top = y;
        if (boxed) {
            y += kLinePadding;
        }
        if (block.kind == MoveBlock::Kind::Note || block.kind == MoveBlock::Kind::Comment) {
            const bool note = block.kind == MoveBlock::Kind::Note;
            const int textLeft = left + (note ? iconSide() + 6 : 0);
            for (std::size_t at = 0; at < block.tokens.size(); ++at) {
                QFont chosen = font();
                chosen.setWeight(note && at == 0 ? QFont::DemiBold : QFont::Normal);
                for (const QString& words : wrappedChessText(chosen, block.tokens[at].text, right - textLeft)) {
                    lines_.push_back({{textLeft, y, right - textLeft, fontMetrics().height() + 2}, words, note && at == 0});
                    y += fontMetrics().height() + 2;
                }
            }
            y += kLinePadding;
            const QRect area(kMargin, top, width - 2 * kMargin, y - top);
            boxes_.push_back({area, index});
            pieces_.push_back({Part::Note, area, index, 0});
            y += kBoxGap;
            continue;
        }
        if (block.active) {
            const int dots = fontMetrics().horizontalAdvance(kDots) + 2 * kMovePadding;
            pieces_.push_back({Part::Back, {left, y, fontMetrics().horizontalAdvance(kBackText), lineHeight}, index, 0});
            pieces_.push_back({Part::Menu, {right - dots, y, dots, lineHeight}, index, 0});
            y += lineHeight;
        }

        // A move stays on the line of its number, and a bracket with its move.
        int x = left;
        std::size_t token = 0;
        while (token < block.tokens.size()) {
            std::size_t last = token;
            const auto widthOf = [&](std::size_t at) {
                const MoveToken& part = block.tokens[at];
                const int text = static_cast<int>(std::ceil(chessTextWidth(fontOf(block, part), part.text)));
                const int icon = part.rating != MoveRating::None ? iconSide() + kIconGap : 0;
                return text + icon + (part.node >= 0 ? 2 * kMovePadding : 0);
            };
            int together = widthOf(token);
            while (block.tokens[last].node < 0 && last + 1U < block.tokens.size()) {
                together += widthOf(++last);
            }
            while (last + 1U < block.tokens.size() && block.tokens[last + 1U].text == QLatin1String(")")) {
                together += widthOf(++last);
            }
            if (x > left && x + together > right) {
                x = left;
                y += lineHeight;
            }
            for (; token <= last; ++token) {
                const int wide = widthOf(token);
                const Part part = block.tokens[token].node >= 0 ? Part::Move : Part::Word;
                if (block.tokens[token].text == QLatin1String(")")) {
                    x -= kMovePadding - 2;
                }
                pieces_.push_back({part, {x, y, wide, lineHeight}, index, token});
                x += wide;
            }
            x += space;
        }
        y += lineHeight;
        if (boxed) {
            y += kLinePadding;
            boxes_.push_back({{kMargin, top, width - 2 * kMargin, y - top}, index});
            y += kBoxGap;
        }
    }
    contentHeight_ = y + kMargin;
    verticalScrollBar()->setSingleStep(lineHeight);
    verticalScrollBar()->setPageStep(viewport()->height());
    verticalScrollBar()->setRange(0, std::max(0, contentHeight_ - viewport()->height()));
    viewport()->update();
}

void MoveText::showCurrentMove() {
    const QRect area = moveRect(currentNode_);
    if (area.isEmpty()) {
        verticalScrollBar()->setValue(0);
        return;
    }
    // Only when it would be hard to see, so that the text doesn't run away under the mouse.
    if (area.top() < 0 || area.bottom() > viewport()->height()) {
        verticalScrollBar()->setValue(verticalScrollBar()->value() + area.center().y() - viewport()->height() / 2);
    }
}

void MoveText::paintEvent(QPaintEvent* event) {
    const StyleTokens tokens = currentStyleTokens();
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(-offset());
    const QRect visible = event->rect().translated(offset());

    for (const Box& box : boxes_) {
        if (!box.area.intersects(visible)) {
            continue;
        }
        const MoveBlock& block = blocks_[box.block];
        const bool note = block.kind == MoveBlock::Kind::Note || block.kind == MoveBlock::Kind::Comment;
        QColor bar = block.active ? tokens.accent : tokens.border;
        if (block.kind == MoveBlock::Kind::Note) {
            drawRatingIcon(painter,
                QRectF(box.area.left() + kBarWidth + kBoxPadding, box.area.top() + kLinePadding, iconSide(), iconSide()),
                block.tokens.front().rating);
        } else if (!note) {
            QColor fill = block.active ? tokens.accent : tokens.textSecondary;
            fill.setAlpha(block.active ? 34 : 18);
            painter.fillRect(box.area, fill);
        }
        if (block.kind != MoveBlock::Kind::Note) {
            painter.fillRect(QRect(box.area.topLeft(), QSize(kBarWidth, box.area.height())), bar);
        }
    }
    for (const Line& line : lines_) {
        if (line.area.intersects(visible)) {
            QFont chosen = font();
            chosen.setWeight(line.strong ? QFont::DemiBold : QFont::Normal);
            painter.setFont(chosen);
            painter.setPen(line.strong ? tokens.textPrimary : tokens.textSecondary);
            drawChessText(painter, line.area, line.text);
        }
    }

    for (const Piece& piece : pieces_) {
        if (piece.part == Part::Note || !piece.area.intersects(visible)) {
            continue;
        }
        const bool hovered = piece.area == hovered_;
        painter.setFont(font());
        if (piece.part == Part::Back || piece.part == Part::Menu) {
            QFont link = font();
            link.setUnderline(piece.part == Part::Back && hovered);
            painter.setFont(link);
            painter.setPen(piece.part == Part::Back || hovered ? tokens.accent : tokens.textSecondary);
            painter.drawText(piece.area, Qt::AlignCenter, piece.part == Part::Back ? kBackText : kDots);
            continue;
        }
        const MoveToken& token = tokenOf(piece);
        const bool current = token.node >= 0 && token.node == currentNode_;
        const bool inGame = blocks_[piece.block].kind == MoveBlock::Kind::Game;
        if (current || (hovered && token.node >= 0)) {
            QColor fill = tokens.accent;
            fill.setAlpha(current ? 110 : 45);
            painter.setPen(Qt::NoPen);
            painter.setBrush(fill);
            painter.drawRoundedRect(piece.area.adjusted(0, 1, 0, -1), tokens.radiusSmall, tokens.radiusSmall);
        }
        QColor ink = token.node < 0 ? tokens.textMuted : inGame ? tokens.textPrimary : tokens.textSecondary;
        if (token.rating == MoveRating::Brilliant || token.rating == MoveRating::Great || isBad(token.rating)) {
            ink = ratingTextColor(token.rating);
        }
        if (current) {
            ink = tokens.textPrimary;
        }
        painter.setPen(ink);
        painter.setFont(fontOf(blocks_[piece.block], token));
        const int padding = token.node >= 0 ? kMovePadding : 0;
        const double wide = drawChessText(painter, piece.area.adjusted(padding, 0, 0, 0), token.text);
        const double side = iconSide();
        drawRatingIcon(painter,
            QRectF(piece.area.left() + padding + wide + kIconGap, piece.area.center().y() - side / 2.0 + 0.5, side, side),
            token.rating);
    }
}

void MoveText::resizeEvent(QResizeEvent*) {
    layOut();
}

void MoveText::changeEvent(QEvent* event) {
    QAbstractScrollArea::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        layOut();
    }
}

const MoveText::Piece* MoveText::pieceAt(const QPoint& point) const {
    const auto found = std::find_if(pieces_.begin(), pieces_.end(), [&](const Piece& piece) {
        return piece.part != Part::Word && piece.area.contains(point + offset());
    });
    return found == pieces_.end() ? nullptr : &*found;
}

void MoveText::mousePressEvent(QMouseEvent* event) {
    const Piece* piece = event->button() == Qt::LeftButton ? pieceAt(event->position().toPoint()) : nullptr;
    if (piece == nullptr) {
        return;
    }
    // The answer to a signal can replace the pieces, so nothing is read from them after it.
    switch (piece->part) {
    case Part::Move:
        emit moveClicked(tokenOf(*piece).node);
        break;
    case Part::Note:
        if (blocks_[piece->block].kind == MoveBlock::Kind::Comment) {
            emit moveClicked(blocks_[piece->block].commentNode);
        } else {
            emit noteClicked(blocks_[piece->block].notePly);
        }
        break;
    case Part::Back:
        emit backClicked();
        break;
    case Part::Menu:
        emit menuRequested(currentNode_, event->globalPosition().toPoint());
        break;
    case Part::Word:
        break;
    }
}

void MoveText::contextMenuEvent(QContextMenuEvent* event) {
    const Piece* piece = pieceAt(event->pos());
    if (piece != nullptr && piece->part == Part::Move) {
        emit menuRequested(tokenOf(*piece).node, event->globalPos());
    }
}

void MoveText::mouseMoveEvent(QMouseEvent* event) {
    const Piece* piece = pieceAt(event->position().toPoint());
    const QRect area = piece == nullptr ? QRect() : piece->area;
    if (area != hovered_) {
        hovered_ = area;
        viewport()->setCursor(piece == nullptr ? Qt::ArrowCursor : Qt::PointingHandCursor);
        viewport()->update();
    }
}

bool MoveText::viewportEvent(QEvent* event) {
    if (event->type() == QEvent::Leave && !hovered_.isNull()) {
        hovered_ = {};
        viewport()->update();
    }
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const Piece* piece = pieceAt(help->pos());
        QString text;
        if (piece != nullptr) {
            text = piece->part == Part::Move ? tokenOf(*piece).toolTip
                : piece->part == Part::Note && blocks_[piece->block].kind == MoveBlock::Kind::Note
                    ? QStringLiteral("Show the position before this move and what was better")
                : piece->part == Part::Menu ? QStringLiteral("More for this variation")
                                            : QString();
        }
        QToolTip::showText(help->globalPos(), text, viewport());
        return true;
    }
    return QAbstractScrollArea::viewportEvent(event);
}

}  // namespace tempo::gui
