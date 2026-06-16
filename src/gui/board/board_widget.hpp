#pragma once

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QColor>
#include <QPoint>
#include <QWidget>

#include <QtSvg/QSvgRenderer>

#include "core/board.hpp"
#include "gui/settings.hpp"

class QPainter;

namespace tempo::gui {

struct BoardTheme {
    QColor lightSquare;
    QColor darkSquare;
    QColor coordinateColor;
    QColor legalTargetColor;
    QColor selectedColor;
    QColor lastMoveColor;
    QColor checkColor;
};

class BoardWidget : public QWidget {
    Q_OBJECT

public:
    enum class InteractionMode {
        Play,
        Edit
    };

    explicit BoardWidget(QWidget* parent = nullptr);

    void setBoard(const tempo::core::Board& board);
    void setLegalMoves(const std::vector<tempo::core::Move>& legalMoves);
    void setLastMove(const std::optional<tempo::core::Move>& move);
    void setBoardFlipped(bool flipped);
    void setInteractive(bool interactive);
    void setInteractionMode(InteractionMode mode);
    void setThemePreset(BoardThemePreset preset);
    void setPieceSet(const QString& pieceSetId);
    void setEditPieces(const std::array<tempo::core::Piece, 64>& pieces);
    void setEditSideToMove(tempo::core::Color sideToMove);

signals:
    void moveRequested(const tempo::core::Move& move);
    void squareActivated(tempo::core::Square square);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    QSize minimumSizeHint() const override;

private:
    [[nodiscard]] BoardTheme theme() const;
    [[nodiscard]] QRect boardRect() const;
    [[nodiscard]] int squareSize() const;
    [[nodiscard]] QRect squareRect(tempo::core::Square square) const;
    [[nodiscard]] tempo::core::Square squareAt(const QPoint& point) const;
    [[nodiscard]] bool canSelectSquare(tempo::core::Square square) const;
    [[nodiscard]] std::vector<tempo::core::Move> movesFrom(tempo::core::Square from) const;
    [[nodiscard]] std::vector<tempo::core::Move> movesFromTo(
        tempo::core::Square from,
        tempo::core::Square to) const;
    [[nodiscard]] std::optional<tempo::core::Move> chooseMove(
        const std::vector<tempo::core::Move>& candidates,
        const QPoint& screenPoint);
    void handlePlayPress(tempo::core::Square square);
    void handlePlayRelease(tempo::core::Square square, const QPoint& screenPoint);
    [[nodiscard]] tempo::core::Piece pieceAtForDisplay(tempo::core::Square square) const;
    QSvgRenderer* rendererForPiece(tempo::core::Piece piece);
    void drawPiece(QPainter& painter, const QRect& squareRect, tempo::core::Piece piece, bool translucent = false);

    tempo::core::Board board_;
    std::vector<tempo::core::Move> legalMoves_;
    std::optional<tempo::core::Move> lastMove_;
    std::optional<tempo::core::Square> selectedSquare_;
    std::optional<tempo::core::Square> dragSquare_;
    std::optional<tempo::core::Piece> draggedPiece_;
    QPoint pressPosition_;
    QPoint dragPosition_;
    bool dragging_ = false;
    bool boardFlipped_ = false;
    bool interactive_ = true;
    InteractionMode mode_ = InteractionMode::Play;
    BoardThemePreset themePreset_ = BoardThemePreset::Classic;
    QString pieceSetId_;
    std::array<tempo::core::Piece, 64> editPieces_{};
    tempo::core::Color editSideToMove_ = tempo::core::Color::White;
    std::map<QString, std::unique_ptr<QSvgRenderer>> rendererCache_;
};

}  // namespace tempo::gui
