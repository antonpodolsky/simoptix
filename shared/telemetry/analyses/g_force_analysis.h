// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// GForceAnalysis: the force that the driver feels (telemetry_data.h, GForce), from the car's samples in
// their order: the acceleration turned into the felt force, smoothed, and the highest value in each
// direction since the driving session started.
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory or the clock.
#pragma once

#include "shared/telemetry/telemetry_data.h"

class GForceAnalysis {
public:
    // The felt force after `sample`, the next sample of the car.
    GForce Step(const CarSample& sample);

private:
    bool hasValue_ = false;
    double lastT_ = 0;      // performance-counter seconds of the last sample
    unsigned session_ = 0;  // the driving session of the last sample: a new one resets the highest values
    GForce value_ = {};
};
