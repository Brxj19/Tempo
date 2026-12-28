#include "gui/board/board_widget.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QFont>
#include <QImage>
#include <QMenu>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygonF>
#include <QStyle>

#include "core/variant.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/rating_icon.hpp"

namespace tempo::gui {
namespace {

constexpr double kPieceInset = 0.04;
constexpr double kDraggedOpacity = 0.85;
constexpr int kRatedSquareAlpha = 150;
constexpr double kRatingIconShare = 0.38;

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

tempo::core::Square squareFromOriented(int orientedFileIndex, int orientedRankIndex, bool flipped) {
    const int file = flipped ? 7 - orientedFileIndex : orientedFileIndex;
    const int rank = flipped ? orientedRankIndex : 7 - orientedRankIndex;
    return tempo::core::makeSquare(file, rank);
}

/// Average colour of one square of a board picture, for labels that must stand out on its neighbour.
QColor averageColor(const QImage& picture, int file, int rank) {
    const int side = std::min(picture.width(), picture.height()) / 8;
    if (side <= 0) {
        return {};
    }
    const QImage pixel = picture.copy(file * side, rank * side, side, side)
        .scaled(1, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return pixel.pixelColor(0, 0);
}

/// The keys that Lichess uses, so that nobody has to learn new ones. Control on a Mac is left out,
/// because Control and a click is a right click there.
tempo::pgn::DrawingColor drawingColor(Qt::KeyboardModifiers modifiers) {
    const bool first = (modifiers & (Qt::ShiftModifier | Qt::ControlModifier)) != 0;
    const bool second = (modifiers & Qt::AltModifier) != 0;
    if (first) {
        return second ? tempo::pgn::DrawingColor::Yellow : tempo::pgn::DrawingColor::Red;
    }
    return second ? tempo::pgn::DrawingColor::Blue : tempo::pgn::DrawingColor::Green;
}

}  // namespace

QColor brushFor(tempo::pgn::DrawingColor color) {
    switch (color) {
    case tempo::pgn::DrawingColor::Red: return QColor(255, 77, 77, 190);
    case tempo::pgn::DrawingColor::Blue: return QColor(63, 140, 255, 190);
    case tempo::pgn::DrawingColor::Yellow: return QColor(255, 210, 63, 200);
    case tempo::pgn::DrawingColor::Green: break;
    }
    return QColor(53, 199, 89, 190);
}

BoardWidget::BoardWidget(QWidget* parent)
    : QWidget(parent),
      board_(tempo::core::standardRules().initialBoard()),
      pieceSetId_(defaultPieceSetId()) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(QStringLiteral("Chess board"));
    setAccessibleDescription(QStringLiteral("Interactive board. Use Shift plus arrow keys to move focus, Enter or Space to select and play, and Escape to clear the current selection."));
    resolveCurrentAssets();
    keyboardFocusSquare_ = tempo::core::Square::E2;

    motionTimer_.setStartValue(0);
    connect(&motionTimer_, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    connect(&motionTimer_, &QVariantAnimation::finished, this, [this]() {
        motions_.clear();
        update();
    });
}

void BoardWidget::setBoard(const tempo::core::Board& board) {
    const bool boardChanged =
        board_.zobrist() != board.zobrist() ||
        board_.halfmoveClock() != board.halfmoveClock() ||
        board_.fullmoveNumber() != board.fullmoveNumber() ||
        board_.variant() != board.variant();
    PieceArray before{};
    for (std::size_t index = 0; index < before.size(); ++index) {
        before[index] = board_.pieceAt(static_cast<tempo::core::Square>(index));
    }
    board_ = board;
    if (boardChanged) {
        glideTo(before);
        dropSquare_.reset();
    }
    if (!keyboardFocusSquare_.has_value() || !tempo::core::isValidSquare(*keyboardFocusSquare_)) {
        if (const auto kingSquare = board_.kingSquare(board_.sideToMove()); kingSquare.has_value()) {
            keyboardFocusSquare_ = *kingSquare;
        } else {
            keyboardFocusSquare_ = tempo::core::Square::E4;
        }
    }
    if (boardChanged) {
        resetTransientState();
        drawings_.clear();
        engineMove_.reset();
        moveRating_ = MoveRating::None;
        clearDrawingPreview();
    }
    update();
}

void BoardWidget::setLegalMoves(const std::vector<tempo::core::Move>& legalMoves) {
    legalMoves_ = legalMoves;
    if (selectedSquare_.has_value() && movesFrom(*selectedSquare_).empty()) {
        clearSelection();
    }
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
        clearSelection();
    }
    update();
}

void BoardWidget::setInteractionMode(InteractionMode mode) {
    if (mode_ == mode) {
        return;
    }

    mode_ = mode;
    clearSelection();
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
    piecePixmaps_.clear();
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
    piecePixmaps_.clear();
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

void BoardWidget::setShowCoordinates(bool enabled) {
    showCoordinates_ = enabled;
    update();
}

void BoardWidget::setShowMoveHints(bool enabled) {
    showMoveHints_ = enabled;
    update();
}

void BoardWidget::setShowSquareHighlights(bool enabled) {
    showSquareHighlights_ = enabled;
    update();
}

void BoardWidget::setHighContrastBoard(bool enabled) {
    highContrastBoard_ = enabled;
    update();
}

void BoardWidget::setAnimateMoves(bool enabled) {
    animateMoves_ = enabled;
    if (!enabled) {
        stopMotions();
    }
}

void BoardWidget::setBoardScalePercent(int scalePercent) {
    boardScalePercent_ = std::clamp(scalePercent, 60, 100);
    updateGeometry();
    update();
}

void BoardWidget::clearDrawingOverlay() {
    clearDrawingPreview();
    update();
    if (!drawings_.empty()) {
        drawings_.clear();
        emit drawingsChanged();
    }
}

void BoardWidget::setDrawings(const std::vector<tempo::pgn::Drawing>& drawings) {
    if (drawings_ != drawings) {
        drawings_ = drawings;
        update();
    }
}

const std::vector<tempo::pgn::Drawing>& BoardWidget::drawings() const {
    return drawings_;
}

void BoardWidget::showEngineMove(const std::optional<tempo::core::Move>& move, bool threat) {
    if (engineMove_ == move && engineMoveIsThreat_ == threat) {
        return;
    }
    engineMove_ = move;
    engineMoveIsThreat_ = threat;
    update();
}

std::optional<tempo::core::Move> BoardWidget::engineMove() const {
    return engineMove_;
}

void BoardWidget::setMoveRating(MoveRating rating) {
    if (moveRating_ != rating) {
        moveRating_ = rating;
        update();
    }
}

MoveRating BoardWidget::moveRating() const {
    return moveRating_;
}

void BoardWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    const QRect rect = boardRect();
    const int size = squareSize();
    const StyleTokens tokens = currentStyleTokens();
    const QColor lightSquare =
        currentBoardTheme_.has_value() && currentBoardTheme_->lightSquare.isValid()
        ? currentBoardTheme_->lightSquare
        : QColor("#f0d9b5");
    const QColor darkSquare =
        currentBoardTheme_.has_value() && currentBoardTheme_->darkSquare.isValid()
        ? currentBoardTheme_->darkSquare
        : QColor("#b58863");
    const QColor selectedColor = tokens.boardHighlightSelected;
    const QColor lastMoveColor = tokens.boardHighlightLastMove;
    const QColor checkColor = tokens.boardHighlightCheck;
    const QColor quietHintColor = tokens.boardHintQuiet;
    const QColor captureHintColor = tokens.boardHintCapture;
    const QColor hoverColor = tokens.boardHover;
    const QColor effectiveLightSquare = highContrastBoard_ ? QColor(Qt::white) : lightSquare;
    const QColor effectiveDarkSquare = highContrastBoard_ ? QColor(Qt::black) : darkSquare;

    painter.fillRect(this->rect(), palette().window());

    const QPixmap texture = highContrastBoard_ ? QPixmap{} : texturePixmap(rect.size());
    if (!texture.isNull()) {
        painter.drawPixmap(rect.topLeft(), texture);
    } else {
        for (int rank = 0; rank < 8; ++rank) {
            for (int file = 0; file < 8; ++file) {
                const QColor baseColor = ((file + rank) % 2 == 0) ? effectiveDarkSquare : effectiveLightSquare;
                painter.fillRect(squareRect(tempo::core::makeSquare(file, rank)), baseColor);
            }
        }
    }

    const auto drawSquareHighlight = [&](tempo::core::Square square, const QColor& color) {
        painter.fillRect(squareRect(square), color);
    };

    if (showSquareHighlights_ && lastMove_.has_value()) {
        drawSquareHighlight(lastMove_->from, lastMoveColor);
        QColor target = lastMoveColor;
        if (moveRating_ != MoveRating::None) {
            target = ratingColor(moveRating_);
            target.setAlpha(kRatedSquareAlpha);
        }
        drawSquareHighlight(lastMove_->to, target);
    }
    if (showSquareHighlights_ && mode_ == InteractionMode::Play && board_.isInCheck(board_.sideToMove())) {
        if (const auto kingSquare = board_.kingSquare(board_.sideToMove()); kingSquare.has_value()) {
            drawSquareHighlight(*kingSquare, checkColor);
        }
    }
    if (selectedSquare_.has_value()) {
        if (showSquareHighlights_) {
            drawSquareHighlight(*selectedSquare_, selectedColor);
        }
        if (showMoveHints_) {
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
                    const double radius = std::max(4.0, size * 0.15);
                    painter.setBrush(quietHintColor);
                    painter.setPen(Qt::NoPen);
                    painter.drawEllipse(squareCenter(move.to), radius, radius);
                }
            }
        }
    }
    if (showSquareHighlights_ &&
        interactionState_ == InteractionState::Dragging &&
        hoveredSquare_.has_value()) {
        drawSquareHighlight(*hoveredSquare_, hoverColor);
    }
    if (hasFocus() && keyboardFocusVisible_ && keyboardFocusSquare_.has_value()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(tokens.accent, std::max(2, size / 18)));
        painter.drawRect(squareRect(*keyboardFocusSquare_).adjusted(2, 2, -2, -2));
    }

    if (showCoordinates_) {
        drawCoordinates(
            painter,
            texture.isNull() ? effectiveLightSquare : textureLightColor_,
            texture.isNull() ? effectiveDarkSquare : textureDarkColor_);
    }

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            const tempo::core::Square square = tempo::core::makeSquare(file, rank);
            const tempo::core::Piece piece = pieceAtForDisplay(square);
            if (piece.isNone()) {
                continue;
            }

            if (std::any_of(motions_.begin(), motions_.end(), [square](const PieceMotion& motion) {
                    return motion.square == square;
                })) {
                continue;
            }
            if (interactionState_ == InteractionState::Dragging &&
                dragSquare_.has_value() &&
                *dragSquare_ == square) {
                continue;
            }

            drawPiece(painter, squareRect(square), piece);
        }
    }

    if (interactionState_ == InteractionState::Dragging && draggedPiece_.has_value()) {
        const QRectF dragRect(dragPosition_.x() - size / 2.0, dragPosition_.y() - size / 2.0, size, size);
        drawPiece(painter, dragRect, *draggedPiece_, kDraggedOpacity);
    }
    // A captured piece lies under the one that takes it
    const int elapsedMs = motionTimer_.currentTime();
    for (const bool vanishing : {true, false}) {
        for (const PieceMotion& motion : motions_) {
            if ((motion.kind == PieceMotion::Kind::Vanish) == vanishing) {
                drawPiece(painter, pieceRectAt(motion.placeAt(elapsedMs)), motion.piece, motion.opacityAt(elapsedMs));
            }
        }
    }

    drawDrawingOverlay(painter);

    if (lastMove_.has_value() && moveRating_ != MoveRating::None && motions_.empty()) {
        // Over the corner of the square, but never outside the board.
        const double side = size * kRatingIconShare;
        const QRectF square = squareRect(lastMove_->to);
        const double left = std::min(square.right() - side * 0.62, rect.right() + 1.0 - side);
        const double top = std::max(square.top() - side * 0.38, static_cast<double>(rect.top()));
        drawRatingIcon(painter, QRectF(left, top, side, side), moveRating_);
    }
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
    dropSquare_.reset();
    const tempo::core::Square square = squareAt(event->pos());
    if (!tempo::core::isValidSquare(square)) {
        return;
    }

    keyboardFocusVisible_ = false;
    setFocus(Qt::MouseFocusReason);
    setKeyboardFocusSquare(square);

    if (event->button() == Qt::RightButton) {
        drawingPreview_ = tempo::pgn::Drawing{drawingColor(event->modifiers()), square, square};
        drawingDragActive_ = false;
        pressPosition_ = event->pos();
        event->accept();
        update();
        return;
    }

    // A click that starts or ends a move leaves the drawings to the position that they belong to.
    const bool partOfMove = interactive_ && mode_ == InteractionMode::Play &&
        (selectedSquare_.has_value() || canSelectSquare(square));
    if (event->button() == Qt::LeftButton && !partOfMove) {
        clearDrawingOverlay();
    }

    if (!interactive_) {
        return;
    }

    if (mode_ == InteractionMode::Edit) {
        emit squareActivated(square);
        return;
    }

    pressPosition_ = event->pos();
    dragPosition_ = event->pos();
    pressedSquare_ = square;
    selectionBeforePress_ = selectedSquare_;
    handlePlayPress(square);
}

void BoardWidget::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::RightButton) != 0 && drawingPreview_.has_value()) {
        drawingDragActive_ =
            drawingDragActive_ ||
            (event->pos() - pressPosition_).manhattanLength() > QApplication::startDragDistance();
        drawingPreview_->to =
            drawingDragActive_ ? arrowTarget(drawingPreview_->from, event->pos()) : drawingPreview_->from;
        event->accept();
        update();
        return;
    }

    if (!interactive_ ||
        mode_ != InteractionMode::Play ||
        !dragSquare_.has_value() ||
        !pressedSquare_.has_value() ||
        (event->buttons() & Qt::LeftButton) == 0) {
        return;
    }

    if (interactionState_ != InteractionState::Dragging &&
        (event->pos() - pressPosition_).manhattanLength() > QApplication::startDragDistance()) {
        interactionState_ = InteractionState::Dragging;
    }
    if (interactionState_ == InteractionState::Dragging) {
        dragPosition_ = event->pos();
        const tempo::core::Square hoveredSquare = squareAt(event->pos());
        hoveredSquare_ = tempo::core::isValidSquare(hoveredSquare)
            ? std::optional<tempo::core::Square>(hoveredSquare)
            : std::nullopt;
        update();
    }
}

void BoardWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton && drawingPreview_.has_value()) {
        if (tempo::core::isValidSquare(drawingPreview_->to)) {
            toggleDrawing(*drawingPreview_);
        }
        clearDrawingPreview();
        event->accept();
        update();
        return;
    }

    if (!interactive_ || mode_ != InteractionMode::Play) {
        return;
    }

    const tempo::core::Square square = squareAt(event->pos());
    handlePlayRelease(square, event->globalPosition().toPoint());
    pressedSquare_.reset();
    selectionBeforePress_.reset();
}

void BoardWidget::keyPressEvent(QKeyEvent* event) {
    if (mode_ == InteractionMode::Edit || !interactive_) {
        QWidget::keyPressEvent(event);
        return;
    }

    if (!keyboardFocusSquare_.has_value()) {
        keyboardFocusSquare_ = tempo::core::Square::E2;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space ||
        (event->modifiers() & Qt::ShiftModifier) != 0) {
        keyboardFocusVisible_ = true;
    }

    switch (event->key()) {
    case Qt::Key_Escape:
        clearSelection();
        update();
        event->accept();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space: {
        const tempo::core::Square target = *keyboardFocusSquare_;
        if (selectedSquare_.has_value()) {
            const auto move = chooseMove(movesFromTo(*selectedSquare_, target), mapToGlobal(squareRect(target).center()));
            if (move.has_value()) {
                emit moveRequested(*move, false);
                clearSelection();
            } else if (canSelectSquare(target)) {
                selectSquare(target);
            } else {
                clearSelection();
            }
        } else if (canSelectSquare(target)) {
            selectSquare(target);
        }
        update();
        event->accept();
        return;
    }
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        if (!(event->modifiers() & Qt::ShiftModifier)) {
            QWidget::keyPressEvent(event);
            return;
        }
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }

    int fileDelta = 0;
    int rankDelta = 0;
    if (event->key() == Qt::Key_Left) {
        fileDelta = -1;
    } else if (event->key() == Qt::Key_Right) {
        fileDelta = 1;
    } else if (event->key() == Qt::Key_Up) {
        rankDelta = -1;
    } else if (event->key() == Qt::Key_Down) {
        rankDelta = 1;
    }

    setKeyboardFocusSquare(nextKeyboardSquare(fileDelta, rankDelta));
    update();
    event->accept();
}

void BoardWidget::focusInEvent(QFocusEvent* event) {
    if (!keyboardFocusSquare_.has_value()) {
        keyboardFocusSquare_ = tempo::core::Square::E2;
    }
    keyboardFocusVisible_ =
        event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
    QWidget::focusInEvent(event);
    update();
}

void BoardWidget::focusOutEvent(QFocusEvent* event) {
    QWidget::focusOutEvent(event);
    update();
}

QSize BoardWidget::minimumSizeHint() const {
    return QSize(240, 240);
}

QRect BoardWidget::boardRect() const {
    // The side is a multiple of eight, so every square is the same whole number of pixels and the
    // board picture, the highlights, the pieces and the mouse all agree on where a square is.
    const int available = std::min(width(), height()) * boardScalePercent_ / 100;
    const int side = std::max(8, available / 8 * 8);
    return QRect((width() - side) / 2, (height() - side) / 2, side, side);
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

QPointF BoardWidget::squareCenter(tempo::core::Square square) const {
    return QRectF(squareRect(square)).center();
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
        QString label;
        switch (move.promotion) {
        case tempo::core::PieceType::Knight:
            label = "Knight";
            break;
        case tempo::core::PieceType::Bishop:
            label = "Bishop";
            break;
        case tempo::core::PieceType::Rook:
            label = "Rook";
            break;
        case tempo::core::PieceType::Queen:
            label = "Queen";
            break;
        default:
            label = "Piece";
            break;
        }
        const tempo::core::Color color = board_.pieceAt(move.from).color;
        QAction* action = menu.addAction(iconForPiece({move.promotion, color}), label);
        action->setToolTip(QStringLiteral("Promote to %1").arg(label));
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

tempo::core::Square BoardWidget::arrowTarget(tempo::core::Square from, const QPoint& point) const {
    if (!boardRect().contains(point)) {
        return tempo::core::Square::None;
    }
    tempo::core::Square nearest = from;
    double shortest = QLineF(squareCenter(from), point).length();
    for (int index = 0; index < 64; ++index) {
        const auto square = static_cast<tempo::core::Square>(index);
        const int files = std::abs(tempo::core::fileOf(square) - tempo::core::fileOf(from));
        const int ranks = std::abs(tempo::core::rankOf(square) - tempo::core::rankOf(from));
        const bool reachable = files == 0 || ranks == 0 || files == ranks || files * ranks == 2;
        const double length = QLineF(squareCenter(square), point).length();
        if (reachable && length < shortest) {
            nearest = square;
            shortest = length;
        }
    }
    return nearest;
}

void BoardWidget::resetTransientState() {
    clearSelection();
}

void BoardWidget::clearSelection() {
    selectedSquare_.reset();
    dragSquare_.reset();
    hoveredSquare_.reset();
    pressedSquare_.reset();
    selectionBeforePress_.reset();
    draggedPiece_.reset();
    interactionState_ = InteractionState::Idle;
}

void BoardWidget::clearDrawingPreview() {
    drawingPreview_.reset();
    drawingDragActive_ = false;
}

void BoardWidget::toggleDrawing(const tempo::pgn::Drawing& drawing) {
    const auto found = std::find_if(drawings_.begin(), drawings_.end(), [&](const tempo::pgn::Drawing& other) {
        return other.from == drawing.from && other.to == drawing.to;
    });
    if (found == drawings_.end()) {
        drawings_.push_back(drawing);
    } else if (found->color == drawing.color) {
        drawings_.erase(found);
    } else {
        found->color = drawing.color;
    }
    emit drawingsChanged();
}

void BoardWidget::selectSquare(tempo::core::Square square) {
    selectedSquare_ = square;
    keyboardFocusSquare_ = square;
    dragSquare_ = square;
    draggedPiece_ = board_.pieceAt(square);
    hoveredSquare_.reset();
    interactionState_ = InteractionState::Selected;
}

void BoardWidget::setKeyboardFocusSquare(tempo::core::Square square) {
    if (tempo::core::isValidSquare(square)) {
        keyboardFocusSquare_ = square;
    }
}

tempo::core::Square BoardWidget::nextKeyboardSquare(int orientedFileDelta, int orientedRankDelta) const {
    const tempo::core::Square current = keyboardFocusSquare_.value_or(tempo::core::Square::E2);
    const int currentFile = orientedFile(current, boardFlipped_);
    const int currentRank = orientedRank(current, boardFlipped_);
    const int nextFile = std::clamp(currentFile + orientedFileDelta, 0, 7);
    const int nextRank = std::clamp(currentRank + orientedRankDelta, 0, 7);
    return squareFromOriented(nextFile, nextRank, boardFlipped_);
}

QPointF BoardWidget::pointOnBoard(const QPoint& point) const {
    const QRect rect = boardRect();
    const double x = static_cast<double>(point.x() - rect.left()) / squareSize();
    const double y = static_cast<double>(point.y() - rect.top()) / squareSize();
    return boardFlipped_ ? QPointF(8.0 - x, y) : QPointF(x, 8.0 - y);
}

QRectF BoardWidget::pieceRectAt(QPointF place) const {
    const QRect rect = boardRect();
    const int size = squareSize();
    const double x = boardFlipped_ ? 8.0 - place.x() : place.x();
    const double y = boardFlipped_ ? place.y() : 8.0 - place.y();
    return {rect.left() + (x - 0.5) * size, rect.top() + (y - 0.5) * size, static_cast<double>(size), static_cast<double>(size)};
}

void BoardWidget::startMotions(std::vector<PieceMotion> motions) {
    stopMotions();
    if (motions.empty()) {
        return;
    }
    int durationMs = 0;
    for (const PieceMotion& motion : motions) {
        durationMs = std::max(durationMs, motion.durationMs);
    }
    motions_ = std::move(motions);
    motionTimer_.setDuration(durationMs);
    motionTimer_.setEndValue(durationMs);
    motionTimer_.start();
}

void BoardWidget::stopMotions() {
    motionTimer_.stop();
    motions_.clear();
    update();
}

void BoardWidget::glideTo(const PieceArray& before) {
    if (!animateMoves_ || !isVisible() || mode_ == InteractionMode::Edit) {
        stopMotions();
        return;
    }

    PieceArray after{};
    for (std::size_t index = 0; index < after.size(); ++index) {
        after[index] = board_.pieceAt(static_cast<tempo::core::Square>(index));
    }
    std::vector<PieceMotion> motions = planMotions(before, after);
    if (motions.empty()) {
        stopMotions();
        return;
    }

    // The answer to a move can come while that move is still on its way: nothing may jump then
    const int elapsedMs = motionTimer_.currentTime();
    for (const PieceMotion& running : motions_) {
        if (running.square == tempo::core::Square::None) {
            continue;
        }
        const QPointF place = running.placeAt(elapsedMs);
        const auto follow = std::find_if(motions.begin(), motions.end(), [&](const PieceMotion& motion) {
            return motion.from == squareMiddle(running.square);
        });
        if (follow == motions.end()) {
            PieceMotion rest = running;
            rest.from = place;
            rest.kind = PieceMotion::Kind::Settle;
            rest.durationMs = std::max(kSettleMs, running.durationMs - elapsedMs);
            motions.push_back(rest);
        } else {
            follow->from = place;
            if (follow->kind == PieceMotion::Kind::Vanish) {
                follow->to = place;
            }
        }
    }
    if (dropSquare_.has_value()) {
        for (PieceMotion& motion : motions) {
            if (motion.square == *dropSquare_) {
                motion.from = dropPlace_;
                motion.kind = PieceMotion::Kind::Settle;
                motion.durationMs = kSettleMs;
            } else if (motion.kind == PieceMotion::Kind::Vanish) {
                motion.durationMs = kSettleMs;
            }
        }
    }
    startMotions(std::move(motions));
}

void BoardWidget::runBack(tempo::core::Square originSquare) {
    if (!animateMoves_) {
        return;
    }
    startMotions({PieceMotion{
        board_.pieceAt(originSquare),
        pointOnBoard(dragPosition_),
        squareMiddle(originSquare),
        originSquare,
        PieceMotion::Kind::Settle,
        glideDurationMs(pointOnBoard(dragPosition_), squareMiddle(originSquare))}});
}

void BoardWidget::handlePlayPress(tempo::core::Square square) {
    if (canSelectSquare(square)) {
        selectSquare(square);
    } else if (selectedSquare_.has_value()) {
        dragSquare_ = *selectedSquare_;
        draggedPiece_ = board_.pieceAt(*selectedSquare_);
        interactionState_ = InteractionState::Selected;
    }

    update();
}

void BoardWidget::handlePlayRelease(tempo::core::Square square, const QPoint& screenPoint) {
    if (!selectedSquare_.has_value()) {
        clearSelection();
        update();
        return;
    }

    const bool validReleaseSquare = tempo::core::isValidSquare(square);
    if (interactionState_ == InteractionState::Dragging) {
        if (validReleaseSquare && dragSquare_.has_value()) {
            const auto move = chooseMove(movesFromTo(*dragSquare_, square), screenPoint);
            if (move.has_value()) {
                dropSquare_ = move->to;
                dropPlace_ = pointOnBoard(dragPosition_);
                hoveredSquare_.reset();
                emit moveRequested(*move, true);
                update();
                return;
            }

            if (square == *dragSquare_) {
                interactionState_ = InteractionState::Selected;
            } else {
                if (draggedPiece_.has_value()) {
                    runBack(*dragSquare_);
                }
                interactionState_ = InteractionState::Selected;
            }
        } else {
            if (dragSquare_.has_value() && draggedPiece_.has_value()) {
                runBack(*dragSquare_);
            }
            interactionState_ = InteractionState::Selected;
        }
        hoveredSquare_.reset();
        dragSquare_ = selectedSquare_;
        draggedPiece_ = selectedSquare_.has_value() ? std::optional<tempo::core::Piece>(board_.pieceAt(*selectedSquare_)) : std::nullopt;
        update();
        return;
    }

    if (validReleaseSquare) {
        const auto move = chooseMove(movesFromTo(*selectedSquare_, square), screenPoint);
        if (move.has_value()) {
            emit moveRequested(*move, false);
            clearSelection();
            update();
            return;
        }

        if (selectionBeforePress_.has_value() &&
            *selectionBeforePress_ == *selectedSquare_ &&
            pressedSquare_.has_value() &&
            *pressedSquare_ == *selectedSquare_ &&
            square == *selectedSquare_) {
            clearSelection();
            update();
            return;
        }

        if (canSelectSquare(square)) {
            selectSquare(square);
        } else {
            clearSelection();
        }
    } else {
        clearSelection();
    }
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

QIcon BoardWidget::iconForPiece(tempo::core::Piece piece) {
    const qreal ratio = devicePixelRatioF();
    QPixmap pixmap((QSizeF(48, 48) * ratio).toSize());
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    drawPiece(painter, QRectF(0, 0, 48, 48), piece);
    painter.end();
    return QIcon(pixmap);
}

QPixmap BoardWidget::texturePixmap(const QSize& size) {
    if (!currentBoardTheme_.has_value() ||
        currentBoardTheme_->kind != BoardThemeKind::Texture ||
        currentBoardTheme_->texturePath.isEmpty()) {
        return {};
    }

    // Scaled to the pixels of the screen, not to Qt's points, or the picture is soft on a Retina screen.
    const qreal ratio = devicePixelRatioF();
    const QSize pixels = (QSizeF(size) * ratio).toSize();
    if (texturePixmapSize_ == pixels && !texturePixmapCache_.isNull()) {
        return texturePixmapCache_;
    }

    const QString path = currentBoardTheme_->texturePath;
    QImage picture;
    if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer renderer(path);
        if (!renderer.isValid()) {
            return {};
        }
        picture = QImage(pixels, QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        renderer.render(&painter, QRectF(QPointF(0, 0), QSizeF(pixels)));
    } else {
        picture = QImage(path);
        if (picture.isNull()) {
            return {};
        }
        picture = picture.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    textureLightColor_ = averageColor(picture, 0, 0);
    textureDarkColor_ = averageColor(picture, 1, 0);
    texturePixmapCache_ = QPixmap::fromImage(picture);
    texturePixmapCache_.setDevicePixelRatio(ratio);
    texturePixmapSize_ = pixels;
    return texturePixmapCache_;
}

void BoardWidget::drawCoordinates(QPainter& painter, const QColor& lightSquare, const QColor& darkSquare) {
    const int size = squareSize();
    const int inset = std::max(2, size / 24);
    QFont font = painter.font();
    font.setPixelSize(std::clamp(size / 5, 9, 18));
    font.setBold(true);
    painter.setFont(font);

    for (int index = 0; index < 8; ++index) {
        const tempo::core::Square fileSquare = squareFromOriented(index, 7, boardFlipped_);
        const tempo::core::Square rankSquare = squareFromOriented(0, index, boardFlipped_);
        // Each label sits inside its square, in the colour of the other squares.
        const auto labelColor = [&](tempo::core::Square square) {
            const bool dark = (tempo::core::fileOf(square) + tempo::core::rankOf(square)) % 2 == 0;
            return dark ? lightSquare : darkSquare;
        };
        painter.setPen(labelColor(fileSquare));
        painter.drawText(
            squareRect(fileSquare).adjusted(inset, inset, -inset, -inset / 2),
            Qt::AlignRight | Qt::AlignBottom,
            QString(QChar('a' + tempo::core::fileOf(fileSquare))));
        painter.setPen(labelColor(rankSquare));
        painter.drawText(
            squareRect(rankSquare).adjusted(inset, inset / 2, -inset, -inset),
            Qt::AlignLeft | Qt::AlignTop,
            QString(QChar('1' + tempo::core::rankOf(rankSquare))));
    }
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

void BoardWidget::drawDrawingOverlay(QPainter& painter) {
    const StyleTokens tokens = currentStyleTokens();
    const int size = squareSize();
    const int lineWidth = std::max(8, size / 7);

    const auto drawCircle = [&](tempo::core::Square square, const QColor& color) {
        const double width = std::max(3.0, size / 16.0);
        const double inset = width / 2.0 + 1.0;
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(color, width));
        painter.drawEllipse(QRectF(squareRect(square)).adjusted(inset, inset, -inset, -inset));
    };

    auto drawArrow = [&](tempo::core::Square from, tempo::core::Square to, QColor color) {
        if (from == to || !tempo::core::isValidSquare(from) || !tempo::core::isValidSquare(to)) {
            return;
        }

        const QPointF start = squareCenter(from);
        const QPointF end = squareCenter(to);
        const QPointF delta = end - start;
        const double length = std::hypot(delta.x(), delta.y());
        if (length < 1.0) {
            return;
        }

        const QPointF unit(delta.x() / length, delta.y() / length);
        const QPointF perpendicular(-unit.y(), unit.x());
        const double headLength = std::min(length, std::max(18.0, size * 0.42));
        const QPointF headHalf = perpendicular * std::max(12.0, size * 0.22);
        const QPointF shaftHalf = perpendicular * (lineWidth / 2.0);
        const QPointF base = end - unit * headLength;

        // One outline, so that the see-through colour is even all over the arrow.
        painter.setBrush(color);
        painter.setPen(Qt::NoPen);
        painter.drawPolygon(QPolygonF{
            {start + shaftHalf, base + shaftHalf, base + headHalf, end, base - headHalf, base - shaftHalf,
             start - shaftHalf}});
    };

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    // The user's own arrows lie over the engine's.
    if (engineMove_.has_value()) {
        QColor color = engineMoveIsThreat_ ? tokens.danger : tokens.accent;
        color.setAlpha(150);
        drawArrow(engineMove_->from, engineMove_->to, color);
    }
    const auto draw = [&](const tempo::pgn::Drawing& drawing) {
        if (drawing.isCircle()) {
            drawCircle(drawing.from, brushFor(drawing.color));
        } else {
            drawArrow(drawing.from, drawing.to, brushFor(drawing.color));
        }
    };
    for (const tempo::pgn::Drawing& drawing : drawings_) {
        draw(drawing);
    }
    if (drawingPreview_.has_value()) {
        draw(*drawingPreview_);
    }
    painter.restore();
}

QPixmap BoardWidget::piecePixmap(tempo::core::Piece piece, double side) {
    QSvgRenderer* renderer = rendererForPiece(piece);
    if (renderer == nullptr) {
        return {};
    }
    // Drawing the pictures from their SVG again for every frame is too slow for a steady motion
    const qreal ratio = devicePixelRatioF();
    const int pixels = std::max(1, qRound(side * ratio));
    if (pixels != piecePixels_) {
        piecePixmaps_.clear();
        piecePixels_ = pixels;
    }
    QPixmap& pixmap = piecePixmaps_[pieceAssetPath(*currentPieceSet_, piece)];
    if (pixmap.isNull()) {
        pixmap = QPixmap(pixels, pixels);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        const double inset = pixels * kPieceInset;
        renderer->render(&painter, QRectF(0, 0, pixels, pixels).adjusted(inset, inset, -inset, -inset));
        painter.end();
        pixmap.setDevicePixelRatio(ratio);
    }
    return pixmap;
}

void BoardWidget::drawPiece(QPainter& painter, const QRectF& squareRect, tempo::core::Piece piece, double opacity) {
    if (piece.isNone()) {
        return;
    }

    const qreal previousOpacity = painter.opacity();
    painter.setOpacity(previousOpacity * opacity);
    if (const QPixmap pixmap = piecePixmap(piece, squareRect.width()); !pixmap.isNull()) {
        painter.drawPixmap(squareRect.topLeft(), pixmap);
    } else {
        QFont pieceFont = painter.font();
        pieceFont.setPixelSize(std::max(8, static_cast<int>(squareRect.width() * 0.78)));
        painter.setFont(pieceFont);
        painter.setPen(piece.color == tempo::core::Color::White ? QColor("#fafafa") : QColor("#111111"));
        painter.drawText(squareRect, Qt::AlignCenter, glyphForPiece(piece));
    }
    painter.setOpacity(previousOpacity);
}

}  // namespace tempo::gui
