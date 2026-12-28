#include "gui/board/player_strip.hpp"

#include <array>

#include <QFontDatabase>
#include <QPainter>

#include <QtSvg/QSvgRenderer>

#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kStripHeight = 36;
constexpr int kPieceSide = 20;
constexpr int kDiscSide = 12;

struct PieceValue {
    tempo::core::PieceType type;
    int points;
};

constexpr std::array<PieceValue, 5> kPieceValues = {{
    {tempo::core::PieceType::Queen, 9},
    {tempo::core::PieceType::Rook, 5},
    {tempo::core::PieceType::Bishop, 3},
    {tempo::core::PieceType::Knight, 3},
    {tempo::core::PieceType::Pawn, 1},
}};

QFont clockFont() {
    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font.setPixelSize(18);
    font.setBold(true);
    return font;
}

int countPieces(const tempo::core::Board& board, tempo::core::Piece wanted) {
    int count = 0;
    for (int index = 0; index < 64; ++index) {
        if (board.pieceAt(static_cast<tempo::core::Square>(index)) == wanted) {
            ++count;
        }
    }
    return count;
}

}  // namespace

MaterialBalance materialBalance(const tempo::core::Board& board, tempo::core::Color side) {
    MaterialBalance balance;
    const tempo::core::Color other = tempo::core::oppositeColor(side);
    for (const PieceValue& value : kPieceValues) {
        const int ahead = countPieces(board, {value.type, side}) - countPieces(board, {value.type, other});
        balance.points += ahead * value.points;
        for (int index = 0; index < ahead; ++index) {
            balance.won.push_back({value.type, other});
        }
    }
    return balance;
}

PlayerStrip::PlayerStrip(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void PlayerStrip::setPlayer(const QString& name, tempo::core::Color color) {
    if (name_ == name && color_ == color) {
        return;
    }
    name_ = name;
    color_ = color;
    updateDescription();
    update();
}

void PlayerStrip::setMaterial(const MaterialBalance& balance) {
    if (material_.won == balance.won && material_.points == balance.points) {
        return;
    }
    material_ = balance;
    update();
}

void PlayerStrip::setClock(const QString& text, bool running, bool lowTime) {
    if (clock_ == text && clockRunning_ == running && lowTime_ == lowTime) {
        return;
    }
    clock_ = text;
    clockRunning_ = running;
    lowTime_ = lowTime;
    updateDescription();
    update();
}

void PlayerStrip::setPieceSet(const QString& pieceSetId, const QString& assetRoot) {
    pieceSet_ = loadPieceSet(pieceSetId, assetRoot);
    pixmaps_.clear();
    update();
}

QString PlayerStrip::playerName() const {
    return name_;
}

QString PlayerStrip::clockText() const {
    return clock_;
}

QSize PlayerStrip::sizeHint() const {
    return QSize(240, kStripHeight);
}

void PlayerStrip::updateDescription() {
    setAccessibleName(clock_.isEmpty() ? name_ : QStringLiteral("%1, clock %2").arg(name_, clock_));
}

QPixmap PlayerStrip::piecePixmap(tempo::core::Piece piece, int side) {
    if (!pieceSet_.has_value()) {
        return {};
    }
    const qreal ratio = devicePixelRatioF();
    const QString path = pieceAssetPath(*pieceSet_, piece);
    const QString key = QStringLiteral("%1@%2").arg(path).arg(ratio);
    const auto found = pixmaps_.find(key);
    if (found != pixmaps_.end()) {
        return found->second;
    }

    QSvgRenderer renderer(path);
    if (!renderer.isValid()) {
        return {};
    }
    QPixmap pixmap((QSizeF(side, side) * ratio).toSize());
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    renderer.render(&painter, QRectF(0, 0, side, side));
    painter.end();
    pixmaps_.emplace(key, pixmap);
    return pixmap;
}

void PlayerStrip::setShape(Shape shape) {
    if (shape_ == shape) {
        return;
    }
    shape_ = shape;
    update();
}

void PlayerStrip::paintClock(QPainter& painter, const QRect& box) const {
    const StyleTokens tokens = currentStyleTokens();
    QColor fill = tokens.surfaceRaised;
    QColor text = clockRunning_ ? tokens.textPrimary : tokens.textSecondary;
    if (clockRunning_) {
        fill = lowTime_ ? tokens.danger : tokens.accent;
        text = Qt::white;
    }
    painter.setFont(clockFont());
    painter.setPen(Qt::NoPen);
    painter.setBrush(fill);
    painter.drawRoundedRect(box, tokens.radiusSmall, tokens.radiusSmall);
    painter.setPen(text);
    painter.drawText(box, Qt::AlignCenter, clock_);
}

void PlayerStrip::paintName(QPainter& painter, const QRect& line, int* end) const {
    const StyleTokens tokens = currentStyleTokens();
    // A white or black disc says which side this is, also when the player has an engine's name.
    const QRectF disc(line.left() + 1, line.top() + (line.height() - kDiscSide) / 2.0, kDiscSide, kDiscSide);
    painter.setPen(QPen(tokens.textMuted, 1));
    painter.setBrush(color_ == tempo::core::Color::White ? QColor("#ffffff") : QColor("#1b1a18"));
    painter.drawEllipse(disc);

    QFont nameFont = font();
    nameFont.setPixelSize(15);
    nameFont.setBold(true);
    painter.setFont(nameFont);
    painter.setPen(tokens.textPrimary);
    const QRect text = line.adjusted(kDiscSide + 10, 0, 0, 0);
    const QFontMetrics metrics(nameFont);
    const QString shownName = metrics.elidedText(name_, Qt::ElideRight, std::max(40, text.width()));
    painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter, shownName);
    if (end != nullptr) {
        *end = text.left() + metrics.horizontalAdvance(shownName);
    }
}

void PlayerStrip::paintMaterial(QPainter& painter, const QRect& line) {
    int left = line.left();
    const int right = line.left() + line.width();
    const int top = line.top() + (line.height() - kPieceSide) / 2;
    tempo::core::PieceType previous = tempo::core::PieceType::None;
    for (const tempo::core::Piece& piece : material_.won) {
        if (left + kPieceSide > right) {
            return;
        }
        // Equal pieces overlap, so eight pawns take little room.
        if (piece.type == previous) {
            left -= kPieceSide / 2;
        }
        painter.drawPixmap(left, top, piecePixmap(piece, kPieceSide));
        left += kPieceSide;
        previous = piece.type;
    }
    if (material_.points > 0 && left + 24 <= right) {
        QFont pointsFont = font();
        pointsFont.setPixelSize(13);
        painter.setFont(pointsFont);
        painter.setPen(currentStyleTokens().textSecondary);
        painter.drawText(
            QRect(left + 4, line.top(), right - left, line.height()),
            Qt::AlignLeft | Qt::AlignVCenter,
            QStringLiteral("+%1").arg(material_.points));
    }
}

void PlayerStrip::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const int clockWidth = clock_.isEmpty() ? 0 : QFontMetrics(clockFont()).horizontalAdvance(clock_) + 24;

    if (shape_ != Shape::Line) {
        const int line = height() / 3;
        const bool piecesFirst = shape_ == Shape::PiecesFirst;
        const int lines = clockWidth > 0 ? 2 : 1;
        const int top = piecesFirst ? (3 - lines) * line : 0;
        paintName(painter, QRect(0, top, width(), line));
        if (clockWidth > 0) {
            paintClock(painter, QRect(0, top + line + 3, clockWidth, line - 6));
        }
        paintMaterial(painter, QRect(0, piecesFirst ? top - line : lines * line, width(), line));
        return;
    }

    int right = width();
    if (clockWidth > 0) {
        paintClock(painter, QRect(right - clockWidth, 3, clockWidth, height() - 6));
        right -= clockWidth + 12;
    }
    int nameEnd = 0;
    paintName(painter, QRect(0, 0, right, height()), &nameEnd);
    paintMaterial(painter, QRect(nameEnd + 12, 0, right - nameEnd - 12, height()));
}

}  // namespace tempo::gui
