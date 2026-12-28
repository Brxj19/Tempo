#pragma once

#include <QWidget>

namespace tempo::gui {

class BoardWidget;
class EvalBar;
class PlayerStrip;

/// The middle of the window: the board as large as it fits, the evaluation bar at its left edge, and both
/// players. They stand beside the board where the room is wide, because the board gets larger that way.
/// Else they are lines above and below the board, exactly as wide as it.
class BoardStage : public QWidget {
    Q_OBJECT

public:
    explicit BoardStage(QWidget* parent = nullptr);

    [[nodiscard]] BoardWidget* board() const;
    [[nodiscard]] EvalBar* evalBar() const;
    [[nodiscard]] PlayerStrip* topStrip() const;
    [[nodiscard]] PlayerStrip* bottomStrip() const;

    void setBoardScalePercent(int percent);
    /// The width that leaves no empty room at the given height, with the players beside the board or not.
    [[nodiscard]] int widthForStageHeight(int height, bool playersBeside) const;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    [[nodiscard]] int boardSideFor(const QSize& size, bool playersBeside) const;
    void arrange();

    BoardWidget* board_ = nullptr;
    EvalBar* evalBar_ = nullptr;
    PlayerStrip* topStrip_ = nullptr;
    PlayerStrip* bottomStrip_ = nullptr;
    int scalePercent_ = 100;
};

}  // namespace tempo::gui
