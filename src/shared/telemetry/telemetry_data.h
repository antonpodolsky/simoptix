// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Telemetry data: the kinds of data that a telemetry user reads, and the car's data as the users read it.
// Each user states the kinds that it reads when it holds the telemetry (Telemetry::Acquire). The reader
// computes a kind only while at least one user reads it, once for all the users of both plugins
// (analyses\car_analyses.h), so no user computes data from the telemetry itself.
//
// Plain data and names: no game, OBS or Win32.
#pragma once

#include <cstdint>

#include "shared/telemetry/telemetry_model.h"

// The kinds of data, one bit each. A set of them is a TelemetryNeeds.
enum TelemetryData : uint32_t {
    kTelemetrySession = 1u << 0,  // the session (Telemetry::SessionAt)
    kTelemetryCar = 1u << 1,      // the car's samples, as the game publishes them (CarData::sample)
    kTelemetryGForce = 1u << 2,   // the force that the driver feels (CarData::gForce), computed
    // The game's full telemetry, written to a file (GameAdapter::SetFullTelemetry), not to the ring.
    kTelemetryFullFile = 1u << 3,
    kTelemetryCorner = 1u << 4,  // the corner: the car's grip, moment by moment (CarData::corner), computed
    kTelemetryLapDistance = 1u
        << 5,  // the distance along the lap at each sample (CarData::lapDistance), computed
};

constexpr int kTelemetryDataKinds = 6;

// The kinds that the reader computes from the car's samples.
constexpr uint32_t kTelemetryComputed = kTelemetryGForce | kTelemetryCorner | kTelemetryLapDistance;

using TelemetryNeeds = uint32_t;  // a set of TelemetryData bits

// The force that the driver feels, in G, against the car's acceleration: forward when the car brakes, to
// the right when it turns left. In the car's axes (x forward, y left), lightly smoothed, because the raw
// acceleration is noisy over kerbs. With the highest value in each of the four directions since the
// driving session started, or since the reader started to compute it.
struct GForce {
    float forward, left;  // G: - backwards, - to the right
    float maxForward, maxBack, maxLeft, maxRight;
};

// The car's distance along the lap at its sample (analyses\lap_distance_analysis.h).
struct LapDistance {
    bool known;      // false until the game's first value in the driving session, or after a gap
    float distance;  // m from the line
};

// How a moment used the car's grip (analyses\corner_analysis.h has the rules).
enum class GripState : uint8_t {
    kNotRated,  // less than 85 % of the grip, but a pedal is at its end or the G is changing fast
    kAtLimit,   // 85 % of the grip or more, and no axle sliding
    kUnder,     // less than 85 % of the grip, with nothing that limits it
    kOver,      // an axle sliding, or a wheel off the road
};

// What went past the grip, in the order that they are checked.
enum class OverKind : uint8_t { kOffRoad, kFrontSlide, kRearSlide };

// The stages of a corner: braking from the lift to the turn-in, entry to the slowest point, exit to full
// throttle, and full throttle to the corner's end.
enum class CornerStage : uint8_t { kBraking, kEntry, kExit, kFullThrottle };
constexpr int kCornerStages = 4;

// What happened in a corner, when it ended.
enum class CornerFinding : uint8_t {
    kNone,  // the corner hasn't ended
    kAtLimit,
    kSpareGrip,
    kUndersteer,
    kFrontSlide,
    kRearSlide,
    kOffRoad,
};

// What to do in that corner next time.
enum class CornerAction : uint8_t {
    kNone,
    kBrakeHarderAndShorter,
    kTurnInEarlier,  // turn in earlier, carry more speed
    kLessLock,       // the front is scrubbing
    kFullThrottleSooner,
    kRotateThenThrottle,     // rotate the car, then full throttle
    kBrakeOffBeforeSlowest,  // brake off before the slowest point
    kTurnInSlower,           // turn in slower, with less lock
    kLessLockBeforeThrottle,
    kReleaseBrakeSlower,
    kLessThrottleLater,
    kLessEntrySpeed,  // less entry speed, or a later apex
};

// The last action above: a test makes the voice line of each one.
constexpr CornerAction kLastCornerAction = CornerAction::kLessEntrySpeed;

// A difference between a zone pass and the zone's best pass.
struct PassDifference {
    // False when one of the two passes doesn't have what is compared, for example a braking point.
    bool known;
    float value;  // 0 while not known
};

// The two parts of the time that a zone pass lost: up to the best pass's slowest point, and after it.
struct LostSides {
    bool known;  // false when the best pass has no slowest point
    float entry, exit;
};

// A zone pass that lost more than this many seconds had an incident
// (findings\telemetry.md, "The comparison with the best pass").
constexpr float kIncidentS = 1;

// The car's last pass through a zone: the stretch of track around one corner, against the best pass
// through it with this car on this track (analyses\corner_reference.h).
struct ZonePass {
    unsigned count;  // the passes in the driving session (0: none yet); a new number is a new pass
    unsigned zone;   // 1 for the first zone after the line
    float time;      // s through the zone
    bool compared;   // the zone had a best pass to compare with
    bool best;       // this pass is the zone's best now
    // If `compared`: the time against the best pass (s, + slower), and whether something other than the
    // driving through the corner took it: a spin, a stop or the pit lane, in this pass or right before it.
    float lost;
    bool incident;
    // If `compared`, and for no incident: the part of `lost` up to the best pass's slowest point and the
    // part after it (s), and where the pass differed from the best: the brakes on earlier (m), the slowest
    // speed lower (m/s) and full throttle later (m). Each is - for the other way.
    LostSides lostSides;
    PassDifference brakeEarlier, slowestLower, throttleLater;
};

// The grip in the moment `t`, and the corner that it belongs to or that came last. The moment is 13
// samples (0.13 s at 100 a second) before the sample that has it: the analysis averages the G over
// 0.25 s around a moment, so it can rate the moment only 0.13 s later.
struct CornerData {
    bool hasMoment;  // false for the first samples after a gap, before a moment can be rated
    double t;        // performance-counter seconds of the moment
    GripState state;
    OverKind overKind;  // if `state` is kOver
    float gripUse;      // the share of the grip that the car used (1 = the limit)
    float slip;         // the larger axle's slip angle, in times its peak (2 and more: sliding)

    // The corner: it counts once the lateral G passes 0.8 G after the lift. `corner` counts them in the
    // driving session (0: none yet); a new number is a new corner.
    unsigned corner;
    bool ended;  // the corner is over, and its verdict is set
    // The corner can't go on any more, so its verdict is final: no lift came within 1.5 s of full
    // throttle, or a new corner started. Until then, a lift makes an ended corner go on.
    bool closed;
    // Performance-counter seconds of the corner's points, 0 while unknown. The turn-in and the slowest
    // point are known 0.3 s after the slowest point, or at full throttle.
    double lift, turnIn, slowest, fullThrottle, end;
    float time, under, over;  // seconds from the lift up to this moment, or up to the end
    // The stage that holds most of the under time and of the over time, and whether it holds 0.3 s or more
    // (the size of a finding). `overStageKind` is the kind of most of that stage's over time.
    CornerStage underStage, overStage;
    OverKind overStageKind;
    bool underFound, overFound;

    // The verdict, once `ended`: the finding, its stage and its share of the corner's time (0 for
    // kAtLimit), and the action.
    CornerFinding finding;
    CornerStage findingStage;
    float findingShare;
    CornerAction action;

    // The last pass through a zone: it comes when the car leaves the zone, after the corner's end.
    ZonePass pass;
};

// One sample of the player's car, with the data computed from it.
struct CarData {
    CarSample sample;
    TelemetryNeeds computed;  // the computed kinds (kTelemetryComputed) that this sample has
    GForce gForce;            // if `computed` has kTelemetryGForce
    CornerData corner;        // if `computed` has kTelemetryCorner
    LapDistance lapDistance;  // if `computed` has kTelemetryLapDistance
};
