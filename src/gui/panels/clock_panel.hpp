#pragma once

#include <QWidget>

#include "core/board.hpp"
#include "match/clock.hpp"

class QLabel;

namespace tempo::gui {

class ClockPanel : public QWidget {
    Q_OBJECT

public:
    explicit ClockPanel(QWidget* parent = nullptr);

    void setPlayers(const QString& white, const QString& black);
    void setClockStates(
        const tempo::match::ClockState& white,
        const tempo::match::ClockState& black,
        tempo::core::Color sideToMove,
        int warningThresholdMs);

private:
    [[nodiscard]] static QString formatClock(const tempo::match::ClockState& state);
    void applyWarningStyle(QLabel* label, const tempo::match::ClockState& state, int thresholdMs, bool active);

    QLabel* whiteName_ = nullptr;
    QLabel* whiteClock_ = nullptr;
    QLabel* blackName_ = nullptr;
    QLabel* blackClock_ = nullptr;
};

}  // namespace tempo::gui
