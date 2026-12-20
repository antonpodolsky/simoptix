// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/demo_lap.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

    constexpr double kG = 9.80665;
    constexpr double kStep = 0.01;  // seconds: LMU's 100 updates a second
    constexpr double kRadiansPerDegree = 3.14159265358979323846 / 180;

    // [s, lateral G, longitudinal G, brake, throttle], eased between keys. Full brake is held from 2.35 to
    // 3 s (the design's 0.95 eased up to 1 showed a full bar only for an instant).
    constexpr double kKeys[][5] = {
        {0, 0, -0.35, 0, 1},
        {2, 0.05, -0.3, 0, 1},
        {2.35, 0, 1.7, 1, 0},
        {3, 0.1, 2.62, 1, 0},
        {3.8, 0.9, 1.95, 0.6, 0},
        {4.6, 2.05, 0.7, 0.18, 0},
        {5.6, 2.32, 0.05, 0, 0.3},
        {6.4, 1.6, -0.42, 0, 0.85},
        {7.2, 0.4, -0.52, 0, 1},
        {8.2, -0.15, -0.3, 0, 1},
        {8.7, -0.2, 1.45, 0.8, 0},
        {9.4, -1.45, 0.95, 0.35, 0},
        {10.2, -2.08, -0.08, 0, 0.5},
        {11.2, -0.6, -0.46, 0, 1},
        {12, 0, -0.35, 0, 1}
    };

    constexpr int kKeyCount = sizeof(kKeys) / sizeof(kKeys[0]);

    constexpr double kStartSpeed = 70;  // m/s at the lap's start
    constexpr int kSpeedSteps = static_cast<int>(kDemoLapS / kStep);

    // Steering per unit of path curvature (1/m): a 2.6 m wheelbase and 17.5 degrees of wheel angle per
    // unit of steering, as a GT3 car in LMU.
    constexpr double kSteeringPerCurvature = 2.6 / 0.305;

    constexpr double kSlipPerG = 3.0 / 1.6;  // degrees of front slip angle per G of lateral G
    constexpr double kRearSlipShare = 0.85;  // the rear's slip angle against the front's

    // The keys at `t`, eased, without the road noise: [s, lateral G, longitudinal G, brake, throttle].
    void KeysAt(double t, double* out) {
        int i = 0;

        while (i < kKeyCount - 2 && kKeys[i + 1][0] <= t) {
            i++;
        }

        const double* fromKey = kKeys[i];
        const double* toKey = kKeys[i + 1];

        double fraction = (t - fromKey[0]) / (toKey[0] - fromKey[0]);

        fraction = fraction * fraction * (3 - 2 * fraction);

        for (int k = 0; k < 5; k++) {
            out[k] = fromKey[k] + (toKey[k] - fromKey[k]) * fraction;
        }
    }

    // The speed on each step of the lap, from the longitudinal G. The lap gains less speed than it loses,
    // so the difference is taken off evenly over the lap: the speed at its end is the speed at its start.
    struct SpeedTable {
        double speed[kSpeedSteps + 1];

        SpeedTable() {
            double keys[5];
            double v = kStartSpeed;

            speed[0] = v;

            for (int i = 0; i < kSpeedSteps; i++) {
                KeysAt((i + 0.5) * kStep, keys);
                v -= keys[2] * kG * kStep;
                speed[i + 1] = v;
            }

            const double drift = speed[kSpeedSteps] - kStartSpeed;

            for (int i = 0; i <= kSpeedSteps; i++) {
                speed[i] -= drift * i / kSpeedSteps;
            }
        }

        double At(double t) const {
            const double step = t / kStep;
            const int i = std::min(static_cast<int>(step), kSpeedSteps - 1);
            return speed[i] + (speed[i + 1] - speed[i]) * (step - i);
        }
    };

}

DemoSample DemoLapAt(double t) {
    static const SpeedTable speeds;

    t = std::fmod(std::fmod(t, kDemoLapS) + kDemoLapS, kDemoLapS);

    double keys[5];
    KeysAt(t, keys);

    const double roadNoise = 0.035 * std::sin(t * 21) + 0.025 * std::sin(t * 34 + 1);
    const double lateralG = keys[1] + roadNoise;
    const double speed = speeds.At(t);

    // A left turn: the lateral G is + (felt to the right), the car accelerates to the left, the steering
    // is to the left (-).
    const double curvature = keys[1] * kG / (speed * speed);
    const double steering = std::clamp(-curvature * kSteeringPerCurvature, -1.0, 1.0);
    const double frontSlip = lateralG * kSlipPerG;

    return {
        lateralG,
        keys[2] + 0.8 * roadNoise * std::cos(t * 13),
        keys[3],
        keys[4],
        t > 2.75 && t < 3.45,
        t > 6.05 && t < 6.85,
        speed,
        steering,
        frontSlip,
        frontSlip * kRearSlipShare
    };
}

size_t DemoSamples(double start, double since, double now, CarSample* out, size_t max) {
    since = std::max(since, now - 2);

    // The first grid step after `since`, then every step up to `now`. `since` is usually the last sample
    // written, on the grid: the tolerance keeps rounding (2.9999999 steps) from writing it again.
    double k = std::floor((since - start) / kStep + 1e-6) + 1;
    size_t n = 0;

    for (; n < max; n++, k++) {
        const double t = start + k * kStep;

        if (t > now) {
            break;
        }

        const DemoSample demo = DemoLapAt(t - start);
        CarSample& sample = out[n];

        memset(&sample, 0, sizeof(sample));

        sample.t = t;

        // Car axes: x forward, y left. A left turn accelerates the car left (+y) and pushes the driver
        // right; braking accelerates it backwards (-x) and pushes the driver forward.
        sample.accel.y = float(demo.lateralG * kG);
        sample.accel.x = float(-demo.longitudinalG * kG);

        sample.velocity.x = static_cast<float>(demo.speed);

        sample.brake = float(demo.brake);
        sample.throttle = float(demo.throttle);
        sample.steering = static_cast<float>(demo.steering);
        sample.absActive = demo.abs;
        sample.tcActive = demo.tc;

        // The contact patch slides to the right (-y) in a left turn.
        for (int w = 0; w < kWheels; w++) {
            const double slip = w < kRearLeft ? demo.frontSlip : demo.rearSlip;
            sample.wheels[w].forwardGroundSpeed = static_cast<float>(demo.speed);
            sample.wheels[w].leftGroundSpeed = static_cast<float>(
                -demo.speed * std::tan(slip * kRadiansPerDegree)
            );
        }

        sample.session = kDemoSession;
    }

    return n;
}
