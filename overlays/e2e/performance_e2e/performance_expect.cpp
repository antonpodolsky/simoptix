// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "performance_expect.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {

    constexpr double kFpsMargin = 3;  // frames a second
    constexpr int kCpuMargin = 5;     // percent of the frame's time

    // A reading holds one second, so for about this long it can hold the frames of before and after a game's
    // start or end (seconds).
    constexpr double kMaxChangeS = 2.5;

    // Whether `text` is a number from `low` to `high`, followed by `unit`.
    bool IsBetween(const std::string& text, double low, double high, const std::string& unit) {
        char* end = nullptr;
        const long value = strtol(text.c_str(), &end, 10);

        return end != text.c_str() && unit == end && value >= low && value <= high;
    }

    // Whether the overlay shows `game`'s numbers.
    bool IsOf(const DrawnReading& reading, const PerformanceGame& game) {
        const double headroom = 100 - 100 * game.cpuMs * game.refreshHz / 1000;
        const std::string& fps = reading.text[DrawnReading::kFps];
        const std::string& cpu = reading.text[DrawnReading::kCpu];
        const std::string& gpu = reading.text[DrawnReading::kGpu];

        return IsBetween(fps, game.refreshHz - kFpsMargin, game.refreshHz + kFpsMargin, "")
               && IsBetween(cpu, headroom - kCpuMargin, headroom + kCpuMargin, "%")
               && (game.drawsScene ? IsBetween(gpu, 0, 100, "%") : gpu == "--");
    }

    std::string Shown(const DrawnReading& reading) {
        char time[16];
        snprintf(time, sizeof(time), "%.1f s: ", reading.t);

        return time + reading.text[DrawnReading::kFps] + " FPS, " + reading.text[DrawnReading::kGpu]
               + " GPU HR, " + reading.text[DrawnReading::kCpu] + " CPU HR";
    }

    // The first and the last reading with a game's numbers. Both null without one.
    struct GameReadings {
        const DrawnReading* first = nullptr;
        const DrawnReading* last = nullptr;
    };

    GameReadings ReadingsOf(const OverlayRun& run, const PerformanceGame& game) {
        GameReadings found;

        for (const DrawnReading& reading : run.readings) {
            if (IsOf(reading, game)) {
                found.first = found.first ? found.first : &reading;
                found.last = &reading;
            }
        }

        return found;
    }

}

void ExpectOlderGameShown(const OverlayRun& run) {
    EXPECT_TRUE(ReadingsOf(run, run.older).first) << "the overlay never showed the older game's numbers";
}

void ExpectNewerGameShown(const OverlayRun& run) {
    EXPECT_TRUE(ReadingsOf(run, run.newer).first) << "the overlay never showed the newer game's numbers";
}

void ExpectOlderGameNotBack(const OverlayRun& run) {
    const GameReadings older = ReadingsOf(run, run.older);
    ASSERT_TRUE(older.first) << "the overlay never showed the older game's numbers";

    const auto isOther = [&](const DrawnReading& reading) { return !IsOf(reading, run.older); };
    const DrawnReading* const other = std::find_if(older.first, older.last, isOther);

    EXPECT_EQ(other, older.last) << "the older game's numbers came back after " << Shown(*other);
}

void ExpectQuickChangeToNewerGame(const OverlayRun& run) {
    const GameReadings older = ReadingsOf(run, run.older);
    const GameReadings newer = ReadingsOf(run, run.newer);
    ASSERT_TRUE(older.last && newer.first) << "the overlay never showed one of the games' numbers";

    const double changeS = newer.first->t - older.last->t;
    testing::Test::RecordProperty("the change to the newer game, s", std::to_string(changeS));

    EXPECT_GT(changeS, 0) << "the overlay showed the older game's numbers after the newer game's";
    EXPECT_LE(changeS, kMaxChangeS) << "seconds from the older game's numbers to the newer game's";
}

void ExpectOnlyNewerGameOnceShown(const OverlayRun& run) {
    const GameReadings newer = ReadingsOf(run, run.newer);
    ASSERT_TRUE(newer.first) << "the overlay never showed the newer game's numbers";

    const auto isOther = [&](const DrawnReading& reading) { return !IsOf(reading, run.newer); };
    const DrawnReading* const other = std::find_if(newer.first, newer.last, isOther);

    EXPECT_EQ(other, newer.last) << "the overlay showed other numbers than the newer game's: "
                                 << Shown(*other);
}

void ExpectNewerGameShownUntilItsEnd(const OverlayRun& run) {
    const GameReadings newer = ReadingsOf(run, run.newer);
    ASSERT_TRUE(newer.first) << "the overlay never showed the newer game's numbers";

    EXPECT_GE(newer.last->t - newer.first->t, run.newerGameS - 2 * kMaxChangeS)
        << "seconds with the newer game's numbers, of a game that ran for " << run.newerGameS << " s";
}

void ExpectNoNumbersWithoutGame(const OverlayRun& run) {
    const DrawnReading& last = run.readings.back();

    for (const std::string& cell : last.text) {
        EXPECT_EQ(cell, "--") << "a cell after both games closed: " << Shown(last);
    }
}
