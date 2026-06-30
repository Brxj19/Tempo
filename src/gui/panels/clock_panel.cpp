#include "gui/panels/clock_panel.hpp"

#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QStyle>

namespace tempo::gui {

ClockPanel::ClockPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(12);
    whiteName_ = new QLabel("White", this);
    whiteClock_ = new QLabel("--:--", this);
    blackName_ = new QLabel("Black", this);
    blackClock_ = new QLabel("--:--", this);
    whiteName_->setProperty("tempoRole", "secondary");
    blackName_->setProperty("tempoRole", "secondary");
    whiteClock_->setProperty("tempoRole", "clock");
    blackClock_->setProperty("tempoRole", "clock");

    QFont font = whiteClock_->font();
    font.setPointSizeF(font.pointSizeF() + 4.0);
    font.setBold(true);
    const QString monoFamily = qApp->property("tempo/monoFontFamily").toString();
    if (!monoFamily.isEmpty()) {
        font.setFamily(monoFamily);
    }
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
    label->setProperty("tempoActive", active);
    label->setProperty(
        "tempoWarning",
        active && state.remainingMs.has_value() && *state.remainingMs <= thresholdMs);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

}  // namespace tempo::gui
