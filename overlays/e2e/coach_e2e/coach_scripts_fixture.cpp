// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_scripts_fixture.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "overlays/coach/coach_view.h"
#include "overlays/coach/coach_voice.h"
#include "overlays/coach/new_passes.h"
#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/games/lmu/lmu_convert.h"

namespace {

    // The corner data of the sample at `t`.
    struct CornerSample {
        double t;
        CornerData corner;
    };

    constexpr double kG = 9.80665, kPi = 3.14159265358979323846;

    // The run goes on past the line after the last lap, where no zone pass may come.
    constexpr double kAfterS = 15;

    // How long before and after the end of a pass OBS hides the overlay: less than the 10 s of samples that
    // the telemetry keeps, so the overlay reads all of them when OBS shows it again.
    constexpr double kHiddenBeforeS = 1, kHiddenAfterS = 3;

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

        if (VoiceLine(corner.pass, corner.ended ? &corner : nullptr, text, sizeof(text))) {
            lines += std::string(kSpokenLine) + text + "\n";
        }

        return lines;
    }

    // Returns the corner data of each sample of the scripts.
    std::vector<CornerSample> AnalyseScripts() {
        const double end = kScriptLeadS + CornerScriptStart(CornerScriptCount()) + kAfterS;
        const auto analyses = std::make_unique<CarAnalyses>();  // about 1 MB: not on the stack
        std::vector<CornerSample> samples;
        double lapDistance = 0;

        for (int i = 0; i * kScriptStepS < end; i++) {
            const double t = i * kScriptStepS;
            const ScriptSample sample = CornerScriptsAt(t);

            if (i % kScriptDistanceSteps == 0) {
                lapDistance = sample.lapDistance;
            }

            const CarSample car = SampleOf(t, sample, lapDistance);
            samples.push_back({t, analyses->Step(car, kTelemetryCorner).corner});
        }

        return samples;
    }

    // Returns the moment that the zone pass with the place `index` (from 0) ends at, or 0 if none does.
    double PassEnd(const std::vector<CornerSample>& samples, size_t index) {
        for (const CornerSample& sample : samples) {
            if (sample.corner.pass.count == index + 1) {
                return sample.t;
            }
        }

        return 0;
    }

    // Returns the lines of an overlay that OBS hides at the moment `hiddenAt` and shows again at `shownAt`,
    // while another overlay keeps the reader on the corner data. When OBS shows the overlay again, it reads
    // the samples since its last read (coach_source.cpp, ReadCorner).
    CoachLog LogOf(const std::vector<CornerSample>& samples, double hiddenAt, double shownAt) {
        NewPasses passes;
        unsigned lastCorner = 0;
        bool hidden = false;
        std::string log;

        for (const CornerSample& sample : samples) {
            if (!hidden && sample.t >= hiddenAt) {
                hidden = true;
                passes.StartAt(shownAt);
            }

            const CornerData& corner = sample.corner;

            if (corner.closed && corner.corner != lastCorner) {
                lastCorner = corner.corner;
                log += CornerLine(corner);
            }

            if (passes.Read(sample.t, corner.pass)) {
                log += PassLines(corner);
            }
        }

        return ReadCoachLog(log);
    }

}

CoachLog CoachScriptsTest::RunScripts() const {
    const std::vector<CornerSample> samples = AnalyseScripts();
    const double end = samples.back().t;

    return LogOf(samples, end, end);
}

CoachLog CoachScriptsTest::RunScriptsHiddenAtEndOf(ScriptPass pass) const {
    const std::vector<CornerSample> samples = AnalyseScripts();
    const double end = PassEnd(samples, ScriptPassIndex(pass));

    return LogOf(samples, end - kHiddenBeforeS, end + kHiddenAfterS);
}
