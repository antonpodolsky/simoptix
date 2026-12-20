// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/demo_telemetry.h"

#include <algorithm>

#include "shared/telemetry/demo_lap.h"

void DemoTelemetry::Start(double start) {
    start_ = start;
    analyses_ = std::make_unique<CarAnalyses>();
}

size_t DemoTelemetry::Since(double since, double now, TelemetryNeeds needs, CarData* out, size_t max) {
    const size_t count = DemoSamples(start_, since, now, samples_, std::min(max, kMaxSamples));

    for (size_t i = 0; i < count; i++) {
        out[i] = analyses_->Step(samples_[i], needs);
    }

    return count;
}
