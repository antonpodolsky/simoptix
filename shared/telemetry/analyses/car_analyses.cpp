// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "car_analyses.h"

CarData CarAnalyses::Step(const CarSample& sample, TelemetryNeeds needs) {
    CarData data = {};
    data.sample = sample;

    if (needs & kTelemetryGForce) {
        data.gForce = gForce_.Step(sample);
        data.computed |= kTelemetryGForce;
    }

    if (needs & kTelemetryCorner) {
        data.corner = corner_.Step(sample);
        data.computed |= kTelemetryCorner;
    }

    return data;
}
