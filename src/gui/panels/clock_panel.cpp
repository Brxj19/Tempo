#include "gui/panels/clock_panel.hpp"

#include <QGridLayout>
#include <QLabel>

namespace tempo::gui {

ClockPanel::ClockPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QGridLayout(this);
    whiteName_ = new QLabel("White", this);
    whiteClock_ = new QLabel("--:--", this);
    blackName_ = new QLabel("Black", this);
    blackClock_ = new QLabel("--:--", this);

    QFont font = whiteClock_->font();
    font.setPointSizeF(font.pointSizeF() + 4.0);
    font.setBold(true);
    whiteClock_->setFont(font);
    blackClock_->setFont(font);

    layout->addWidget(whiteName_, 0, 0);
    layout->addWidget(whiteClock_, 0, 1);
    layout->addWidget(blackName_, 1, 0);
    layout->addWidget(blackClock_, 1, 1);
}

void ClockPanel::setPlayers(const QString& white, const QString& black) {
    whiteName_->setText(white);
    blackName_->setText(black);
}

void ClockPanel::setClockStates(
    const tempo::match::ClockState& white,
    const tempo::match::ClockState& black,
    tempo::core::Color sideToMove,
    int warningThresholdMs) {
    whiteClock_->setText(formatClock(white));
    blackClock_->setText(formatClock(black));
    applyWarningStyle(whiteClock_, white, warningThresholdMs, sideToMove == tempo::core::Color::White);
    applyWarningStyle(blackClock_, black, warningThresholdMs, sideToMove == tempo::core::Color::Black);
}

QString ClockPanel::formatClock(const tempo::match::ClockState& state) {
    if (!state.remainingMs.has_value()) {
        return QStringLiteral("--:--");
    }

    const int totalSeconds = *state.remainingMs / 1000;
    const int minutes = totalSeconds / 60;
    const int seconds = totalSeconds % 60;
    const int tenths = (*state.remainingMs % 1000) / 100;
    if (minutes == 0) {
        return QString("%1.%2").arg(seconds, 2, 10, QChar('0')).arg(tenths);
    }
    return QString("%1:%2").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
}

void ClockPanel::applyWarningStyle(
    QLabel* label,
    const tempo::match::ClockState& state,
    int thresholdMs,
    bool active) {
    if (active && state.remainingMs.has_value() && *state.remainingMs <= thresholdMs) {
        label->setStyleSheet("color: #d62828;");
    } else {
        label->setStyleSheet({});
    }
}

}  // namespace tempo::gui
