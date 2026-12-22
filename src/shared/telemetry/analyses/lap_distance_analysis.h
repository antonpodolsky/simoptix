// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// LapDistanceAnalysis: the car's distance along the lap at each sample (telemetry_data.h, LapDistance),
// from the car's samples in their order. A game can measure the distance less often than it sends samples
// (LMU: 5 times a second, telemetry_model.h). Each new value from the game is the distance at its sample
// (findings\telemetry.md, "The lap distance"). Between two values, the distance grows with the car's speed.
// At a new lap, the distance starts from the line, at the lap's start.
//
// A new value from the game that is more than 100 m from the distance is ignored: the last lap's value,
// which can stay until after the line. Three such values in a row are taken: the car was moved.
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory or the clock.
#pragma once

#include "shared/telemetry/telemetry_data.h"

class LapDistanceAnalysis {
public:
    // The distance after `sample`, the next sample of the car.
    LapDistance Step(const CarSample& sample);

private:
    bool hasSample_ = false;
    double lastT_ = 0;        // performance-counter seconds of the last sample
    unsigned session_ = 0;    // the driving session of the last sample
    int lap_ = 0;             // the lap of the last sample
    float gameDistance_ = 0;  // m, the game's last value
    int ignored_ = 0;         // the game's new values ignored in a row
    LapDistance value_ = {};
};
