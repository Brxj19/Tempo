#pragma once

#include <optional>

#include <QWidget>

#include "engine/engine.hpp"

namespace tempo::gui {

/// The score from White's side, whoever is to move.
[[nodiscard]] tempo::engine::SearchScore whiteScore(
    const tempo::engine::SearchScore& score,
    tempo::core::Color sideToMove);

/// Share of the bar that belongs to White, from 0 to 1.
[[nodiscard]] double whiteShare(const tempo::engine::SearchScore& scoreForWhite);

/// A thin upright bar beside the board that shows who is better.
class EvalBar : public QWidget {
    Q_OBJECT

public:
    explicit EvalBar(QWidget* parent = nullptr);

    void setScore(const tempo::engine::SearchScore& scoreForWhite);
    /// The game is over. `winner` is nobody after a draw.
    void setResult(const std::optional<tempo::core::Color>& winner);
    void clearScore();
    void setFlipped(bool flipped);
    [[nodiscard]] double share() const;
    /// The size of the advantage, such as "1.3" or "M4", at the end of the side that is better.
    [[nodiscard]] QString text() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double share_ = 0.5;
    QString text_;
    bool flipped_ = false;
};

}  // namespace tempo::gui
