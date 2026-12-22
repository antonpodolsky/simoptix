// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_scripts_fixture.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "overlays/coach/coach_reports.h"
#include "overlays/coach/coach_view.h"
#include "overlays/coach/coach_voice.h"
#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/games/lmu/lmu_convert.h"

namespace {

    // The corner data of the sample at `t`.
    struct CornerSample {
        double t;
        unsigned session;
        CornerData corner;
    };

    constexpr double kG = 9.80665, kPi = 3.14159265358979323846;

    // The run goes on past the line after the last lap, where no zone pass may come.
    constexpr double kAfterS = 15;

    // How long before and after the end of a pass OBS hides the overlay: less than the 10 s of samples that
    // the telemetry keeps, so the overlay reads all of them when OBS shows it again.
    constexpr double kHiddenBeforeS = 1, kHiddenAfterS = 3;

    // This share of a corner's lateral G: under the limit, so that the corner's verdict has an action, but
    // enough G for the corner to count.
    constexpr double kUnderShare = 0.7;

    // The brakes go on this long before a corner's start: on the straight, before the zone starts.
    constexpr double kBrakesBeforeS = 1;
    constexpr double kThrottleTouchS = 0.2;
    constexpr double kSlowStartS = 0.3, kSlowStartSpeed = 10;  // m/s
    constexpr double kStopS = 2;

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
        char text[kCoachTextSize];
        CornerText(corner, text, sizeof(text));

        return std::string(kOverlayLine) + text + "\n";
    }

    // The overlay's line for a zone pass, and its voice line if it has one (coach_source.cpp, LogPass and
    // SpeakPass). `corner`: the corner that the pass goes with, or null.
    std::string PassLines(const ZonePass& pass, const CornerData* corner) {
        char text[kCoachTextSize];
        PassText(pass, text, sizeof(text));
        std::string lines = std::string(kOverlayLine) + text + "\n";
        char voice[kVoiceLineSize];

        if (VoiceLine(pass, corner, voice, sizeof(voice))) {
            lines += std::string(kSpokenLine) + voice + "\n";
        }

        return lines;
    }

    // Returns the car at `t`.
    using Drive = std::function<ScriptSample(double t)>;

    // Changes the car of the sample at `t`, for a test that needs a lap that the scripts don't have.
    using CarChange = std::function<void(double t, DemoSample* car)>;

    // Returns the corner data of each sample of `drive`, for the length of the scripts.
    std::vector<CornerSample> Analyse(const Drive& drive) {
        const double end = kScriptLeadS + CornerScriptStart(CornerScriptCount()) + kAfterS;
        const auto analyses = std::make_unique<CarAnalyses>();  // about 1 MB: not on the stack
        std::vector<CornerSample> samples;
        double lapDistance = 0;

        for (int i = 0; i * kScriptStepS < end; i++) {
            const double t = i * kScriptStepS;
            const ScriptSample sample = drive(t);

            if (i % kScriptDistanceSteps == 0) {
                lapDistance = sample.lapDistance;
            }

            const CarSample car = SampleOf(t, sample, lapDistance);
            samples.push_back({t, car.session, analyses->Step(car, kTelemetryCorner).corner});
        }

        return samples;
    }

    // Returns the corner data of each sample of the scripts, after `change`.
    std::vector<CornerSample> AnalyseScripts(const CarChange& change) {
        return Analyse([&](double t) {
            ScriptSample sample = CornerScriptsAt(t);
            change(t, &sample.car);

            return sample;
        });
    }

    // The car at `t` in the scripts with a stop: it stands still from `from` on for kStopS, and then goes on.
    ScriptSample ScriptsWithStopAt(double from, double t) {
        if (t < from) {
            return CornerScriptsAt(t);
        }

        const bool stopped = t < from + kStopS;
        ScriptSample sample = CornerScriptsAt(stopped ? from : t - kStopS);

        if (stopped) {
            sample.car.speed = 0;
        }

        if (sample.lapStart > from) {
            sample.lapStart += kStopS;
        }

        return sample;
    }

    std::vector<CornerSample> AnalyseScripts() {
        return Analyse(CornerScriptsAt);
    }

    // Seconds from the start of the run to the start of the laps' corner that `pass` goes through.
    double CornerStart(ScriptPass pass) {
        const size_t first = CornerScriptCount() - kScriptLaps * kScriptZones;

        return kScriptLeadS + CornerScriptStart(first + ScriptPassIndex(pass));
    }

    // Finds the moment that the zone pass `index` (from 0) ends at. False if it never ends.
    bool FindPassEnd(const std::vector<CornerSample>& samples, size_t index, double* end) {
        for (const CornerSample& sample : samples) {
            if (sample.corner.pass.count == index + 1) {
                *end = sample.t;
                return true;
            }
        }

        return false;
    }

    // Returns the lines that the overlay writes as it reads the sample (coach_source.cpp, TakeSample).
    std::string LinesOf(const CornerSample& sample, CoachReports* reports) {
        const CoachReport report = reports->Read(sample.t, sample.session, sample.corner);
        std::string lines;

        if (report.passEnded) {
            lines += PassLines(sample.corner.pass, report.passHasCorner ? &sample.corner : nullptr);
        }

        if (report.cornerClosed) {
            lines += CornerLine(sample.corner);
        }

        return lines;
    }

    CoachLog LogOf(const std::vector<CornerSample>& samples) {
        CoachReports reports;
        std::string log;

        for (const CornerSample& sample : samples) {
            log += LinesOf(sample, &reports);
        }

        return ReadCoachLog(log);
    }

}

CoachLog CoachScriptsTest::RunScripts() const {
    return LogOf(AnalyseScripts());
}

CoachScriptsRun CoachScriptsTest::RunScriptsWithoutCornerIn(ScriptPass pass) const {
    const double start = CornerStart(pass);
    const double before = CornerStart({pass.lap, pass.zone - 1});
    const double after = CornerStart({pass.lap, pass.zone + 1});

    const std::vector<CornerSample> samples = AnalyseScripts([=](double t, DemoSample* car) {
        if (t >= before && t < start) {
            car->lateralG *= kUnderShare;
        } else if (t >= start && t < after) {
            car->lateralG = 0;
        }
    });

    const auto atStart = std::find_if(samples.begin(), samples.end(), [=](const CornerSample& s) {
        return s.t >= start;
    });
    CoachScriptsRun run;

    if (atStart == samples.end() || !atStart->corner.ended || atStart->corner.action == CornerAction::kNone) {
        run.error = "the corner before the zone has no verdict with an action";
        return run;
    }

    run.log = LogOf(samples);

    return run;
}

CoachLog CoachScriptsTest::RunScriptsBrakingBefore(ScriptPass pass) const {
    const double start = CornerStart(pass);

    return LogOf(AnalyseScripts([=](double t, DemoSample* car) {
        if (t >= start - kBrakesBeforeS && t < start + kScriptLiftS) {
            car->brake = 0.5;
        }
    }));
}

CoachLog CoachScriptsTest::RunScriptsWithThrottleTouchIn(ScriptPass pass) const {
    const double from = CornerStart(pass) + kScriptSlowestS;

    return LogOf(AnalyseScripts([=](double t, DemoSample* car) {
        if (t >= from && t < from + kThrottleTouchS) {
            car->throttle = 1;
        }
    }));
}

CoachLog CoachScriptsTest::RunScriptsWithoutFullThrottleIn(ScriptPass pass) const {
    const double from = CornerStart(pass) + kScriptSlowestS;
    const double to = CornerStart({pass.lap, pass.zone + 1}) + kScriptLiftS;

    return LogOf(AnalyseScripts([=](double t, DemoSample* car) {
        if (t >= from && t < to) {
            car->throttle = std::min(car->throttle, 0.9);
        }
    }));
}

CoachLog CoachScriptsTest::RunScriptsFromSlowStart() const {
    const double start = CornerScriptLapsStart();

    return LogOf(AnalyseScripts([=](double t, DemoSample* car) {
        if (t >= start && t < start + kSlowStartS) {
            car->speed = kSlowStartSpeed;
        }
    }));
}

CoachLog CoachScriptsTest::RunScriptsWithStopIn(ScriptPass pass) const {
    const double from = CornerStart(pass) + kScriptSlowestS;

    return LogOf(Analyse([=](double t) { return ScriptsWithStopAt(from, t); }));
}

CoachScriptsRun CoachScriptsTest::RunScriptsHiddenAtEndOf(ScriptPass pass) const {
    const std::vector<CornerSample> samples = AnalyseScripts();
    CoachScriptsRun run;
    double passEnd = 0;

    if (!FindPassEnd(samples, ScriptPassIndex(pass), &passEnd)) {
        run.error = "the zone pass never ended";
        return run;
    }

    // While another overlay keeps the reader on the corner data, the telemetry keeps the samples that the
    // hidden overlay doesn't read. When OBS shows it again, it reads them all (coach_source.cpp, Tick).
    CoachReports reports;
    bool hidden = false;
    std::string log;

    for (const CornerSample& sample : samples) {
        if (!hidden && sample.t >= passEnd - kHiddenBeforeS) {
            hidden = true;
            reports.StartAt(passEnd + kHiddenAfterS);
        }

        log += LinesOf(sample, &reports);
    }

    run.log = ReadCoachLog(log);

    return run;
}
