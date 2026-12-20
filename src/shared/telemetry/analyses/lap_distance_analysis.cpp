// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/lap_distance_analysis.h"

#include <algorithm>
#include <cmath>

namespace {

    constexpr double kGapS = 0.5;    // a gap this long between samples: the distance is lost
    constexpr float kMaxJump = 100;  // m: a new value farther than this from the distance
    constexpr int kTakenAfter = 3;   // ignored values in a row that are taken all the same

}

LapDistance LapDistanceAnalysis::Step(const CarSample& sample) {
    const bool newSession = !hasSample_ || sample.session != session_;

    if (newSession || sample.t - lastT_ > kGapS) {
        // A new driving session, or the samples stopped: the distance is known again at the game's next
        // value.
        value_ = {};
        session_ = sample.session;
        lap_ = sample.lap;
        gameDistance_ = sample.lapDistance;
        ignored_ = 0;
    } else {
        const double speed = std::hypot(
            static_cast<double>(sample.velocity.x),
            static_cast<double>(sample.velocity.y)
        );

        if (sample.lap != lap_) {
            // The line: the distance from it, at the speed now.
            lap_ = sample.lap;
            value_.known = true;
            value_.distance = static_cast<float>(speed * std::max(0.0, sample.t - sample.lapStart));
        } else {
            value_.distance += static_cast<float>(speed * (sample.t - lastT_));
        }

        if (sample.lapDistance != gameDistance_) {
            gameDistance_ = sample.lapDistance;
            const bool near = std::abs(sample.lapDistance - value_.distance) <= kMaxJump;

            if (!value_.known || near || ++ignored_ >= kTakenAfter) {
                value_.known = true;
                value_.distance = sample.lapDistance;
                ignored_ = 0;
            }
        }
    }

    hasSample_ = true;
    lastT_ = sample.t;
    return value_;
}
