#include "gui/board/player_strip.hpp"

#include <array>
#include <cmath>

#include <QFontDatabase>
#include <QPainter>

#include <QtSvg/QSvgRenderer>

#include "gui/style_manager.hpp"

namespace tempo::gui {
namespace {

constexpr int kStripHeight = 36;
constexpr int kPieceSide = 23;
constexpr qreal kOutline = 1.25;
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

int countPieces(const tempo::core::Board& board, tempo::core::Piece wanted) {
    int count = 0;
    for (int index = 0; index < 64; ++index) {
        if (board.pieceAt(static_cast<tempo::core::Square>(index)) == wanted) {
            ++count;
        }
    }
    return count;
}

/// Black pieces fade into a dark window and white ones into a light window. This gives them an edge.
QPixmap outlined(const QPixmap& piece, const QColor& color) {
    QPixmap shape = piece;
    QPainter shapePainter(&shape);
    shapePainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    shapePainter.fillRect(shape.rect(), color);
    shapePainter.end();

    QPixmap result(piece.size());
    result.setDevicePixelRatio(piece.devicePixelRatio());
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    constexpr int kDirections = 16;
    for (int step = 0; step < kDirections; ++step) {
        const qreal angle = 2 * M_PI * step / kDirections;
        painter.drawPixmap(QPointF(kOutline * std::cos(angle), kOutline * std::sin(angle)), shape);
    }
    painter.drawPixmap(0, 0, piece);
    return result;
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
    const StyleTokens tokens = currentStyleTokens();
    const bool darkWindow = tokens.backgroundBase.lightness() < 128;
    const bool needsOutline = darkWindow == (piece.color == tempo::core::Color::Black);
    const QString key = QStringLiteral("%1@%2%3").arg(path).arg(ratio).arg(needsOutline ? "+" : "");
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
    // The outline needs a little room around the piece.
    renderer.render(&painter, QRectF(0, 0, side, side).adjusted(kOutline, kOutline, -kOutline, -kOutline));
    painter.end();
    if (needsOutline) {
        pixmap = outlined(pixmap, darkWindow ? QColor("#d8d4cb") : QColor("#4a463f"));
    }
    pixmaps_.emplace(key, pixmap);
    return pixmap;
}

void PlayerStrip::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const StyleTokens tokens = currentStyleTokens();
    int right = width();

    if (!clock_.isEmpty()) {
        QFont clockFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        clockFont.setPixelSize(18);
        clockFont.setBold(true);
        painter.setFont(clockFont);
        const int textWidth = QFontMetrics(clockFont).horizontalAdvance(clock_);
        const QRect box(right - textWidth - 24, 3, textWidth + 24, height() - 6);
        QColor fill = tokens.surfaceRaised;
        QColor text = clockRunning_ ? tokens.textPrimary : tokens.textSecondary;
        if (clockRunning_) {
            fill = lowTime_ ? tokens.danger : tokens.accent;
            text = Qt::white;
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawRoundedRect(box, tokens.radiusSmall, tokens.radiusSmall);
        painter.setPen(text);
        painter.drawText(box, Qt::AlignCenter, clock_);
        right = box.left() - 12;
    }

    // A white or black disc says which side this is, also when the player has an engine's name.
    const QRectF disc(1, (height() - kDiscSide) / 2.0, kDiscSide, kDiscSide);
    painter.setPen(QPen(tokens.textMuted, 1));
    painter.setBrush(color_ == tempo::core::Color::White ? QColor("#ffffff") : QColor("#1b1a18"));
    painter.drawEllipse(disc);

    int left = kDiscSide + 10;
    QFont nameFont = font();
    nameFont.setPixelSize(15);
    nameFont.setBold(true);
    painter.setFont(nameFont);
    painter.setPen(tokens.textPrimary);
    const QFontMetrics nameMetrics(nameFont);
    const QString shownName = nameMetrics.elidedText(name_, Qt::ElideRight, std::max(40, right - left));
    painter.drawText(QRect(left, 0, right - left, height()), Qt::AlignLeft | Qt::AlignVCenter, shownName);
    left += nameMetrics.horizontalAdvance(shownName) + 12;

    const int top = (height() - kPieceSide) / 2;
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
        painter.setPen(tokens.textSecondary);
        painter.drawText(
            QRect(left + 4, 0, right - left, height()),
            Qt::AlignLeft | Qt::AlignVCenter,
            QStringLiteral("+%1").arg(material_.points));
    }
}

}  // namespace tempo::gui
