// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CornerAnalysis: how each corner used the car's grip (telemetry_data.h, CornerData), from the car's
// samples in their order.
//
// Each moment is rated against the car's own grip, with no reference lap:
// - Over: an axle's slip angle above 2 times the tyre's peak slip angle, or a wheel off the road. The
//   rear also slides above 3.5 degrees, where its G falls, if it is 2 degrees more than the front's
//   toward the turn, or with opposite lock.
// - At the limit: 85 % of the grip or more.
// - Not rated: less, but a pedal is at its end (full throttle, full brake, ABS, TC) or the G changes
//   faster than 1.5 G/s: the load has to move before the G can.
// - Under: all other moments.
// Grip use is the G against an ellipse of the car's lateral and braking limits, which grow with v^2
// (downforce). The G and the speed are averages over 25 samples (0.25 s at 100 a second) centred on
// the moment, the slip angles over 11 samples (0.11 s). So a moment is rated 13 samples after it.
//
// A corner starts at the lift (throttle below 98 %) and counts once it has lasted 0.5 s and the lateral
// G has passed 0.8 G. It ends after full throttle, at the first moment of 0.5 s with the lateral G at
// 0.5 G or less: a chicane at full throttle is one corner.
// Two lifts less than 1.5 s apart are one corner, so a corner that ended starts again at such a lift.
// Under is counted up to full throttle, over up to the corner's end.
//
// The corner analysis adds each corner that it closes to its zones (corner_reference.h), which compare
// each pass through the stretch of track around a corner with the best pass. This needs the lap distance.
//
// The car's limits and its tyres' peak slip angle are fixed here: those of the GT3 car in the
// recordings (findings\telemetry.md). Learning them for each car isn't designed yet.
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory or the clock.
#pragma once

#include <algorithm>
#include <cstddef>

#include "shared/telemetry/analyses/corner_reference.h"
#include "shared/telemetry/telemetry_data.h"

// The car's grip limits at `speed` (m/s), in G: sideways, and braking. Accelerating, the car has its
// sideways limit.
double LateralLimitG(double speed);
double BrakingLimitG(double speed);

// A list with room for N items, kept in the object, for an analysis that must be plain data
// (car_analyses.h). All zero is an empty list.
template <typename T, size_t N>
struct FixedList {
    T items[N];
    size_t count;

    size_t size() const { return count; }
    bool empty() const { return count == 0; }
    void clear() { count = 0; }
    void push_back(const T& item) { items[count++] = item; }  // only while size() < N
    void pop_front() {
        std::copy(items + 1, items + count, items);
        count--;
    }
    T& operator[](size_t i) { return items[i]; }
    const T& operator[](size_t i) const { return items[i]; }
    const T& front() const { return items[0]; }
    const T& back() const { return items[count - 1]; }
};

class CornerAnalysis {
public:
    static constexpr size_t kHistory = 27;        // the samples that rate one moment (corner_analysis.cpp)
    static constexpr size_t kMaxMoments = 12000;  // 2 minutes at 100 a second

    // The data after `sample`, the next sample of the car at the lap distance `distance`: its moment 13
    // samples before, the corner, and the last pass through a zone.
    CornerData Step(const CarSample& sample, LapDistance distance);

    CornerReference& Reference() { return reference_; }

    // One sample's values that the moments are made from.
    struct Raw {
        double t;
        float speed;                // m/s
        float lateralG, forwardG;   // G: + to the left, + forward
        float frontSlip, rearSlip;  // degrees: each axle's mean slip angle, signed
        float steering;             // -1 to 1
        float throttle, brake;
        bool pedal;    // a pedal at its end, or ABS or TC
        bool offRoad;  // a wheel off the road
        LapDistance distance;
        int lap;
    };

    // A rated moment of a corner.
    struct Moment {
        double t;
        float dt;  // seconds up to the next moment (at most 0.05)
        float speed, lateralG;
        float steering;  // |steering|, averaged over 11 samples
        float brake;
        float understeer;  // degrees: front slip angle minus rear, toward the turn
        bool off;          // the throttle below 98 %
        GripState state;
        bool frontSlide, rearSlide, offRoad;
        LapDistance distance;
        int lap;
    };

private:
    Moment Rate(CornerData* out) const;  // rates the moment in the middle of history_
    void Follow(const Moment& moment);   // the corner, after one more moment
    void Start(const Moment& moment);    // a lift: a new corner, which may not count
    bool Add(const Moment& moment);      // false if the corner is too long, and dropped
    void Count(const Moment& moment);
    void Close();  // the corner is left: keeps its summary
    void Summarize(CornerData* out) const;

    // The last samples, oldest first: a moment needs 13 on each side, and its rate of change one more.
    FixedList<Raw, kHistory> history_ = {};
    unsigned session_ = 0;
    bool hasSession_ = false;

    // The current corner, or the one being looked at: the moments from its lift.
    enum class Phase { kIdle, kOff, kOn };  // no lift; the throttle off; the throttle back
    Phase phase_ = Phase::kIdle;
    FixedList<Moment, kMaxMoments> moments_ = {};  // a corner longer than that is dropped
    size_t fullAt_ = 0;                            // the first moment of full throttle (while kOn)
    size_t endAt_ = 0;                             // the corner's end, if `ended_`
    bool exiting_ = false;                         // full throttle, and the lateral G below the exit G
    size_t exitAt_ = 0;                            // since this moment, while `exiting_`
    double onSince_ = 0;                           // performance-counter seconds: full throttle since
    float lateralMax_ = 0;                         // the largest lateral G while the throttle was off
    float onLateralMax_ = 0;  // the same while the throttle is back (it counts if the corner goes on)
    bool counted_ = false;
    bool ended_ = false;
    unsigned corners_ = 0;  // the corners counted in the driving session

    CornerData last_ = {};  // the last summary, kept while no corner counts
    CornerReference reference_;
};
