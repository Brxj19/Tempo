#pragma once

#include <map>
#include <optional>
#include <vector>

#include <QPixmap>
#include <QString>
#include <QWidget>

#include "core/board.hpp"
#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {

/// Pieces of the other colour that a side has won, most valuable first, after equal trades are taken away.
struct MaterialBalance {
    std::vector<tempo::core::Piece> won;
    int points = 0;
};

[[nodiscard]] MaterialBalance materialBalance(const tempo::core::Board& board, tempo::core::Color side);

/// Who plays, what they have won, and their clock: one line at the edge of the board, or a narrow block
/// beside it.
class PlayerStrip : public QWidget {
    Q_OBJECT

public:
    explicit PlayerStrip(QWidget* parent = nullptr);

    void setPlayer(const QString& name, tempo::core::Color color);
    void setMaterial(const MaterialBalance& balance);
    /// An empty text hides the clock.
    void setClock(const QString& text, bool running, bool lowTime);
    void setPieceSet(const QString& pieceSetId, const QString& assetRoot);

    enum class Shape { Line, NameFirst, PiecesFirst };
    /// A narrow block has three lines. The name and the clock stay together, and the pieces go to the side
    /// that is not at the edge of the board, because they are often missing.
    void setShape(Shape shape);

    [[nodiscard]] QString playerName() const;
    [[nodiscard]] QString clockText() const;
    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void paintClock(QPainter& painter, const QRect& box) const;
    void paintName(QPainter& painter, const QRect& line, int* end = nullptr) const;
    void paintMaterial(QPainter& painter, const QRect& line);
    [[nodiscard]] QPixmap piecePixmap(tempo::core::Piece piece, int side);
    void updateDescription();

    QString name_;
    tempo::core::Color color_ = tempo::core::Color::White;
    MaterialBalance material_;
    QString clock_;
    Shape shape_ = Shape::Line;
    bool clockRunning_ = false;
    bool lowTime_ = false;
    std::optional<PieceSet> pieceSet_;
    std::map<QString, QPixmap> pixmaps_;
};

}  // namespace tempo::gui
