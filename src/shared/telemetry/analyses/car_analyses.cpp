// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/car_analyses.h"

CarData CarAnalyses::Step(const CarSample& sample, TelemetryNeeds needs) {
    CarData data = {};
    data.sample = sample;

    if (needs & kTelemetryGForce) {
        data.gForce = gForce_.Step(sample);
        data.computed |= kTelemetryGForce;
    }

    // The corner needs the lap distance.
    if (needs & (kTelemetryLapDistance | kTelemetryCorner)) {
        data.lapDistance = lapDistance_.Step(sample);
        data.computed |= kTelemetryLapDistance;
    }

    if (needs & kTelemetryCorner) {
        data.corner = corner_.Step(sample, data.lapDistance);
        data.computed |= kTelemetryCorner;
    }

    return data;
}
