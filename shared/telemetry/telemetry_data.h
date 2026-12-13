// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Telemetry data: the kinds of data that a telemetry user reads, and the car's data as the users read it.
// Each user states the kinds that it reads when it holds the telemetry (Telemetry::Acquire). The reader
// computes a kind only while at least one user reads it, once for all the users of both plugins
// (analyses\car_analyses.h), so no user computes data from the telemetry itself.
//
// Plain data and names: no game, OBS or Win32.
#pragma once

#include <cstdint>

#include "shared/telemetry/telemetry_model.h"

// The kinds of data, one bit each. A set of them is a TelemetryNeeds.
enum TelemetryData : uint32_t {
    kTelemetrySession = 1u << 0,  // the session (Telemetry::SessionAt)
    kTelemetryCar = 1u << 1,      // the car's samples, as the game publishes them (CarData::sample)
    kTelemetryGForce = 1u << 2,   // the force that the driver feels (CarData::gForce), computed
    // The game's full telemetry, written to a file (GameAdapter::SetFullTelemetry), not to the ring.
    kTelemetryFullFile = 1u << 3,
};

constexpr int kTelemetryDataKinds = 4;

// The kinds that the reader computes from the car's samples.
constexpr uint32_t kTelemetryComputed = kTelemetryGForce;

using TelemetryNeeds = uint32_t;  // a set of TelemetryData bits

// The force that the driver feels, in G, against the car's acceleration: forward when the car brakes, to
// the right when it turns left. In the car's axes (x forward, y left), lightly smoothed, because the raw
// acceleration is noisy over kerbs. With the highest value in each of the four directions since the
// driving session started, or since the reader started to compute it.
struct GForce {
    float forward, left;  // G: - backwards, - to the right
    float maxForward, maxBack, maxLeft, maxRight;
};

// One sample of the player's car, with the data computed from it.
struct CarData {
    CarSample sample;
    TelemetryNeeds computed;  // the computed kinds (kTelemetryComputed) that this sample has
    GForce gForce;            // if `computed` has kTelemetryGForce
};
