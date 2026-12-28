#pragma once

#include <QWidget>

#include "gui/game_review.hpp"

namespace tempo::gui {

/// The score through a whole game. White's part is light, and bad moves have a dot in their colour.
class EvalGraph : public QWidget {
    Q_OBJECT

public:
    explicit EvalGraph(QWidget* parent = nullptr);

    void setReview(const GameReview& review);
    void setCurrentPly(int ply);
    [[nodiscard]] QSize sizeHint() const override;

signals:
    void plySelected(int ply);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] double xOf(int ply) const;
    void selectAt(double x);

    GameReview review_;
    int currentPly_ = 0;
};

/// The colour of a move with this verdict, or none for a fine move.
[[nodiscard]] QColor verdictColor(MoveVerdict verdict);

}  // namespace tempo::gui
