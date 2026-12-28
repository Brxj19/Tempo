#pragma once

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QColor>
#include <QFocusEvent>
#include <QIcon>
#include <QKeyEvent>
#include <QPixmap>
#include <QPoint>
#include <QVariantAnimation>
#include <QWidget>

#include <QtSvg/QSvgRenderer>

#include "core/board.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/piece_motion.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/move_rating.hpp"
#include "gui/style_manager.hpp"
#include "pgn/drawing.hpp"

class QPainter;

namespace tempo::gui {

/// How a drawing of this colour looks on the board.
[[nodiscard]] QColor brushFor(tempo::pgn::DrawingColor color);

class BoardWidget : public QWidget {
    Q_OBJECT

public:
    enum class InteractionMode {
        Play,
        Edit
    };

    enum class InteractionState {
        Idle,
        Selected,
        Dragging
    };

    explicit BoardWidget(QWidget* parent = nullptr);

    /// Shows a position. The pieces glide to it when it is one move away, or a move and its answer.
    void setBoard(const tempo::core::Board& board);
    void setLegalMoves(const std::vector<tempo::core::Move>& legalMoves);
    void setLastMove(const std::optional<tempo::core::Move>& move);
    void setBoardFlipped(bool flipped);
    void setInteractive(bool interactive);
    void setInteractionMode(InteractionMode mode);
    void setBoardTheme(const QString& boardThemeId);
    void setPieceSet(const QString& pieceSetId);
    void setAssetRoot(const QString& assetRoot);
    void setEditPieces(const std::array<tempo::core::Piece, 64>& pieces);
    void setEditSideToMove(tempo::core::Color sideToMove);
    void setShowCoordinates(bool enabled);
    void setShowMoveHints(bool enabled);
    void setShowSquareHighlights(bool enabled);
    void setHighContrastBoard(bool enabled);
    void setAnimateMoves(bool enabled);
    void setBoardScalePercent(int scalePercent);
    void clearDrawingOverlay();
    /// The user's own arrows and circles. A new position starts without any.
    void setDrawings(const std::vector<tempo::pgn::Drawing>& drawings);
    [[nodiscard]] const std::vector<tempo::pgn::Drawing>& drawings() const;
    /// The move that the analysis suggests, or the one that the other side threatens. It stays apart from
    /// the arrows that the user draws, and goes with the position.
    void showEngineMove(const std::optional<tempo::core::Move>& move, bool threat = false);
    [[nodiscard]] std::optional<tempo::core::Move> engineMove() const;
    /// The rating of the last move, as an icon on the square where it ended. It goes with the position.
    void setMoveRating(MoveRating rating);
    [[nodiscard]] MoveRating moveRating() const;
    /// Where the 8x8 board sits in this widget. Its side is always a multiple of eight.
    [[nodiscard]] QRect boardRect() const;
    [[nodiscard]] QRect squareRect(tempo::core::Square square) const;

signals:
    void moveRequested(const tempo::core::Move& move, bool viaDrag);
    void squareActivated(tempo::core::Square square);
    /// The user drew or removed something.
    void drawingsChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    QSize minimumSizeHint() const override;

private:
    [[nodiscard]] int squareSize() const;
    [[nodiscard]] QPointF squareCenter(tempo::core::Square square) const;
    [[nodiscard]] tempo::core::Square squareAt(const QPoint& point) const;
    [[nodiscard]] bool canSelectSquare(tempo::core::Square square) const;
    [[nodiscard]] std::vector<tempo::core::Move> movesFrom(tempo::core::Square from) const;
    [[nodiscard]] std::vector<tempo::core::Move> movesFromTo(
        tempo::core::Square from,
        tempo::core::Square to) const;
    [[nodiscard]] std::optional<tempo::core::Move> chooseMove(
        const std::vector<tempo::core::Move>& candidates,
        const QPoint& screenPoint);
    /// The end of an arrow at this point: the nearest square that a queen or a knight could reach.
    [[nodiscard]] tempo::core::Square arrowTarget(tempo::core::Square from, const QPoint& point) const;
    void resetTransientState();
    void clearSelection();
    void clearDrawingPreview();
    void toggleDrawing(const tempo::pgn::Drawing& drawing);
    void selectSquare(tempo::core::Square square);
    void setKeyboardFocusSquare(tempo::core::Square square);
    [[nodiscard]] tempo::core::Square nextKeyboardSquare(int orientedFileDelta, int orientedRankDelta) const;
    [[nodiscard]] QPointF pointOnBoard(const QPoint& point) const;
    [[nodiscard]] QRectF pieceRectAt(QPointF place) const;
    void startMotions(std::vector<PieceMotion> motions);
    void stopMotions();
    void glideTo(const PieceArray& before);
    void runBack(tempo::core::Square originSquare);
    void handlePlayPress(tempo::core::Square square);
    void handlePlayRelease(tempo::core::Square square, const QPoint& screenPoint);
    [[nodiscard]] tempo::core::Piece pieceAtForDisplay(tempo::core::Square square) const;
    QSvgRenderer* rendererForPiece(tempo::core::Piece piece);
    [[nodiscard]] QIcon iconForPiece(tempo::core::Piece piece);
    [[nodiscard]] QPixmap piecePixmap(tempo::core::Piece piece, double side);
    [[nodiscard]] QPixmap texturePixmap(const QSize& size);
    void resolveCurrentAssets();
    void drawDrawingOverlay(QPainter& painter);
    void drawCoordinates(QPainter& painter, const QColor& lightSquare, const QColor& darkSquare);
    void drawPiece(QPainter& painter, const QRectF& squareRect, tempo::core::Piece piece, double opacity = 1.0);

    tempo::core::Board board_;
    std::vector<tempo::core::Move> legalMoves_;
    std::optional<tempo::core::Move> lastMove_;
    std::optional<tempo::core::Square> selectedSquare_;
    std::optional<tempo::core::Square> dragSquare_;
    std::optional<tempo::core::Square> hoveredSquare_;
    std::optional<tempo::core::Square> pressedSquare_;
    std::optional<tempo::core::Square> selectionBeforePress_;
    std::optional<tempo::core::Square> keyboardFocusSquare_;
    std::optional<tempo::core::Piece> draggedPiece_;
    /// What the user draws right now. Its end is empty while the mouse is off the board.
    std::optional<tempo::pgn::Drawing> drawingPreview_;
    QPoint pressPosition_;
    QPoint dragPosition_;
    bool drawingDragActive_ = false;
    InteractionState interactionState_ = InteractionState::Idle;
    bool boardFlipped_ = false;
    bool keyboardFocusVisible_ = false;
    bool interactive_ = true;
    InteractionMode mode_ = InteractionMode::Play;
    bool showCoordinates_ = true;
    bool showMoveHints_ = true;
    bool showSquareHighlights_ = true;
    bool highContrastBoard_ = false;
    bool animateMoves_ = true;
    int boardScalePercent_ = 100;
    QString boardThemeId_ = "classic";
    QString pieceSetId_;
    QString assetRoot_;
    std::array<tempo::core::Piece, 64> editPieces_{};
    tempo::core::Color editSideToMove_ = tempo::core::Color::White;
    QVariantAnimation motionTimer_;
    std::vector<PieceMotion> motions_;
    std::optional<tempo::core::Square> dropSquare_;
    QPointF dropPlace_;
    std::optional<BoardThemeDefinition> currentBoardTheme_;
    std::optional<PieceSet> currentPieceSet_;
    std::map<QString, std::unique_ptr<QSvgRenderer>> rendererCache_;
    std::map<QString, QPixmap> piecePixmaps_;
    int piecePixels_ = 0;
    std::vector<tempo::pgn::Drawing> drawings_;
    std::optional<tempo::core::Move> engineMove_;
    bool engineMoveIsThreat_ = false;
    MoveRating moveRating_ = MoveRating::None;
    QSize texturePixmapSize_;
    QPixmap texturePixmapCache_;
    QColor textureLightColor_;
    QColor textureDarkColor_;
};

}  // namespace tempo::gui
