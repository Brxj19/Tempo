#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/types.hpp"
#include "engine/engine.hpp"

namespace tempo::match {

struct TimeControlPeriod {
    int moves = 0;
    int timeMs = 0;
    bool repeating = false;
};

struct TimeControl {
    std::vector<TimeControlPeriod> periods;
    int incrementMs = 0;
    std::optional<int> fixedMoveTimeMs;
    std::optional<int> fixedDepth;
    std::optional<std::uint64_t> fixedNodes;
    bool infinite = false;
    int moveMarginMs = 0;
};

struct ClockState {
    std::optional<int> remainingMs;
    std::size_t periodIndex = 0;
    int movesRemainingInPeriod = 0;
    bool flagFallen = false;
};

class Clock {
public:
    explicit Clock(TimeControl timeControl);

    [[nodiscard]] const TimeControl& timeControl() const;
    [[nodiscard]] const ClockState& state(tempo::core::Color side) const;
    [[nodiscard]] bool wouldFlag(tempo::core::Color side, int elapsedMs) const;
    void finishMove(tempo::core::Color side, int elapsedMs);
    [[nodiscard]] engine::SearchLimits limitsFor(tempo::core::Color sideToMove) const;

private:
    [[nodiscard]] static std::size_t colorIndex(tempo::core::Color side);
    [[nodiscard]] bool usesSharedClock() const;
    void initializeState(ClockState& state) const;
    void advancePeriod(ClockState& state) const;

    TimeControl timeControl_;
    ClockState white_;
    ClockState black_;
};

[[nodiscard]] std::string timeControlToPgn(const TimeControl& timeControl);

}  // namespace tempo::match
