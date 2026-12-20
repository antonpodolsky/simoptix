// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/corner_reference.h"

#include <algorithm>
#include <cmath>

namespace {

    constexpr float kMaxBack = 50;      // m: the lap distance going back more than this starts the pass again
    constexpr float kLengthChange = 1;  // m: a lap's length that changes more than this is a new track
    constexpr float kBrakeOn = 0.05f;   // the brake is on above this
    constexpr float kFullThrottle = 0.98f;
    constexpr int kCutWheels = 2;  // wheels off the road that make a cut

    size_t PointAt(float distance) {
        return static_cast<size_t>(std::ceil(distance / CornerReference::kStep));
    }

    CornerReference::Point
    Mix(const CornerReference::Point& from, const CornerReference::Point& to, float f) {
        return {
            from.time + f * (to.time - from.time),
            from.speed + f * (to.speed - from.speed),
            from.brake + f * (to.brake - from.brake),
            from.throttle + f * (to.throttle - from.throttle),
            from.cut || to.cut,
        };
    }

    // The point with the lowest speed in [start, end).
    size_t Slowest(const CornerReference::Point* points, size_t start, size_t end) {
        size_t slowest = start;

        for (size_t i = start; i < end; i++) {
            if (points[i].speed < points[slowest].speed) {
                slowest = i;
            }
        }

        return slowest;
    }

    // The first point in [start, to] with the brake on, or `to`.
    size_t BrakePoint(const CornerReference::Point* points, size_t start, size_t to) {
        size_t i = start;

        while (i < to && points[i].brake <= kBrakeOn) {
            i++;
        }

        return i;
    }

    // The first point in [from, end) with full throttle, or `end`.
    size_t FullThrottlePoint(const CornerReference::Point* points, size_t from, size_t end) {
        size_t i = from;

        while (i < end && points[i].throttle < kFullThrottle) {
            i++;
        }

        return i;
    }

}

ZonePass CornerReference::Step(const CarSample& sample, LapDistance distance) {
    if (!session_ || sample.session != session_) {
        session_ = sample.session;
        passes_ = 0;
        pass_ = {};
        hasLap_ = false;
    }

    if (!distance.known || sample.trackLength <= 0) {
        hasLap_ = false;
        return pass_;
    }

    if (std::abs(sample.trackLength - track_.length) > kLengthChange) {
        // A different track, or none known yet: the zones start again.
        track_.length = sample.trackLength;
        track_.zoneCount = 0;
        changed_ = true;
    }

    int cutWheels = 0;

    for (const CarWheel& wheel : sample.wheels) {
        cutWheels += wheel.offRoad ? 1 : 0;
    }

    const Point now = {
        static_cast<float>(sample.t - sample.lapStart),
        static_cast<float>(
            std::hypot(static_cast<double>(sample.velocity.x), static_cast<double>(sample.velocity.y))
        ),
        sample.brake,
        sample.throttle,
        cutWheels >= kCutWheels,
    };

    if (!hasLap_ || sample.lap != lap_) {
        const bool fromLine = hasLap_ && sample.lap == lap_ + 1;

        if (fromLine) {
            // The line ends the last zone, at the new lap's start.
            if (nextZone_ + 1 == track_.zoneCount) {
                Finish(nextZone_, static_cast<float>(sample.lapStart - lapStart_), nextPoint_);
            }
        }

        if (changed_) {
            save_ = true;
        }

        StartLap(sample, distance.distance, fromLine, now);
    }

    Fill(distance.distance, now);

    // The zones that the car has left, but the last, which ends at the line.
    while (nextZone_ + 1 < track_.zoneCount && EndPoint(nextZone_) < nextPoint_) {
        Finish(nextZone_, points_[EndPoint(nextZone_)].time, EndPoint(nextZone_));
        nextZone_++;
    }

    return pass_;
}

void CornerReference::AddCorner(float from, float to) {
    if (!(from < to) || to > track_.length || track_.zoneCount >= kMaxZones) {
        return;
    }

    size_t at = 0;

    for (size_t i = 0; i < track_.zoneCount; i++) {
        const Zone& zone = track_.zones[i];

        if (from < zone.cornerTo && to > zone.cornerFrom) {
            return;
        }

        if (zone.cornerTo <= from) {
            at = i + 1;
        }
    }

    std::copy_backward(
        track_.zones + at,
        track_.zones + track_.zoneCount,
        track_.zones + track_.zoneCount + 1
    );
    track_.zones[at] = {from, to, false, 0, 0};
    track_.zoneCount++;

    // Its neighbours' ends moved.
    if (at > 0) {
        track_.zones[at - 1].hasBest = false;
    }

    if (at + 1 < track_.zoneCount) {
        track_.zones[at + 1].hasBest = false;
    }

    // The zone that the car is in may end behind it now: it is finished at the next step. (A corner counts
    // only after the car has left it, so the zone before the new one ends halfway to a corner that the car
    // has passed.)
    const size_t current = at <= nextZone_ ? nextZone_ + 1 : nextZone_;
    nextZone_ = std::min(NextZone(), current);
    changed_ = true;
}

size_t CornerReference::StartPoint(size_t zone) const {
    if (zone == 0) {
        return 0;
    }

    return PointAt(0.5f * (track_.zones[zone - 1].cornerTo + track_.zones[zone].cornerFrom));
}

size_t CornerReference::EndPoint(size_t zone) const {
    if (zone + 1 >= track_.zoneCount) {
        return PointAt(track_.length);
    }

    return PointAt(0.5f * (track_.zones[zone].cornerTo + track_.zones[zone + 1].cornerFrom));
}

void CornerReference::StartLap(const CarSample& sample, float distance, bool fromLine, const Point& now) {
    hasLap_ = true;
    lap_ = sample.lap;
    lapStart_ = sample.lapStart;

    if (fromLine || distance < kStep) {
        // The pass starts at the line, at the lap's start, with the values of the line's sample: the last
        // one, or this one if the pass starts with it, less than a point after the line.
        const Point& line = fromLine ? last_ : now;
        firstPoint_ = 0;
        nextPoint_ = 0;
        lastDistance_ = 0;
        last_ = {0, line.speed, line.brake, line.throttle, line.cut};
    } else {
        firstPoint_ = nextPoint_ = std::min(PointAt(distance), kMaxPoints);
        lastDistance_ = distance;
        last_ = {static_cast<float>(sample.t - sample.lapStart), 0, 0, 0, false};
    }

    nextZone_ = NextZone();
}

void CornerReference::Fill(float distance, const Point& now) {
    if (distance < lastDistance_ - kMaxBack) {
        // The car was moved back: the pass starts again here.
        firstPoint_ = nextPoint_ = std::min(PointAt(distance), kMaxPoints);
        lastDistance_ = distance;
        last_ = now;
        nextZone_ = NextZone();
        return;
    }

    if (distance <= lastDistance_) {
        last_ = now;
        return;
    }

    while (nextPoint_ < kMaxPoints && nextPoint_ * kStep <= distance) {
        const float f = (nextPoint_ * kStep - lastDistance_) / (distance - lastDistance_);
        points_[nextPoint_] = Mix(last_, now, std::clamp(f, 0.0f, 1.0f));
        nextPoint_++;
    }

    lastDistance_ = distance;
    last_ = now;
}

void CornerReference::Finish(size_t zone, float endTime, size_t end) {
    const size_t start = StartPoint(zone);

    if (start < firstPoint_ || end <= start || end > nextPoint_) {
        return;  // the pass didn't cover the zone
    }

    Zone& z = track_.zones[zone];
    ZonePass pass = {};
    pass.count = ++passes_;
    pass.zone = static_cast<unsigned>(zone + 1);
    pass.time = endTime - points_[start].time;

    if (z.hasBest) {
        Compare(zone, start, end, &pass);
    }

    const bool cut = std::any_of(points_ + start, points_ + end, [](const Point& p) { return p.cut; });

    if (!cut && (!z.hasBest || pass.time < z.bestTime)) {
        std::copy(points_ + start, points_ + end, track_.best + start);
        z.hasBest = true;
        z.bestTime = pass.time;
        z.bestTo = static_cast<uint32_t>(end);
        pass.best = true;
        changed_ = true;
    }

    pass_ = pass;
}

void CornerReference::Compare(size_t zone, size_t start, size_t end, ZonePass* pass) const {
    const Zone& z = track_.zones[zone];
    const Point* best = track_.best;
    const size_t shared = std::min<size_t>(end, z.bestTo);

    pass->compared = true;
    pass->lost = pass->time - z.bestTime;

    if (shared <= start) {
        pass->lostEntry = pass->lost;
        return;
    }

    const size_t apex = Slowest(best, start, shared);
    pass->lostEntry = (points_[apex].time - points_[start].time) - (best[apex].time - best[start].time);
    pass->lostExit = pass->lost - pass->lostEntry;

    pass->brakeEarlier = kStep
                         * (static_cast<float>(BrakePoint(best, start, apex))
                            - static_cast<float>(BrakePoint(points_, start, apex)));

    const size_t ownApex = Slowest(points_, start, shared);
    pass->slowerApex = best[apex].speed - points_[ownApex].speed;
    pass->throttleLater = kStep
                          * (static_cast<float>(FullThrottlePoint(points_, ownApex, shared))
                             - static_cast<float>(FullThrottlePoint(best, apex, shared)));
}

size_t CornerReference::NextZone() const {
    size_t zone = 0;

    while (zone < track_.zoneCount && EndPoint(zone) < nextPoint_) {
        zone++;
    }

    return zone;
}
