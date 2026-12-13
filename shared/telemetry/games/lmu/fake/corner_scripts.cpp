// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "corner_scripts.h"

#include <cmath>
#include <vector>

#include "shared/telemetry/analyses/corner_analysis.h"

namespace {

    constexpr double kPi = 3.14159265358979323846;
    constexpr double kL = 1;          // the lift, seconds into each script
    constexpr double kStep = 0.001;   // a pedal's step: two keys this far apart
    constexpr double kStraight = 60;  // m/s, on the straights

    struct Key {
        double t, v;
    };
    using Channel = std::vector<Key>;

    // One script: its length and its channels, with seconds from its start.
    struct Script {
        ScriptExpected expected;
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

    // The corner at the limit, which the others change: the lift at kL, the brake to kL + 1.4, the turn-in
    // to kL + 2, the slowest point at kL + 2.6, the throttle from kL + 2.8, full throttle at kL + 4. The
    // corner ends just after, as the G falls, and the analysis closes it 1.5 s after full throttle, before
    // the next script's lift.
    Script AtLimit() {
        Script s;
        s.expected = {"at the limit", true, "At the limit", "", 0};
        s.length = 7;
        s.speed =
            {{0, kStraight}, {kL, kStraight}, {kL + 1.4, 38}, {kL + 2.6, 34}, {kL + 4, 42}, {7, kStraight}};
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

    std::vector<Script> MakeScripts() {
        std::vector<Script> all;

        all.push_back(AtLimit());

        Script s = AtLimit();
        s.expected =
            {"spare grip under braking", true, "Spare grip under braking", "Brake harder and shorter", 0};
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
        s.expected =
            {"spare grip on entry", true, "Spare grip on entry", "Turn in earlier, carry more speed", 0};
        s.speed = LateSlowest();
        s.use = UseDip(kL + 2.05, kL + 2.85);
        all.push_back(s);

        // A short lift: the throttle off for 0.3 s, which is no corner.
        s = AtLimit();
        s.expected = {"a short lift", false, "", "", 0};
        s.speed = {{0, kStraight}, {7, kStraight}};
        s.use = {{0, 0.1}, {kL, 0.1}, {kL + 0.1, 0.7}, {kL + 0.5, 0.7}, {kL + 0.7, 0.1}, {7, 0.1}};
        s.angle = {{0, 90}};
        s.throttle = {{0, 1}, {kL, 1}, {kL + kStep, 0}, {kL + 0.3, 0}, {kL + 0.3 + kStep, 1}, {7, 1}};
        s.brake = {{0, 0}};
        s.steering = {{0, 0}, {kL, 0}, {kL + 0.1, 0.3}, {kL + 0.5, 0.3}, {kL + 0.7, 0}, {7, 0}};
        s.frontSlip = s.rearSlip = {{0, 0}, {kL, 0}, {kL + 0.1, 1}, {kL + 0.5, 1}, {kL + 0.7, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.expected =
            {"understeer on entry", true, "Understeer on entry", "Less lock: the front is scrubbing", 0};
        s.speed = LateSlowest();
        s.use = UseDip(kL + 2.05, kL + 2.85);
        s.frontSlip =
            {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 4.5}, {kL + 3, 4.5}, {kL + 4, 2}, {kL + 4.6, 0.5}, {7, 0}};
        s.rearSlip =
            {{0, 0}, {kL + 1.4, 0.5}, {kL + 2, 1.5}, {kL + 3, 1.5}, {kL + 4, 1.8}, {kL + 4.6, 0.5}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.expected = {"spare grip on exit", true, "Spare grip on exit", "Full throttle sooner", 0};
        s.use = UseDip(kL + 2.9, kL + 3.8);
        all.push_back(s);

        // Understeer on exit, with the brake still on at the slowest point.
        s = AtLimit();
        s.expected = {
            "understeer on exit, braking",
            true,
            "Understeer on exit",
            "Brake off before the slowest point",
            0
        };
        s.use = UseDip(kL + 2.9, kL + 3.8);
        s.frontSlip = Slip(2, kL + 2.6, kL + 4, 4.5);
        s.rearSlip = Slip(1.8, kL + 2.6, kL + 4, 1.5);
        s.brake =
            {{0, 0}, {kL, 0}, {kL + kStep, 0.9}, {kL + 1.4, 0.9}, {kL + 2.6, 0.2}, {kL + 2.7, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.expected =
            {"understeer on exit", true, "Understeer on exit", "Rotate the car, then full throttle", 0};
        s.use = UseDip(kL + 2.9, kL + 3.8);
        s.frontSlip = Slip(2, kL + 2.6, kL + 4, 4.5);
        s.rearSlip = Slip(1.8, kL + 2.6, kL + 4, 1.5);
        all.push_back(s);

        // A lift with little lateral G, which is no corner.
        s = AtLimit();
        s.expected = {"low G", false, "", "", 0};
        s.speed = {{0, kStraight}, {kL, kStraight}, {kL + 1, 50}, {kL + 3, 50}, {7, kStraight}};
        s.use = {{0, 0.1}, {kL, 0.1}, {kL + 0.5, 0.3}, {kL + 2.5, 0.3}, {kL + 3, 0.1}, {7, 0.1}};
        s.angle = {{0, 90}};
        s.throttle = {{0, 1}, {kL, 1}, {kL + kStep, 0}, {kL + 3, 0}, {kL + 3 + kStep, 1}, {7, 1}};
        s.brake = {{0, 0}};
        s.steering = {{0, 0}, {kL, 0}, {kL + 0.5, 0.1}, {kL + 2.5, 0.1}, {kL + 3, 0}, {7, 0}};
        s.frontSlip = s.rearSlip = {{0, 0}, {kL, 0}, {kL + 0.5, 0.5}, {kL + 2.5, 0.5}, {kL + 3, 0}, {7, 0}};
        all.push_back(s);

        s = AtLimit();
        s.expected =
            {"front slide on entry", true, "Front slide on entry", "Turn in slower, with less lock", 0};
        s.frontSlip = Slip(2, kL + 2, kL + 2.5, 7.5);
        all.push_back(s);

        s = AtLimit();
        s.expected = {"front slide on exit", true, "Front slide on exit", "Less lock before the throttle", 0};
        s.frontSlip = Slip(2, kL + 3, kL + 3.6, 7.5);
        all.push_back(s);

        s = AtLimit();
        s.expected = {
            "rear slide under braking",
            true,
            "Rear slide under braking",
            "Release the brake more slowly",
            0
        };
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
        s.expected = {"rear slide on exit", true, "Rear slide on exit", "Less throttle, later", 0};
        s.rearSlip = Slip(1.8, kL + 3, kL + 3.6, 7.5);
        all.push_back(s);

        s = AtLimit();
        s.expected = {"off road on exit", true, "Off road on exit", "Less entry speed, or a later apex", 0};
        s.offRoad = {{0, 0}, {kL + 3, 0}, {kL + 3 + kStep, 1}, {kL + 3.6, 1}, {kL + 3.6 + kStep, 0}, {7, 0}};
        all.push_back(s);

        // Two lifts 0.6 s apart, with the lateral G below the exit's between them: one corner, which ends at
        // the first full throttle and goes on at the second lift. Its time holds both lifts.
        s = AtLimit();
        s.expected = {"two lifts, one corner", true, "At the limit", "", 4.5f};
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

        return all;
    }

    const std::vector<Script>& Scripts() {
        static const std::vector<Script> scripts = MakeScripts();
        return scripts;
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

const ScriptExpected& CornerScriptExpected(size_t i) {
    return Scripts()[i].expected;
}

double CornerScriptStart(size_t i) {
    double start = 0;
    for (size_t j = 0; j < i; j++) {
        start += Scripts()[j].length;
    }
    return start;
}

ScriptSample CornerScriptsAt(double t) {
    const std::vector<Script>& scripts = Scripts();
    double start = kScriptLeadS;

    for (size_t i = 0; t >= kScriptLeadS && i < scripts.size(); i++) {
        if (t < start + scripts[i].length) {
            return Sample(scripts[i], t - start, i % 2 == 0 ? 1 : -1);
        }
        start += scripts[i].length;
    }

    // The straight before and after the scripts.
    ScriptSample straight = {};
    straight.car.speed = kStraight;
    straight.car.throttle = 1;
    return straight;
}
