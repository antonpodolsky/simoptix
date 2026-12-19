// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CarAnalyses: computes the kinds of data that the users read (telemetry_data.h) from the car's samples,
// one sample at a time, in their order. Each kind has its own analysis in this folder, which keeps its
// state between samples. The reader runs one CarAnalyses for all the users of both plugins, kept in the
// telemetry area (telemetry_area.h) so that its state carries on when the reader moves to the other
// plugin; the demo lap of the G-meter and the Coach Overlay runs one of its own (demo_telemetry.h).
//
// Plain data, and all zero is the start of each analysis: the area is a block of memory that both
// plugins map, made zeroed and never constructed.
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory or the clock.
#pragma once

#include "shared/telemetry/analyses/corner_analysis.h"
#include "shared/telemetry/analyses/g_force_analysis.h"
#include "shared/telemetry/analyses/lap_distance_analysis.h"
#include "shared/telemetry/telemetry_data.h"

class CarAnalyses {
public:
    // The data of the car's next sample: `sample`, and the kinds in `needs` that are computed. An analysis
    // that isn't needed doesn't see the sample, and keeps its state until it is needed again.
    CarData Step(const CarSample& sample, TelemetryNeeds needs);

    // The corner analysis's zones and their best passes, for the reader to load and save.
    CornerReference& Reference() { return corner_.Reference(); }

private:
    GForceAnalysis gForce_;
    LapDistanceAnalysis lapDistance_;
    CornerAnalysis corner_;
};
