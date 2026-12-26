#pragma once

#include <QWidget>

namespace tempo::gui {

class BoardWidget;
class EvalBar;
class PlayerStrip;

/// The middle of the window: the board as large as it fits, a player strip on both sides of it that is
/// exactly as wide as the board, and the evaluation bar at its left edge.
class BoardStage : public QWidget {
    Q_OBJECT

public:
    explicit BoardStage(QWidget* parent = nullptr);

    [[nodiscard]] BoardWidget* board() const;
    [[nodiscard]] EvalBar* evalBar() const;
    [[nodiscard]] PlayerStrip* topStrip() const;
    [[nodiscard]] PlayerStrip* bottomStrip() const;

    void setBoardScalePercent(int percent);
    /// The width that leaves no empty room beside the board at the given height.
    [[nodiscard]] int widthForStageHeight(int height) const;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    [[nodiscard]] int boardSideFor(const QSize& size) const;
    void arrange();

    BoardWidget* board_ = nullptr;
    EvalBar* evalBar_ = nullptr;
    PlayerStrip* topStrip_ = nullptr;
    PlayerStrip* bottomStrip_ = nullptr;
    int scalePercent_ = 100;
};

}  // namespace tempo::gui
