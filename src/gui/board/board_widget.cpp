#include "gui/board/board_widget.hpp"

#include <algorithm>

#include <QAction>
#include <QApplication>
#include <QFont>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>

#include "core/variant.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {
namespace {

QString glyphForPiece(tempo::core::Piece piece) {
    if (piece.isNone()) {
        return {};
    }

    switch (piece.type) {
    case tempo::core::PieceType::King:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2654") : QStringLiteral("\u265A");
    case tempo::core::PieceType::Queen:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2655") : QStringLiteral("\u265B");
    case tempo::core::PieceType::Rook:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2656") : QStringLiteral("\u265C");
    case tempo::core::PieceType::Bishop:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2657") : QStringLiteral("\u265D");
    case tempo::core::PieceType::Knight:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2658") : QStringLiteral("\u265E");
    case tempo::core::PieceType::Pawn:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2659") : QStringLiteral("\u265F");
    case tempo::core::PieceType::None:
        break;
    }

    return {};
}

int orientedFile(tempo::core::Square square, bool flipped) {
    const int file = tempo::core::fileOf(square);
    return flipped ? 7 - file : file;
}

int orientedRank(tempo::core::Square square, bool flipped) {
    const int rank = tempo::core::rankOf(square);
    return flipped ? rank : 7 - rank;
}

}  // namespace

BoardWidget::BoardWidget(QWidget* parent)
    : QWidget(parent),
      board_(tempo::core::standardRules().initialBoard()),
      pieceSetId_(defaultPieceSetId()) {
    setMouseTracking(true);
    resolveCurrentAssets();
}

void BoardWidget::setBoard(const tempo::core::Board& board) {
    board_ = board;
    update();
}

void BoardWidget::setLegalMoves(const std::vector<tempo::core::Move>& legalMoves) {
    legalMoves_ = legalMoves;
    update();
}

void BoardWidget::setLastMove(const std::optional<tempo::core::Move>& move) {
    lastMove_ = move;
    update();
}

void BoardWidget::setBoardFlipped(bool flipped) {
    boardFlipped_ = flipped;
    update();
}

void BoardWidget::setInteractive(bool interactive) {
    interactive_ = interactive;
    if (!interactive_) {
        selectedSquare_.reset();
        dragging_ = false;
        dragSquare_.reset();
        draggedPiece_.reset();
    }
    update();
}

void BoardWidget::setInteractionMode(InteractionMode mode) {
    mode_ = mode;
    selectedSquare_.reset();
    dragging_ = false;
    dragSquare_.reset();
    draggedPiece_.reset();
    update();
}

void BoardWidget::setBoardTheme(const QString& boardThemeId) {
    boardThemeId_ = boardThemeId;
    resolveCurrentAssets();
    texturePixmapCache_ = {};
    texturePixmapSize_ = {};
    update();
}

void BoardWidget::setAssetRoot(const QString& assetRoot) {
    const QString normalizedRoot = normalizeAssetRoot(assetRoot);
    if (assetRoot_ == normalizedRoot) {
        return;
    }

    assetRoot_ = normalizedRoot;
    rendererCache_.clear();
    resolveCurrentAssets();
    texturePixmapCache_ = {};
    texturePixmapSize_ = {};
    update();
}

void BoardWidget::setPieceSet(const QString& pieceSetId) {
    const QString previousId = pieceSetId_;
    pieceSetId_ = pieceSetId;
    resolveCurrentAssets();
    const QString resolvedId = currentPieceSet_.has_value() ? currentPieceSet_->id : QString{};
    if (previousId == resolvedId) {
        return;
    }

    pieceSetId_ = resolvedId;
    rendererCache_.clear();
    update();
}

void BoardWidget::setEditPieces(const std::array<tempo::core::Piece, 64>& pieces) {
    editPieces_ = pieces;
    update();
}

void BoardWidget::setEditSideToMove(tempo::core::Color sideToMove) {
    editSideToMove_ = sideToMove;
    update();
}

void BoardWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    const QRect rect = boardRect();
    const int size = squareSize();
    const QColor lightSquare =
        currentBoardTheme_.has_value() && currentBoardTheme_->lightSquare.isValid()
        ? currentBoardTheme_->lightSquare
        : QColor("#f0d9b5");
    const QColor darkSquare =
        currentBoardTheme_.has_value() && currentBoardTheme_->darkSquare.isValid()
        ? currentBoardTheme_->darkSquare
        : QColor("#b58863");
    const QColor selectedColor = QColor(74, 144, 217, 110);
    const QColor lastMoveColor = QColor(205, 210, 106, 110);
    const QColor checkColor = QColor(204, 91, 84, 135);
    const QColor quietHintColor = QColor(20, 18, 16, 72);
    const QColor captureHintColor = QColor(20, 18, 16, 104);
    const QColor coordinateColor = palette().text().color();

    painter.fillRect(this->rect(), palette().window());

    if (currentBoardTheme_.has_value() && currentBoardTheme_->kind == BoardThemeKind::Texture) {
        const QPixmap texture = texturePixmap(rect.size());
        if (!texture.isNull()) {
            painter.drawPixmap(rect, texture, texture.rect());
        } else {
            for (int rank = 0; rank < 8; ++rank) {
                for (int file = 0; file < 8; ++file) {
                    const tempo::core::Square square = tempo::core::makeSquare(file, rank);
                    const QRect squareBox = squareRect(square);
                    const QColor baseColor = ((file + rank) % 2 == 0) ? lightSquare : darkSquare;
                    painter.fillRect(squareBox, baseColor);
                }
            }
        }
    } else {
        for (int rank = 0; rank < 8; ++rank) {
            for (int file = 0; file < 8; ++file) {
                const tempo::core::Square square = tempo::core::makeSquare(file, rank);
                const QRect squareBox = squareRect(square);
                const QColor baseColor = ((file + rank) % 2 == 0) ? lightSquare : darkSquare;
                painter.fillRect(squareBox, baseColor);
            }
        }
    }

    const auto drawSquareHighlight = [&](tempo::core::Square square, const QColor& color) {
        painter.fillRect(squareRect(square), color);
    };

    if (lastMove_.has_value()) {
        drawSquareHighlight(lastMove_->from, lastMoveColor);
        drawSquareHighlight(lastMove_->to, lastMoveColor);
    }
    if (mode_ == InteractionMode::Play && board_.isInCheck(board_.sideToMove())) {
        if (const auto kingSquare = board_.kingSquare(board_.sideToMove()); kingSquare.has_value()) {
            drawSquareHighlight(*kingSquare, checkColor);
        }
    }
    if (selectedSquare_.has_value()) {
        drawSquareHighlight(*selectedSquare_, selectedColor);
        for (const tempo::core::Move& move : movesFrom(*selectedSquare_)) {
            const QRect squareBox = squareRect(move.to);
            const bool capture =
                move.type == tempo::core::MoveType::EnPassant ||
                !pieceAtForDisplay(move.to).isNone();
            if (capture) {
                const int inset = std::max(3, size / 12);
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(captureHintColor, std::max(3, size / 18)));
                painter.drawEllipse(squareBox.adjusted(inset, inset, -inset, -inset));
            } else {
                const int radius = std::max(6, size / 8);
                painter.setBrush(quietHintColor);
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(squareBox.center(), radius, radius);
            }
        }
    }

    painter.setPen(QPen(coordinateColor, 1));
    QFont coordinateFont = painter.font();
    coordinateFont.setPointSizeF(std::max(8.0, size * 0.14));
    painter.setFont(coordinateFont);
    for (int file = 0; file < 8; ++file) {
        const char fileChar = static_cast<char>('a' + (boardFlipped_ ? 7 - file : file));
        QRect fileRect(rect.left() + file * size, rect.bottom() + 2, size, 18);
        painter.drawText(fileRect, Qt::AlignCenter, QString(fileChar));
    }
    for (int rank = 0; rank < 8; ++rank) {
        const char rankChar = static_cast<char>('1' + (boardFlipped_ ? rank : 7 - rank));
        QRect rankRect(rect.left() - 18, rect.top() + rank * size, 16, size);
        painter.drawText(rankRect, Qt::AlignCenter, QString(rankChar));
    }

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            const tempo::core::Square square = tempo::core::makeSquare(file, rank);
            const tempo::core::Piece piece = pieceAtForDisplay(square);
            if (piece.isNone()) {
                continue;
            }

            if (dragging_ && dragSquare_.has_value() && *dragSquare_ == square) {
                continue;
            }

            drawPiece(painter, squareRect(square), piece);
        }
    }

    if (dragging_ && draggedPiece_.has_value()) {
        QRect dragRect(dragPosition_.x() - size / 2, dragPosition_.y() - size / 2, size, size);
        drawPiece(painter, dragRect, *draggedPiece_, true);
    }
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
    const tempo::core::Square square = squareAt(event->pos());
    if (!tempo::core::isValidSquare(square) || !interactive_) {
        return;
    }

    if (mode_ == InteractionMode::Edit) {
        emit squareActivated(square);
        return;
    }

    pressPosition_ = event->pos();
    dragPosition_ = event->pos();
    handlePlayPress(square);
}

void BoardWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!interactive_ || mode_ != InteractionMode::Play || !dragSquare_.has_value()) {
        return;
    }

    if (!dragging_ &&
        (event->pos() - pressPosition_).manhattanLength() > QApplication::startDragDistance()) {
        dragging_ = true;
    }
    if (dragging_) {
        dragPosition_ = event->pos();
        update();
    }
}

void BoardWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (!interactive_ || mode_ != InteractionMode::Play) {
        return;
    }

    const tempo::core::Square square = squareAt(event->pos());
    if (!tempo::core::isValidSquare(square)) {
        dragging_ = false;
        dragSquare_.reset();
        draggedPiece_.reset();
        update();
        return;
    }

    handlePlayRelease(square, event->globalPosition().toPoint());
}

QSize BoardWidget::minimumSizeHint() const {
    return QSize(320, 320);
}

QRect BoardWidget::boardRect() const {
    const int margin = 24;
    const int side = std::min(width() - margin * 2, height() - margin * 2);
    const int left = (width() - side) / 2;
    const int top = (height() - side) / 2;
    return QRect(left, top, side, side);
}

int BoardWidget::squareSize() const {
    return boardRect().width() / 8;
}

QRect BoardWidget::squareRect(tempo::core::Square square) const {
    const QRect rect = boardRect();
    const int size = squareSize();
    const int file = orientedFile(square, boardFlipped_);
    const int rank = orientedRank(square, boardFlipped_);
    return QRect(rect.left() + file * size, rect.top() + rank * size, size, size);
}

tempo::core::Square BoardWidget::squareAt(const QPoint& point) const {
    const QRect rect = boardRect();
    if (!rect.contains(point)) {
        return tempo::core::Square::None;
    }

    const int size = squareSize();
    const int orientedFileIndex = (point.x() - rect.left()) / size;
    const int orientedRankIndex = (point.y() - rect.top()) / size;
    const int file = boardFlipped_ ? 7 - orientedFileIndex : orientedFileIndex;
    const int rank = boardFlipped_ ? orientedRankIndex : 7 - orientedRankIndex;
    return tempo::core::makeSquare(file, rank);
}

bool BoardWidget::canSelectSquare(tempo::core::Square square) const {
    if (!tempo::core::isValidSquare(square)) {
        return false;
    }

    const tempo::core::Piece piece = board_.pieceAt(square);
    if (piece.isNone() || piece.color != board_.sideToMove()) {
        return false;
    }

    const auto candidates = movesFrom(square);
    return !candidates.empty();
}

std::vector<tempo::core::Move> BoardWidget::movesFrom(tempo::core::Square from) const {
    std::vector<tempo::core::Move> moves;
    for (const tempo::core::Move& move : legalMoves_) {
        if (move.from == from) {
            moves.push_back(move);
        }
    }
    return moves;
}

std::vector<tempo::core::Move> BoardWidget::movesFromTo(
    tempo::core::Square from,
    tempo::core::Square to) const {
    std::vector<tempo::core::Move> moves;
    for (const tempo::core::Move& move : legalMoves_) {
        if (move.from == from && move.to == to) {
            moves.push_back(move);
        }
    }
    return moves;
}

std::optional<tempo::core::Move> BoardWidget::chooseMove(
    const std::vector<tempo::core::Move>& candidates,
    const QPoint& screenPoint) {
    if (candidates.empty()) {
        return std::nullopt;
    }
    if (candidates.size() == 1U) {
        return candidates.front();
    }

    QMenu menu(this);
    for (const tempo::core::Move& move : candidates) {
        QString label = "Promote to ";
        switch (move.promotion) {
        case tempo::core::PieceType::Knight:
            label += "Knight";
            break;
        case tempo::core::PieceType::Bishop:
            label += "Bishop";
            break;
        case tempo::core::PieceType::Rook:
            label += "Rook";
            break;
        case tempo::core::PieceType::Queen:
            label += "Queen";
            break;
        default:
            label += "Piece";
            break;
        }
        QAction* action = menu.addAction(label);
        action->setData(static_cast<int>(move.promotion));
    }

    QAction* chosen = menu.exec(screenPoint);
    if (chosen == nullptr) {
        return std::nullopt;
    }

    const tempo::core::PieceType promotion = static_cast<tempo::core::PieceType>(chosen->data().toInt());
    for (const tempo::core::Move& move : candidates) {
        if (move.promotion == promotion) {
            return move;
        }
    }

    return std::nullopt;
}

void BoardWidget::handlePlayPress(tempo::core::Square square) {
    if (selectedSquare_.has_value() && *selectedSquare_ == square) {
        dragSquare_ = square;
        draggedPiece_ = board_.pieceAt(square);
        return;
    }

    if (selectedSquare_.has_value()) {
        const auto move = chooseMove(movesFromTo(*selectedSquare_, square), mapToGlobal(squareRect(square).center()));
        if (move.has_value()) {
            emit moveRequested(*move);
            selectedSquare_.reset();
            dragSquare_.reset();
            draggedPiece_.reset();
            dragging_ = false;
            update();
            return;
        }
    }

    if (canSelectSquare(square)) {
        selectedSquare_ = square;
        dragSquare_ = square;
        draggedPiece_ = board_.pieceAt(square);
    } else {
        selectedSquare_.reset();
        dragSquare_.reset();
        draggedPiece_.reset();
    }

    update();
}

void BoardWidget::handlePlayRelease(tempo::core::Square square, const QPoint& screenPoint) {
    if (!selectedSquare_.has_value()) {
        dragging_ = false;
        dragSquare_.reset();
        draggedPiece_.reset();
        update();
        return;
    }

    if (dragSquare_.has_value()) {
        const auto move = chooseMove(movesFromTo(*dragSquare_, square), screenPoint);
        if (move.has_value()) {
            emit moveRequested(*move);
            selectedSquare_.reset();
        } else if (canSelectSquare(square)) {
            selectedSquare_ = square;
        }
    }

    dragging_ = false;
    dragSquare_.reset();
    draggedPiece_.reset();
    update();
}

tempo::core::Piece BoardWidget::pieceAtForDisplay(tempo::core::Square square) const {
    if (mode_ == InteractionMode::Edit) {
        return editPieces_[static_cast<std::size_t>(tempo::core::squareIndex(square))];
    }

    return board_.pieceAt(square);
}

QSvgRenderer* BoardWidget::rendererForPiece(tempo::core::Piece piece) {
    if (!currentPieceSet_.has_value()) {
        return nullptr;
    }

    const QString assetPath = pieceAssetPath(*currentPieceSet_, piece);
    if (assetPath.isEmpty()) {
        return nullptr;
    }

    auto [it, inserted] = rendererCache_.try_emplace(assetPath, nullptr);
    if (inserted) {
        auto renderer = std::make_unique<QSvgRenderer>(assetPath);
        if (!renderer->isValid()) {
            rendererCache_.erase(it);
            return nullptr;
        }
        it->second = std::move(renderer);
    }

    return it->second.get();
}

QPixmap BoardWidget::texturePixmap(const QSize& size) {
    if (!currentBoardTheme_.has_value() ||
        currentBoardTheme_->kind != BoardThemeKind::Texture ||
        currentBoardTheme_->texturePath.isEmpty()) {
        return {};
    }

    if (texturePixmapSize_ == size && !texturePixmapCache_.isNull()) {
        return texturePixmapCache_;
    }

    const QString path = currentBoardTheme_->texturePath;
    if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer renderer(path);
        if (!renderer.isValid()) {
            return {};
        }

        texturePixmapCache_ = QPixmap(size);
        texturePixmapCache_.fill(Qt::transparent);
        QPainter painter(&texturePixmapCache_);
        renderer.render(&painter, QRect(QPoint(0, 0), size));
    } else {
        QPixmap pixmap(path);
        if (pixmap.isNull()) {
            return {};
        }
        texturePixmapCache_ = pixmap.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    }

    texturePixmapSize_ = size;
    return texturePixmapCache_;
}

void BoardWidget::resolveCurrentAssets() {
    currentPieceSet_ = loadPieceSet(pieceSetId_, assetRoot_);
    if (!currentPieceSet_.has_value()) {
        currentPieceSet_ = loadPieceSet(defaultPieceSetId(assetRoot_), assetRoot_);
    }
    if (currentPieceSet_.has_value()) {
        pieceSetId_ = currentPieceSet_->id;
    }

    currentBoardTheme_ = loadBoardTheme(boardThemeId_, assetRoot_);
    if (!currentBoardTheme_.has_value()) {
        currentBoardTheme_ = loadBoardTheme(defaultBoardThemeId(assetRoot_), assetRoot_);
    }
    if (currentBoardTheme_.has_value()) {
        boardThemeId_ = currentBoardTheme_->id;
    }
}

void BoardWidget::drawPiece(QPainter& painter, const QRect& squareRect, tempo::core::Piece piece, bool translucent) {
    if (piece.isNone()) {
        return;
    }

    const qreal previousOpacity = painter.opacity();
    if (translucent) {
        painter.setOpacity(0.85);
    }

    if (QSvgRenderer* renderer = rendererForPiece(piece); renderer != nullptr) {
        const int inset = std::max(2, squareRect.width() / 14);
        renderer->render(&painter, squareRect.adjusted(inset, inset, -inset, -inset));
    } else {
        QFont pieceFont = painter.font();
        pieceFont.setPointSizeF(squareRect.width() * 0.62);
        painter.setFont(pieceFont);
        painter.setPen(piece.color == tempo::core::Color::White ? QColor("#111111") : QColor("#fafafa"));
        painter.drawText(squareRect, Qt::AlignCenter, glyphForPiece(piece));
    }

    if (translucent) {
        painter.setOpacity(previousOpacity);
    }
}

}  // namespace tempo::gui
