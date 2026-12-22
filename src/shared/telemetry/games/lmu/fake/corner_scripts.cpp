// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

#include <cmath>
#include <iterator>
#include <vector>

#include "shared/telemetry/analyses/corner_analysis.h"

namespace {

    constexpr double kPi = 3.14159265358979323846;
    constexpr double kL = kScriptLiftS;  // the lift, seconds into each script
    constexpr double kStep = 0.001;      // a pedal's step: two keys this far apart
    constexpr double kStraight = 60;     // m/s, on the straights
    constexpr double kLapStraightS = 5;  // the laps' last straight, to the line, at the speeds of lap 1
    // After the last lap, the car leaves the track this long after the line. The new lap ends the last
    // zone, and a lap with no corners would make false best passes.
    constexpr double kLeaveS = 1;

    struct Key {
        double t, v;
    };
    using Channel = std::vector<Key>;

    // One script: its length and its channels, with seconds from its start.
    struct Script {
        const char* name;
        double length;
        Channel speed;      // m/s
        Channel use;        // the share of the grip
        Channel angle;      // degrees: 0 braking, 90 cornering, 180 accelerating
        Channel throttle;   // 0-1
        Channel brake;      // 0-1
        Channel steering;   // 0-1, of full lock to the corner's side
        Channel frontSlip;  // degrees, to the corner's side
        Channel rearSlip;
        Channel offRoad;  // 1: the wheels are off the road
        int lap = 0;      // the lap that the script is in: 0 for the corner scripts, which have no track
    };

    double At(const Channel& c, double t) {
        if (c.empty()) {
            return 0;
        }
        if (t <= c.front().t) {
            return c.front().v;
        }
        for (size_t i = 1; i < c.size(); i++) {
            if (t <= c[i].t) {
                const Key& a = c[i - 1];
                const Key& b = c[i];
                return b.t > a.t ? a.v + (b.v - a.v) * (t - a.t) / (b.t - a.t) : b.v;
            }
        }
        return c.back().v;
    }

    // The integral of `c` from 0 to `t`: the distance, for the speed.
    double Integral(const Channel& c, double t) {
        if (c.empty() || t <= 0) {
            return 0;
        }

        double sum = 0, from = 0;
        for (const Key& k : c) {
            if (k.t <= from) {
                continue;
            }
            const double to = std::min(k.t, t);
            sum += 0.5 * (At(c, from) + At(c, to)) * (to - from);
            from = to;
            if (from >= t) {
                return sum;
            }
        }
        return sum + c.back().v * (t - from);
    }

    // The corner at the limit, which the others change: the lift at kL, the brake to kL + 1.4, the turn-in
    // to kL + 2, the slowest point at kL + 2.6, the throttle from kL + 2.8, full throttle at kL + 4. The
    // corner ends just after, as the G falls, and the analysis closes it 1.5 s after full throttle, before
    // the next script's lift.
    Script AtLimit() {
        Script s;
        s.name = "at the limit";
        s.length = 7;
        s.speed = {
            {0, kStraight},
            {kL, kStraight},
            {kL + 1.4, 38},
            {kScriptSlowestS, 34},
            {kL + 4, 42},
            {7, kStraight}
        };
        s.use = {{0, 0.1}, {kL, 0.1}, {kL + 0.3, 0.93}, {kL + 4, 0.93}, {kL + 4.6, 0.3}, {7, 0.1}};
        s.angle = {
            {0, 180},
            {kL, 180},
            {kL + kStep, 0},
            {kL + 1.4, 0},
            {kL + 2, 90},
            {kL + 2.8, 90},
            {kL + 4, 150},
            {kL + 4.6, 180},
            {7, 180}
        };
        s.throttle =
            {{0, 1}, {kL, 1}, {kL + kStep, 0}, {kL + 2.8, 0}, {kL + 4 - kStep, 0.9}, {kL + 4, 1}, {7, 1}};
        s.brake = {{0, 0}, {kL, 0}, {kL + kStep, 0.9}, {kL + 1.4, 0.9}, {kL + 2.4, 0}, {7, 0}};
        s.steering =
            {{0, 0}, {kL + 1.4, 0}, {kL + 2, 0.4}, {kL + 2.8, 0.4}, {kL + 4, 0.15}, {kL + 4.6, 0.05}, {7, 0}};
        s.frontSlip = {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 2}, {kL + 4, 2}, {kL + 4.6, 0.5}, {7, 0}};
        s.rearSlip = {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 1.8}, {kL + 4, 1.8}, {kL + 4.6, 0.5}, {7, 0}};
        s.offRoad = {{0, 0}};
        return s;
    }

    // Under the limit in one stage: the grip use down to 0.6 from `from` to `to`.
    Channel UseDip(double from, double to) {
        return {
            {0, 0.1},
            {kL, 0.1},
            {kL + 0.3, 0.93},
            {from - 0.1, 0.93},
            {from, 0.6},
            {to, 0.6},
            {to + 0.1, 0.93},
            {kL + 4, 0.93},
            {kL + 4.6, 0.3},
            {7, 0.1}
        };
    }

    // An axle's slip angle: as at the limit, with `slip` degrees from `from` to `to`, and `rest` degrees
    // in the rest of the corner.
    Channel Slip(double rest, double from, double to, double slip) {
        return {
            {0, 0},
            {kL + 1.4, 0.5},
            {kL + 2, rest},
            {from - 0.1, rest},
            {from, slip},
            {to, slip},
            {to + 0.1, rest},
            {kL + 4, rest},
            {kL + 4.6, 0.5},
            {7, 0}
        };
    }

    // The slowest point later, at kL + 3, for a longer entry.
    Channel LateSlowest() {
        return {{0, kStraight}, {kL, kStraight}, {kL + 1.4, 38}, {kL + 3, 34}, {kL + 4, 42}, {7, kStraight}};
    }

    void AddLaps(std::vector<Script>* all);

    std::vector<Script> MakeScripts() {
        std::vector<Script> all;

        all.push_back(AtLimit());

        Script s = AtLimit();
        s.name = "spare grip under braking";
        s.use = {
            {0, 0.1},
            {kL, 0.1},
            {kL + 0.2, 0.6},
            {kL + 1.2, 0.6},
            {kL + 1.4, 0.93},
            {kL + 4, 0.93},
            {kL + 4.6, 0.3},
            {7, 0.1}
        };
        all.push_back(s);

        s = AtLimit();
        s.name = "spare grip on entry";
        s.speed = LateSlowest();
        s.use = UseDip(kL + 2.05, kL + 2.85);
        all.push_back(s);

        // A short lift: the throttle off for 0.3 s, which is no corner.
        s = AtLimit();
        s.name = "a short lift";
        s.speed = {{0, kStraight}, {7, kStraight}};
        s.use = {{0, 0.1}, {kL, 0.1}, {kL + 0.1, 0.7}, {kL + 0.5, 0.7}, {kL + 0.7, 0.1}, {7, 0.1}};
        s.angle = {{0, 90}};
        s.throttle = {{0, 1}, {kL, 1}, {kL + kStep, 0}, {kL + 0.3, 0}, {kL + 0.3 + kStep, 1}, {7, 1}};
        s.brake = {{0, 0}};
        s.steering = {{0, 0}, {kL, 0}, {kL + 0.1, 0.3}, {kL + 0.5, 0.3}, {kL + 0.7, 0}, {7, 0}};
        s.frontSlip = s.rearSlip = {{0, 0}, {kL, 0}, {kL + 0.1, 1}, {kL + 0.5, 1}, {kL + 0.7, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.name = "understeer on entry";
        s.speed = LateSlowest();
        s.use = UseDip(kL + 2.05, kL + 2.85);
        s.frontSlip =
            {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 4.5}, {kL + 3, 4.5}, {kL + 4, 2}, {kL + 4.6, 0.5}, {7, 0}};
        s.rearSlip =
            {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 1.5}, {kL + 3, 1.5}, {kL + 4, 1.8}, {kL + 4.6, 0.5}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.name = "spare grip on exit";
        s.use = UseDip(kL + 2.9, kL + 3.8);
        all.push_back(s);

        // Understeer on exit, with the brake still on at the slowest point.
        s = AtLimit();
        s.name = "understeer on exit, braking";
        s.use = UseDip(kL + 2.9, kL + 3.8);
        s.frontSlip = Slip(2, kL + 2.6, kL + 4, 4.5);
        s.rearSlip = Slip(1.8, kL + 2.6, kL + 4, 1.5);
        s.brake =
            {{0, 0}, {kL, 0}, {kL + kStep, 0.9}, {kL + 1.4, 0.9}, {kL + 2.6, 0.2}, {kL + 2.7, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.name = "understeer on exit";
        s.use = UseDip(kL + 2.9, kL + 3.8);
        s.frontSlip = Slip(2, kL + 2.6, kL + 4, 4.5);
        s.rearSlip = Slip(1.8, kL + 2.6, kL + 4, 1.5);
        all.push_back(s);

        // A lift with little lateral G, which is no corner.
        s = AtLimit();
        s.name = "low G";
        s.speed = {{0, kStraight}, {kL, kStraight}, {kL + 1, 50}, {kL + 3, 50}, {7, kStraight}};
        s.use = {{0, 0.1}, {kL, 0.1}, {kL + 0.5, 0.3}, {kL + 2.5, 0.3}, {kL + 3, 0.1}, {7, 0.1}};
        s.angle = {{0, 90}};
        s.throttle = {{0, 1}, {kL, 1}, {kL + kStep, 0}, {kL + 3, 0}, {kL + 3 + kStep, 1}, {7, 1}};
        s.brake = {{0, 0}};
        s.steering = {{0, 0}, {kL, 0}, {kL + 0.5, 0.1}, {kL + 2.5, 0.1}, {kL + 3, 0}, {7, 0}};
        s.frontSlip = s.rearSlip = {{0, 0}, {kL, 0}, {kL + 0.5, 0.5}, {kL + 2.5, 0.5}, {kL + 3, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.name = "front slide on entry";
        s.frontSlip = Slip(2, kL + 2, kL + 2.5, 7.5);
        all.push_back(s);

        s = AtLimit();
        s.name = "front slide on exit";
        s.frontSlip = Slip(2, kL + 3, kL + 3.6, 7.5);
        all.push_back(s);

        s = AtLimit();
        s.name = "rear slide under braking";
        s.rearSlip = {
            {0, 0},
            {kL + 0.5, 0},
            {kL + 0.6, 7.5},
            {kL + 1.2, 7.5},
            {kL + 1.3, 0.5},
            {kL + 1.4, 0.5},
            {kL + 2, 1.8},
            {kL + 4, 1.8},
            {kL + 4.6, 0.5},
            {7, 0}
        };
        all.push_back(s);

        s = AtLimit();
        s.name = "rear slide on exit";
        s.rearSlip = Slip(1.8, kL + 3, kL + 3.6, 7.5);
        all.push_back(s);

        // The rear at 4.5 degrees, below the slide's 6, but 2.5 above the front: it breaks away.
        s = AtLimit();
        s.name = "rear breaks away on exit";
        s.rearSlip = Slip(1.8, kL + 3, kL + 3.6, 4.5);
        all.push_back(s);

        s = AtLimit();
        s.name = "off road on exit";
        s.offRoad = {{0, 0}, {kL + 3, 0}, {kL + 3 + kStep, 1}, {kL + 3.6, 1}, {kL + 3.6 + kStep, 0}, {7, 0}};
        all.push_back(s);

        // Two lifts 0.6 s apart, with the lateral G below the exit's between them: one corner, which ends at
        // the first full throttle and goes on at the second lift. Its time holds both lifts.
        s = AtLimit();
        s.name = "two lifts, one corner";
        s.length = 9;
        s.speed = {
            {0, kStraight},
            {kL, kStraight},
            {kL + 1.4, 40},
            {kL + 2, 38},
            {kL + 2.6, 39},
            {kL + 3.5, 35},
            {kL + 5, 42},
            {9, kStraight}
        };
        s.use = {
            {0, 0.1},
            {kL, 0.1},
            {kL + 0.3, 0.93},
            {kL + 2, 0.93},
            {kL + 2.15, 0.25},
            {kL + 2.6, 0.25},
            {kL + 2.8, 0.93},
            {kL + 5, 0.93},
            {kL + 5.6, 0.3},
            {9, 0.1}
        };
        s.angle = {
            {0, 180},
            {kL, 180},
            {kL + kStep, 0},
            {kL + 1.4, 0},
            {kL + 2, 90},
            {kL + 3.8, 90},
            {kL + 5, 150},
            {kL + 5.6, 180},
            {9, 180}
        };
        s.throttle = {
            {0, 1},
            {kL, 1},
            {kL + kStep, 0},
            {kL + 2, 0},
            {kL + 2 + kStep, 1},
            {kL + 2.6, 1},
            {kL + 2.6 + kStep, 0},
            {kL + 3.8, 0},
            {kL + 5 - kStep, 0.9},
            {kL + 5, 1},
            {9, 1}
        };
        s.brake = {{0, 0}, {kL, 0}, {kL + kStep, 0.9}, {kL + 1.4, 0.9}, {kL + 2, 0}, {9, 0}};
        s.steering = {
            {0, 0},
            {kL + 1.4, 0},
            {kL + 2, 0.4},
            {kL + 2.1, 0.1},
            {kL + 2.6, 0.1},
            {kL + 2.8, 0.4},
            {kL + 3.8, 0.4},
            {kL + 5, 0.15},
            {kL + 5.6, 0.05},
            {9, 0}
        };
        s.frontSlip = {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 2}, {kL + 5, 2}, {kL + 5.6, 0.5}, {9, 0}};
        s.rearSlip = {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 1.8}, {kL + 5, 1.8}, {kL + 5.6, 0.5}, {9, 0}};
        all.push_back(s);

        // A chicane at full throttle: the lateral G crosses zero at kL + 4.3, and is below
        // the limit that ends a corner for less than the 0.5 s that end one. One corner, which ends after
        // the second part.
        s = AtLimit();
        s.name = "chicane at full throttle";
        s.length = 9;
        s.speed =
            {{0, kStraight}, {kL, kStraight}, {kL + 1.4, 38}, {kL + 2.6, 34}, {kL + 6.4, 45}, {9, kStraight}};
        s.use = {
            {0, 0.1},
            {kL, 0.1},
            {kL + 0.3, 0.93},
            {kL + 4, 0.93},
            {kL + 4.3, 0.3},
            {kL + 4.6, 0.93},
            {kL + 5.8, 0.93},
            {kL + 6.4, 0.3},
            {9, 0.1}
        };
        s.angle = {
            {0, 180},
            {kL, 180},
            {kL + kStep, 0},
            {kL + 1.4, 0},
            {kL + 2, 90},
            {kL + 2.8, 90},
            {kL + 4, 150},
            {kL + 4.3, 180},
            {kL + 4.6, 250},
            {kL + 5.8, 250},
            {kL + 6.4, 180},
            {9, 180}
        };
        s.steering = {
            {0, 0},
            {kL + 1.4, 0},
            {kL + 2, 0.4},
            {kL + 2.8, 0.4},
            {kL + 4, 0.15},
            {kL + 4.3, 0},
            {kL + 4.6, -0.3},
            {kL + 5.8, -0.3},
            {kL + 6.4, 0},
            {9, 0}
        };
        s.frontSlip = {
            {0, 0},
            {kL + 1.4, 0.5},
            {kL + 2, 2},
            {kL + 4, 2},
            {kL + 4.3, 0},
            {kL + 4.6, -2},
            {kL + 5.8, -2},
            {kL + 6.4, 0},
            {9, 0}
        };
        s.rearSlip = {
            {0, 0},
            {kL + 1.4, 0.5},
            {kL + 2, 1.8},
            {kL + 4, 1.8},
            {kL + 4.3, 0},
            {kL + 4.6, -1.8},
            {kL + 5.8, -1.8},
            {kL + 6.4, 0},
            {9, 0}
        };
        all.push_back(s);

        AddLaps(&all);
        return all;
    }

    // The laps' second corner: at the limit, with its slowest speed `slowest` m/s.
    Script LapCorner(double slowest) {
        Script s = AtLimit();
        s.speed = {
            {0, kStraight},
            {kL, kStraight},
            {kL + 1.4, 38},
            {kScriptSlowestS, slowest},
            {kL + 4, 42},
            {7, kStraight}
        };
        return s;
    }

    // The slowest speed, m/s, of the second corner in `lap`, which counts from 1.
    double SlowestSpeed(unsigned lap) {
        static_assert(
            kSlowerPass.zone == 2 && kFasterPass.zone == 2,
            "the second corner is the one that changes"
        );

        if (lap == kSlowerPass.lap) {
            return 31;
        }

        if (lap == kFasterPass.lap) {
            return 37;
        }

        return 34;
    }

    // The laps after the corner scripts (corner_scripts.h).
    void AddLaps(std::vector<Script>* all) {
        static const char* const kNames[kScriptLaps][kScriptZones] = {
            {"lap 1: first corner", "lap 1: second corner", "lap 1: third corner"},
            {"lap 2: first corner", "lap 2: second corner, slower", "lap 2: third corner"},
            {"lap 3: first corner", "lap 3: second corner, faster", "lap 3: third corner"},
        };

        const Script first = AtLimit();
        const double length = Integral(first.speed, first.length) * 2
                              + Integral(LapCorner(SlowestSpeed(1)).speed, first.length)
                              + kLapStraightS * kStraight;

        for (unsigned lap = 1; lap <= kScriptLaps; lap++) {
            Script corners[kScriptZones] = {AtLimit(), LapCorner(SlowestSpeed(lap)), AtLimit()};
            double distance = 0;

            for (unsigned i = 0; i < kScriptZones; i++) {
                corners[i].name = kNames[lap - 1][i];
                corners[i].lap = static_cast<int>(lap);
                distance += Integral(corners[i].speed, corners[i].length);
            }

            // The last corner goes on to the line on the straight.
            corners[kScriptZones - 1].length += (length - distance) / kStraight;
            all->insert(all->end(), std::begin(corners), std::end(corners));
        }
    }

    // Where each script is: its start in the run, and its lap's start and its distance from the line there.
    struct Place {
        double start, lapStart, distance;
    };

    struct Run {
        std::vector<Script> scripts;
        std::vector<Place> places;
        double end, trackLength;  // the scripts' end in the run, and the laps' length
        int lastLap;
    };

    const Run& TheRun() {
        static const Run run = [] {
            Run r;
            r.scripts = MakeScripts();
            double start = kScriptLeadS, lapStart = 0, distance = 0;
            int lap = 0;

            for (const Script& s : r.scripts) {
                if (s.lap != lap) {
                    lap = s.lap;
                    lapStart = start;
                    distance = 0;
                }
                r.places.push_back({start, lapStart, distance});
                start += s.length;
                distance += Integral(s.speed, s.length);
            }

            r.end = start;
            r.trackLength = distance;
            r.lastLap = lap;
            return r;
        }();
        return run;
    }

    const std::vector<Script>& Scripts() {
        return TheRun().scripts;
    }

    // The car of script `s`, `t` seconds into it, turning left (side 1) or right (-1).
    ScriptSample Sample(const Script& s, double t, double side) {
        const double speed = At(s.speed, t);
        const double use = At(s.use, t);
        const double angle = At(s.angle, t) * kPi / 180;
        const double braking = std::cos(angle), lateral = std::sin(angle);
        const double forwardLimit = braking > 0 ? BrakingLimitG(speed) : LateralLimitG(speed);

        ScriptSample out = {};
        DemoSample& car = out.car;
        car.speed = speed;
        car.longitudinalG = use * forwardLimit * braking;
        car.lateralG = side * use * LateralLimitG(speed) * lateral;
        car.throttle = At(s.throttle, t);
        car.brake = At(s.brake, t);
        car.steering = -side * At(s.steering, t);  // -1 is full lock left
        car.frontSlip = side * At(s.frontSlip, t);
        car.rearSlip = side * At(s.rearSlip, t);
        out.offRoad = At(s.offRoad, t) > 0.5;
        return out;
    }

}

size_t CornerScriptCount() {
    return Scripts().size();
}

const char* CornerScriptName(size_t i) {
    return Scripts()[i].name;
}

double CornerScriptStart(size_t i) {
    double start = 0;
    for (size_t j = 0; j < i; j++) {
        start += Scripts()[j].length;
    }
    return start;
}

double CornerScriptLapsStart() {
    const size_t first = CornerScriptCount() - kScriptLaps * kScriptZones;

    return kScriptLeadS + CornerScriptStart(first);
}

ScriptSample CornerScriptsAt(double t) {
    const Run& run = TheRun();

    for (size_t i = 0; t >= kScriptLeadS && i < run.scripts.size(); i++) {
        const Script& s = run.scripts[i];
        const Place& p = run.places[i];

        if (t < p.start + s.length) {
            ScriptSample out = Sample(s, t - p.start, i % 2 == 0 ? 1 : -1);
            if (s.lap > 0) {
                out.lap = s.lap;
                out.lapStart = p.lapStart;
                out.lapDistance = p.distance + Integral(s.speed, t - p.start);
                out.trackLength = run.trackLength;
            }
            return out;
        }
    }

    // The straight before the scripts, and after them, with no track. Just after the scripts, it is in the
    // lap after the last, until the car leaves the track.
    ScriptSample straight = {};
    straight.car.speed = kStraight;
    straight.car.throttle = 1;
    if (t >= run.end && t < run.end + kLeaveS) {
        straight.lap = run.lastLap + 1;
        straight.lapStart = run.end;
        straight.lapDistance = kStraight * (t - run.end);
        straight.trackLength = run.trackLength;
    }
    return straight;
}
