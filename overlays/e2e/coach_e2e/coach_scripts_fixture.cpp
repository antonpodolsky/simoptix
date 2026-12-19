// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_scripts_fixture.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include "overlays/coach/coach_view.h"
#include "overlays/coach/coach_voice.h"
#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/games/lmu/lmu_convert.h"

namespace {

    constexpr double kG = 9.80665, kPi = 3.14159265358979323846;

    // The run goes on past the line after the last lap, where no zone pass may come.
    constexpr double kAfterS = 15;

    // The fake LMU publishes 100 samples a second, and the lap distance with every 20th.
    constexpr double kStepS = 0.01;
    constexpr int kDistanceSteps = 20;

    // The sample at `t` as the fake LMU publishes it (lmu_fake.cpp, PublishStep) and the reader converts it
    // (lmu_convert.h).
    CarSample SampleOf(double t, const ScriptSample& s, double lapDistance) {
        CarSample car = {};
        car.t = t;
        car.session = 1;
        car.accel = CarVectorFromLmu(s.car.lateralG * kG, 0, s.car.longitudinalG * kG);
        car.velocity = CarVectorFromLmu(0, 0, -s.car.speed);
        car.throttle = static_cast<float>(s.car.throttle);
        car.brake = static_cast<float>(s.car.brake);
        car.steering = static_cast<float>(s.car.steering);
        car.lap = s.lap;
        car.lapStart = s.lapStart;
        car.lapDistance = static_cast<float>(lapDistance);
        car.trackLength = static_cast<float>(s.trackLength);

        for (int w = 0; w < 4; w++) {
            const double slip = (w < 2 ? s.car.frontSlip : s.car.rearSlip) * kPi / 180;
            const double sideways = -s.car.speed * std::tan(slip);
            car.wheels[w] = CarWheelFromLmu(-s.car.speed, sideways, s.offRoad ? 2 : 0);
        }

        return car;
    }

    // The overlay's line for a closed corner (coach_source.cpp, LogCorner).
    std::string CornerLine(const CornerData& c) {
        char verdict[96], line[192];
        VerdictText(c, verdict, sizeof(verdict));

        snprintf(
            line,
            sizeof(line),
            "%s%u: %.2f s, under %.2f s, over %.2f s: %s\n",
            kCornerLine,
            c.corner,
            c.time,
            c.under,
            c.over,
            verdict
        );

        return line;
    }

    // The overlay's lines for a zone pass (coach_source.cpp, LogPass and SpeakPass).
    std::string PassLines(const CornerData& c) {
        char text[192];
        PassText(c.pass, text, sizeof(text));
        std::string lines = std::string("Coach Overlay: ") + text + "\n";

        if (VoiceLine(c.pass, c.ended ? &c : nullptr, text, sizeof(text))) {
            lines += std::string(kSpokenLine) + text + "\n";
        }

        return lines;
    }

}

CoachLog CoachScriptsTest::RunScripts() const {
    const double end = kScriptLeadS + CornerScriptStart(CornerScriptCount()) + kAfterS;
    const auto analyses = std::make_unique<CarAnalyses>();  // about 1 MB: not on the stack
    unsigned lastCorner = 0, lastPass = 0;
    double lapDistance = 0;
    std::string log;

    for (int i = 0; i * kStepS < end; i++) {
        const double t = i * kStepS;
        const ScriptSample sample = CornerScriptsAt(t);

        if (i % kDistanceSteps == 0) {
            lapDistance = sample.lapDistance;
        }

        const CornerData c = analyses->Step(SampleOf(t, sample, lapDistance), kTelemetryCorner).corner;

        if (c.closed && c.corner != lastCorner) {
            lastCorner = c.corner;
            log += CornerLine(c);
        }

        if (c.pass.count != lastPass) {
            lastPass = c.pass.count;
            log += PassLines(c);
        }
    }

    return ReadCoachLog(log);
}
