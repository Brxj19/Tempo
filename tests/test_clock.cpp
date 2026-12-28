#include <gtest/gtest.h>

#include "match/clock.hpp"

namespace tempo::match {
namespace {

TEST(ClockTest, FischerClockAppliesIncrementAndMovesToGo) {
    TimeControl timeControl;
    timeControl.periods = {{40, 60000, false}};
    timeControl.incrementMs = 2000;

    Clock clock(timeControl);
    EXPECT_EQ(clock.state(tempo::core::Color::White).remainingMs.value_or(0), 60000);

    const auto limits = clock.limitsFor(tempo::core::Color::White);
    EXPECT_EQ(limits.whiteTimeMs.value_or(0), 60000);
    EXPECT_EQ(limits.movesToGo.value_or(0), 40);

    clock.finishMove(tempo::core::Color::White, 1000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).remainingMs.value_or(0), 61000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).movesRemainingInPeriod, 39);
}

TEST(ClockTest, MultiPeriodAndRepeatingControlsAdvanceCorrectly) {
    TimeControl timeControl;
    timeControl.periods = {
        {2, 10000, false},
        {3, 5000, false}
    };

    Clock clock(timeControl);
    clock.finishMove(tempo::core::Color::White, 1000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).remainingMs.value_or(0), 9000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).movesRemainingInPeriod, 1);

    clock.finishMove(tempo::core::Color::White, 1000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).periodIndex, 1U);
    EXPECT_EQ(clock.state(tempo::core::Color::White).remainingMs.value_or(0), 13000);
    EXPECT_EQ(clock.state(tempo::core::Color::White).movesRemainingInPeriod, 3);

    TimeControl repeating;
    repeating.periods = {{2, 3000, true}};
    Clock repeatingClock(repeating);
    repeatingClock.finishMove(tempo::core::Color::White, 500);
    repeatingClock.finishMove(tempo::core::Color::White, 500);
    EXPECT_EQ(repeatingClock.state(tempo::core::Color::White).remainingMs.value_or(0), 5000);
    EXPECT_EQ(repeatingClock.state(tempo::core::Color::White).movesRemainingInPeriod, 2);
}

TEST(ClockTest, FixedMoveDepthNodesInfiniteAndMarginBehaveAsExpected) {
    TimeControl moveTime;
    moveTime.fixedMoveTimeMs = 1000;
    moveTime.moveMarginMs = 50;
    Clock moveTimeClock(moveTime);
    EXPECT_FALSE(moveTimeClock.wouldFlag(tempo::core::Color::White, 1040));
    EXPECT_TRUE(moveTimeClock.wouldFlag(tempo::core::Color::White, 1060));
    EXPECT_EQ(moveTimeClock.limitsFor(tempo::core::Color::White).moveTimeMs.value_or(0), 1000);

    TimeControl depth;
    depth.fixedDepth = 12;
    Clock depthClock(depth);
    EXPECT_EQ(depthClock.limitsFor(tempo::core::Color::White).depth.value_or(0), 12);

    TimeControl nodes;
    nodes.fixedNodes = 4096;
    Clock nodesClock(nodes);
    EXPECT_EQ(nodesClock.limitsFor(tempo::core::Color::White).nodes.value_or(0), 4096U);

    TimeControl infinite;
    infinite.infinite = true;
    Clock infiniteClock(infinite);
    EXPECT_TRUE(infiniteClock.limitsFor(tempo::core::Color::White).infinite);
}

TEST(ClockTest, PgnTimeControlKeepsPartsOfASecond) {
    TimeControl control;
    control.periods = {{40, 10500, true}};
    control.incrementMs = 100;
    EXPECT_EQ(timeControlToPgn(control), "40/10.5*+0.1");
    TimeControl whole;
    whole.periods = {{0, 180000, false}};
    whole.incrementMs = 2000;
    EXPECT_EQ(timeControlToPgn(whole), "180+2");
}

}  // namespace
}  // namespace tempo::match
