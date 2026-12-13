// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CarAnalyses: computes the kinds of data that the users read (telemetry_data.h) from the car's samples,
// one sample at a time, in their order. Each kind has its own analysis in this folder, which keeps its
// state between samples. The reader runs one CarAnalyses for all the users of both plugins
// (telemetry_reader.cpp); the G-meter's demo lap runs one of its own (demo_telemetry.h).
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory or the clock.
#pragma once

#include "g_force_analysis.h"
#include "shared/telemetry/telemetry_data.h"

class CarAnalyses {
public:
    // The data of the car's next sample: `sample`, and the kinds in `needs` that are computed. An analysis
    // that isn't needed doesn't see the sample, and keeps its state until it is needed again.
    CarData Step(const CarSample& sample, TelemetryNeeds needs);

private:
    GForceAnalysis gForce_;
};
