#include "match/clock.hpp"

#include <algorithm>
#include <sstream>

namespace tempo::match {
namespace {

const ClockState& selectState(
    const ClockState& white,
    const ClockState& black,
    tempo::core::Color side) {
    return side == tempo::core::Color::White ? white : black;
}

ClockState& selectState(
    ClockState& white,
    ClockState& black,
    tempo::core::Color side) {
    return side == tempo::core::Color::White ? white : black;
}

/// Whole seconds as they are, fractions only when there are some: "3", "0.1".
std::string secondsText(int milliseconds) {
    std::string text = std::to_string(milliseconds / 1000);
    if (const int rest = milliseconds % 1000; rest != 0) {
        std::string fraction = std::to_string(1000 + rest).substr(1);
        fraction.erase(fraction.find_last_not_of('0') + 1U);
        text += '.' + fraction;
    }
    return text;
}

}  // namespace

Clock::Clock(TimeControl timeControl) : timeControl_(std::move(timeControl)) {
    initializeState(white_);
    initializeState(black_);
}

const TimeControl& Clock::timeControl() const {
    return timeControl_;
}

const ClockState& Clock::state(tempo::core::Color side) const {
    return selectState(white_, black_, side);
}

bool Clock::wouldFlag(tempo::core::Color side, int elapsedMs) const {
    const ClockState& clockState = state(side);
    if (clockState.flagFallen) {
        return true;
    }

    const int allowanceMs = std::max(0, timeControl_.moveMarginMs);
    if (timeControl_.fixedMoveTimeMs.has_value()) {
        return elapsedMs > *timeControl_.fixedMoveTimeMs + allowanceMs;
    }

    if (!usesSharedClock() || !clockState.remainingMs.has_value()) {
        return false;
    }

    return elapsedMs > *clockState.remainingMs + allowanceMs;
}

void Clock::finishMove(tempo::core::Color side, int elapsedMs) {
    ClockState& clockState = selectState(white_, black_, side);
    if (clockState.flagFallen) {
        return;
    }

    if (timeControl_.fixedMoveTimeMs.has_value()) {
        clockState.remainingMs = *timeControl_.fixedMoveTimeMs;
        return;
    }

    if (!usesSharedClock() || !clockState.remainingMs.has_value()) {
        return;
    }

    clockState.remainingMs = std::max(0, *clockState.remainingMs - elapsedMs);
    if (timeControl_.incrementMs > 0) {
        *clockState.remainingMs += timeControl_.incrementMs;
    }

    if (clockState.movesRemainingInPeriod > 0) {
        --clockState.movesRemainingInPeriod;
        if (clockState.movesRemainingInPeriod == 0) {
            advancePeriod(clockState);
        }
    }
}

engine::SearchLimits Clock::limitsFor(tempo::core::Color sideToMove) const {
    engine::SearchLimits limits;
    limits.whiteIncrementMs = timeControl_.incrementMs;
    limits.blackIncrementMs = timeControl_.incrementMs;

    if (timeControl_.fixedMoveTimeMs.has_value()) {
        limits.moveTimeMs = *timeControl_.fixedMoveTimeMs;
        return limits;
    }

    if (timeControl_.fixedDepth.has_value()) {
        limits.depth = *timeControl_.fixedDepth;
        return limits;
    }

    if (timeControl_.fixedNodes.has_value()) {
        limits.nodes = *timeControl_.fixedNodes;
        return limits;
    }

    if (timeControl_.infinite) {
        limits.infinite = true;
        return limits;
    }

    if (white_.remainingMs.has_value()) {
        limits.whiteTimeMs = *white_.remainingMs;
    }
    if (black_.remainingMs.has_value()) {
        limits.blackTimeMs = *black_.remainingMs;
    }

    const ClockState& active = state(sideToMove);
    if (active.movesRemainingInPeriod > 0) {
        limits.movesToGo = active.movesRemainingInPeriod;
    }

    return limits;
}

std::size_t Clock::colorIndex(tempo::core::Color side) {
    return side == tempo::core::Color::White ? 0U : 1U;
}

bool Clock::usesSharedClock() const {
    return !timeControl_.periods.empty();
}

void Clock::initializeState(ClockState& state) const {
    state.flagFallen = false;
    state.periodIndex = 0;
    state.movesRemainingInPeriod = 0;
    state.remainingMs.reset();

    if (timeControl_.fixedMoveTimeMs.has_value()) {
        state.remainingMs = *timeControl_.fixedMoveTimeMs;
        return;
    }

    if (timeControl_.periods.empty()) {
        return;
    }

    state.remainingMs = timeControl_.periods.front().timeMs;
    state.movesRemainingInPeriod = timeControl_.periods.front().moves;
}

void Clock::advancePeriod(ClockState& state) const {
    if (timeControl_.periods.empty()) {
        return;
    }

    const TimeControlPeriod& current = timeControl_.periods[state.periodIndex];
    if (current.repeating) {
        if (state.remainingMs.has_value()) {
            *state.remainingMs += current.timeMs;
        }
        state.movesRemainingInPeriod = current.moves;
        return;
    }

    if (state.periodIndex + 1 >= timeControl_.periods.size()) {
        state.movesRemainingInPeriod = 0;
        return;
    }

    ++state.periodIndex;
    const TimeControlPeriod& next = timeControl_.periods[state.periodIndex];
    if (state.remainingMs.has_value()) {
        *state.remainingMs += next.timeMs;
    }
    state.movesRemainingInPeriod = next.moves;
}

std::string timeControlToPgn(const TimeControl& timeControl) {
    if (timeControl.fixedDepth.has_value()) {
        return "depth/" + std::to_string(*timeControl.fixedDepth);
    }
    if (timeControl.fixedNodes.has_value()) {
        return "nodes/" + std::to_string(*timeControl.fixedNodes);
    }
    if (timeControl.fixedMoveTimeMs.has_value()) {
        return secondsText(*timeControl.fixedMoveTimeMs);
    }
    if (timeControl.infinite) {
        return "infinite";
    }

    std::ostringstream stream;
    for (std::size_t index = 0; index < timeControl.periods.size(); ++index) {
        if (index > 0) {
            stream << ':';
        }
        const TimeControlPeriod& period = timeControl.periods[index];
        if (period.moves > 0) {
            stream << period.moves << '/';
        }
        stream << secondsText(period.timeMs);
        if (period.repeating && period.moves > 0) {
            stream << '*';
        }
    }

    if (timeControl.incrementMs > 0) {
        stream << '+' << secondsText(timeControl.incrementMs);
    }

    return stream.str();
}

}  // namespace tempo::match
