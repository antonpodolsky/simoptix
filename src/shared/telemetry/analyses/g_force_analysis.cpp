// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/g_force_analysis.h"

#include <algorithm>
#include <cmath>

namespace {

    constexpr float kG = 9.80665f;

    // The time constant of the exponential filter, seconds: light, so that braking and turning show
    // at once, while the noise over kerbs is gone.
    constexpr float kSmoothingS = 0.080f;

}

GForce GForceAnalysis::Step(const CarSample& sample) {
    // The force pushes the driver against the acceleration: forward when the car accelerates backwards
    // (-x, braking), to the right when it accelerates left (+y, a left turn).
    const float forward = -sample.accel.x / kG, left = -sample.accel.y / kG;
    float fraction = 1;

    if (hasValue_) {
        fraction = 1 - std::exp(-static_cast<float>(sample.t - lastT_) / kSmoothingS);
    }

    value_.forward += fraction * (forward - value_.forward);
    value_.left += fraction * (left - value_.left);

    if (sample.session != session_) {
        session_ = sample.session;
        value_.maxForward = value_.maxBack = value_.maxLeft = value_.maxRight = 0;
    }

    hasValue_ = true;
    lastT_ = sample.t;
    value_.maxForward = std::max(value_.maxForward, value_.forward);
    value_.maxBack = std::max(value_.maxBack, -value_.forward);
    value_.maxLeft = std::max(value_.maxLeft, value_.left);
    value_.maxRight = std::max(value_.maxRight, -value_.left);

    return value_;
}
