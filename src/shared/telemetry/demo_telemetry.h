// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// DemoTelemetry: the demo lap (demo_lap.h) as a telemetry user reads it: its samples with the kinds of
// data that the user reads, computed by the same analyses as the reader's (analyses\car_analyses.h). For
// the demos of the G-meter and the Coach Overlay, which play in real time without the game.
//
// Logic only: time in, values out. Knows nothing about OBS, the reader or the clock.
#pragma once

#include <cstddef>
#include <memory>

#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/telemetry_data.h"

class DemoTelemetry {
public:
    // Starts the lap again at `start` (performance-counter seconds), with no computed values kept.
    void Start(double start);

    // The demo's data after `since` and up to `now` (performance-counter seconds), with the kinds in `needs`
    // computed: at most the last 2 s of it and at most `max`, oldest first (DemoSamples). Returns how many.
    size_t Since(double since, double now, TelemetryNeeds needs, CarData* out, size_t max);

private:
    static constexpr size_t kMaxSamples = 256;  // more than 2 s at 100 samples a second

    double start_ = 0;
    std::unique_ptr<CarAnalyses> analyses_ = std::make_unique<CarAnalyses>();  // about 1 MB: not on the stack
    CarSample samples_[kMaxSamples];  // a buffer for Since, kept so that nothing is allocated for each frame
};
