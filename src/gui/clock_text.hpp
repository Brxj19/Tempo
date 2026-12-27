#pragma once

#include <algorithm>

#include <QString>

#include "match/clock.hpp"

namespace tempo::gui {

/// "1:02:03", "04:57" or "09.4" for the last seconds. Empty when the game has no clock.
inline QString clockText(const tempo::match::ClockState& state) {
    if (!state.remainingMs.has_value()) {
        return {};
    }

    const int remaining = std::max(0, *state.remainingMs);
    const int totalSeconds = remaining / 1000;
    const int hours = totalSeconds / 3600;
    const int minutes = totalSeconds / 60 % 60;
    const int seconds = totalSeconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }
    if (minutes == 0 && totalSeconds < 20) {
        return QStringLiteral("%1.%2").arg(seconds, 2, 10, QChar('0')).arg(remaining % 1000 / 100);
    }
    return QStringLiteral("%1:%2").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
}

}  // namespace tempo::gui
