#pragma once

#include <QColor>
#include <QFont>
#include <QLabel>
#include <QRectF>
#include <QString>

class QPainter;

namespace tempo::gui {

/// Text in which the letters of pieces, as in "Nxd4", are drawn as small pieces.
[[nodiscard]] double chessTextWidth(const QFont& font, const QString& text);
/// Draws one line in the current colour of the pen, in the middle of the height, and gives its width.
double drawChessText(QPainter& painter, const QRectF& area, const QString& text);
/// Shortened at a space when it is too long.
[[nodiscard]] QString elidedChessText(const QFont& font, const QString& text, double width);
[[nodiscard]] QStringList wrappedChessText(const QFont& font, const QString& text, double width);

/// A label with small pieces. It wraps when it may.
class ChessLabel : public QLabel {
    Q_OBJECT

public:
    explicit ChessLabel(QWidget* parent = nullptr);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;
    [[nodiscard]] int heightForWidth(int width) const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    [[nodiscard]] QStringList linesFor(int width) const;
};

}  // namespace tempo::gui
