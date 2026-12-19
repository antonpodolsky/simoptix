// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_scripts_fixture.h"

#include <cmath>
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

    // The sample at `t` as the fake LMU publishes it (lmu_fake.cpp, PublishStep) and the reader converts it
    // (lmu_convert.h).
    CarSample SampleOf(double t, const ScriptSample& script, double lapDistance) {
        const DemoSample& played = script.car;
        CarSample car = {};
        car.t = t;
        car.session = 1;
        car.accel = CarVectorFromLmu(played.lateralG * kG, 0, played.longitudinalG * kG);
        car.velocity = CarVectorFromLmu(0, 0, -played.speed);
        car.throttle = static_cast<float>(played.throttle);
        car.brake = static_cast<float>(played.brake);
        car.steering = static_cast<float>(played.steering);
        car.lap = script.lap;
        car.lapStart = script.lapStart;
        car.lapDistance = static_cast<float>(lapDistance);
        car.trackLength = static_cast<float>(script.trackLength);

        for (int w = 0; w < 4; w++) {
            const double slip = (w < 2 ? played.frontSlip : played.rearSlip) * kPi / 180;
            const double sideways = -played.speed * std::tan(slip);
            car.wheels[w] = CarWheelFromLmu(-played.speed, sideways, script.offRoad ? kLmuGrass : 0);
        }

        return car;
    }

    // The overlay's line for a closed corner (coach_source.cpp, LogCorner).
    std::string CornerLine(const CornerData& corner) {
        char text[192];
        CornerText(corner, text, sizeof(text));

        return std::string(kOverlayLine) + text + "\n";
    }

    // The overlay's lines for a zone pass (coach_source.cpp, LogPass and SpeakPass).
    std::string PassLines(const CornerData& corner) {
        char text[192];
        PassText(corner.pass, text, sizeof(text));
        std::string lines = std::string(kOverlayLine) + text + "\n";
        char voice[kVoiceLineSize];

        if (VoiceLine(corner.pass, corner.ended ? &corner : nullptr, voice, sizeof(voice))) {
            lines += std::string(kSpokenLine) + voice + "\n";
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

    for (int i = 0; i * kScriptStepS < end; i++) {
        const double t = i * kScriptStepS;
        const ScriptSample sample = CornerScriptsAt(t);

        if (i % kScriptDistanceSteps == 0) {
            lapDistance = sample.lapDistance;
        }

        const CarSample car = SampleOf(t, sample, lapDistance);
        const CornerData corner = analyses->Step(car, kTelemetryCorner).corner;

        if (corner.closed && corner.corner != lastCorner) {
            lastCorner = corner.corner;
            log += CornerLine(corner);
        }

        if (corner.pass.count != lastPass) {
            lastPass = corner.pass.count;
            log += PassLines(corner);
        }
    }

    return ReadCoachLog(log);
}
