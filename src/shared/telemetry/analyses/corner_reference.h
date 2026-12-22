// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CornerReference: the best pass through each stretch of track around a corner, for one car on one track,
// and how each new pass through a stretch compares with it (telemetry_data.h, ZonePass).
//
// A zone is the stretch of track around one corner. It starts halfway between the last corner's end and
// this corner's lift, and it ends halfway between this corner's end and the next corner's lift. The first
// zone starts at the line, and the last zone ends at the line. The corner analysis adds each corner that
// it closes, with the lap distances of its lift and its end (AddCorner). A zone stays as it is once it is
// known: a corner that overlaps a zone adds nothing. A corner between two zones is a new zone, and its two
// neighbours lose their best passes, because their ends move.
//
// Each lap's pass is kept every 2 m of the lap distance: the time from the lap's start, the speed and the
// pedals. When the car leaves a zone, its time through the zone is compared with the zone's best pass. The
// pass becomes the best if it is faster, and if no point of it had 2 wheels or more off the road (a cut).
// The comparison also says where the time went: before or after the best pass's slowest point, and the
// differences in the braking point, the slowest speed and the point of full throttle. A pass doesn't have
// each of these points in each zone, and a difference is known only when both passes have its points:
// - the slowest point: inside the zone, with a higher speed before it and after it. In a zone that starts or
//   ends in the middle of a turn, the lowest speed can be at the zone's edge, which is no slowest point.
// - the braking point: where the brakes go on, before the slowest point. With the brakes on at the zone's
//   start, it was before the zone.
// - full throttle: after the slowest point, with no lift in the next kLiftMergeS. A short touch of full
//   throttle says nothing about the exit.
// A pass that lost much more time than a corner can cost (an incident: a spin, a stop or the pit lane) has
// no differences. Nor has a slower pass right after it, because the car was still slow from the incident
// when that pass started.
//
// The zones and their best passes (Track) are plain data. The reader saves them for each car and track
// (src\shared\telemetry\reference_file.h), and loads them when the car or the track changes. The passes
// compare only while the corner analysis runs, so a zone learns only while a user reads the corner.
//
// Logic only: samples in, values out. Knows nothing about the reader, the shared memory, files or the
// clock.
#pragma once

#include <cstddef>
#include <cstdint>

#include "shared/telemetry/telemetry_data.h"

// The limits that the corner analysis shares.
constexpr float kFullPedal = 0.98f;  // a pedal at or above this is at its end
constexpr float kBrakeOn = 0.05f;    // the brake is on above this
constexpr double kLiftMergeS = 1.5;  // a lift sooner than this after full throttle is in the same corner

class CornerReference {
public:
    static constexpr float kStep = 2;           // m between the points of a pass
    static constexpr size_t kMaxPoints = 8192;  // a lap of up to 16 km
    static constexpr size_t kMaxZones = 64;

    // A pass at one point of the lap.
    struct Point {
        float time;             // s from the lap's start
        float speed;            // m/s
        float brake, throttle;  // 0-1
        bool cut;               // 2 wheels or more off the road
    };

    struct Zone {
        float cornerFrom, cornerTo;  // m: the lap distances of the corner's lift and end, when it was added
        bool hasBest;
        float bestTime;   // s through the zone
        uint32_t bestTo;  // the points of the best pass that are kept: up to this one, not included
    };

    // The zones of one car on one track, and the best pass through each.
    struct Track {
        char car[64];  // the car's model and the track, as the game names them (SessionState)
        char track[64];
        float length;  // m, the lap's length that the zones belong to: 0 for none yet
        uint32_t zoneCount;
        Zone zones[kMaxZones];   // in the order along the lap
        Point best[kMaxPoints];  // each zone's points come from its best pass
    };

    // The last pass after `sample`, the next sample of the car, at the lap distance `distance`.
    ZonePass Step(const CarSample& sample, LapDistance distance);
    // A corner that the corner analysis closed: the lap distances of its lift and its end.
    void AddCorner(float from, float to);

    // The zones, for the reader to load and save.
    Track& Reference() { return track_; }
    // True at the start of a lap after the zones or a best pass changed: the reader saves them then.
    bool SaveDue() const { return save_; }
    // True while a change is not saved: the reader saves at the end of a connection or before it loads a
    // different car or track.
    bool Unsaved() const { return save_ || changed_; }
    void Saved() { save_ = changed_ = false; }

private:
    size_t StartPoint(size_t zone) const;  // the zone's first point
    size_t EndPoint(size_t zone) const;    // the first point after the zone
    void StartLap(const CarSample& sample, float distance, bool fromLine, const Point& now);
    void Fill(float distance, const Point& now);
    // The car left `zone` at `endTime` (s from the lap's start), with its points up to `end`, not included.
    void Finish(size_t zone, float endTime, size_t end);
    void Compare(size_t zone, size_t start, size_t end, ZonePass* pass) const;
    // True if a pass that starts at the point `start` of this lap comes right after one that lost more than
    // kIncidentS.
    bool IsAfterIncident(size_t start) const;
    size_t NextZone() const;  // the first zone that the car has not left in this lap

    Track track_ = {};

    // This lap's pass.
    bool hasLap_ = false;
    unsigned session_ = 0;
    int lap_ = 0;
    double lapStart_ = 0;       // performance-counter seconds
    Point points_[kMaxPoints];  // filled from `firstPoint_`, up to `nextPoint_`, not included
    size_t firstPoint_ = 0, nextPoint_ = 0;
    size_t nextZone_ = 0;  // the next zone to finish
    float lastDistance_ = 0;
    Point last_ = {};

    unsigned passes_ = 0;  // in the driving session
    ZonePass pass_ = {};
    double incidentEnd_ = -1;  // performance-counter seconds: the end of the last pass that lost so much
    bool changed_ = false, save_ = false;
};
