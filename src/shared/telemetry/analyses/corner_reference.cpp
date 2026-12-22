// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/corner_reference.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace {

    constexpr float kMaxBack = 50;      // m: the lap distance going back more than this starts the pass again
    constexpr float kLengthChange = 1;  // m: a lap's length that changes more than this is a new track
    constexpr double kSameMomentS = 0.1;  // one zone's end and the next zone's start, closer than this
    constexpr int kCutWheels = 2;         // wheels off the road that make a cut
    constexpr float kMinDrop = 2;  // m/s: the slowest point is slower than the speed on both sides by this

    // The points that the comparison needs of a pass through a zone, as indexes: none for a point that the
    // pass doesn't have.
    struct PassPoints {
        std::optional<size_t> braking, slowest, fullThrottle;
    };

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

    bool IsSlower(const CornerReference::Point& a, const CornerReference::Point& b) {
        return a.speed < b.speed;
    }

    // The point with the lowest speed in [start, end), if the car was faster before it and after it. The
    // range isn't empty.
    std::optional<size_t> SlowestPoint(const CornerReference::Point* points, size_t start, size_t end) {
        const CornerReference::Point* first = points + start;
        const CornerReference::Point* last = points + end;
        const CornerReference::Point* slowest = std::min_element(first, last, IsSlower);
        const float before = std::max_element(first, slowest + 1, IsSlower)->speed;
        const float after = std::max_element(slowest, last, IsSlower)->speed;

        if (std::min(before, after) - slowest->speed < kMinDrop) {
            return std::nullopt;
        }

        return static_cast<size_t>(slowest - points);
    }

    // The point in (start, slowest] where the brakes go on for the first time. None if they are on at
    // `start`, or never.
    std::optional<size_t> BrakingPoint(const CornerReference::Point* points, size_t start, size_t slowest) {
        if (points[start].brake > kBrakeOn) {
            return std::nullopt;
        }

        for (size_t i = start + 1; i <= slowest; i++) {
            if (points[i].brake > kBrakeOn) {
                return i;
            }
        }

        return std::nullopt;
    }

    // The first point in [slowest, end) with full throttle that lasts for kLiftMergeS, or up to `end`. The
    // zone ends on the way to the next corner, so a lift after `end` is the next corner's.
    std::optional<size_t>
    FullThrottlePoint(const CornerReference::Point* points, size_t slowest, size_t end) {
        std::optional<size_t> from;

        for (size_t i = slowest; i < end; i++) {
            if (points[i].throttle < kFullPedal) {
                from.reset();
                continue;
            }

            if (!from) {
                from = i;
            }

            if (points[i].time - points[*from].time >= kLiftMergeS) {
                break;
            }
        }

        return from;
    }

    // The points of the pass `points` through [start, end), which isn't empty.
    PassPoints PassPointsOf(const CornerReference::Point* points, size_t start, size_t end) {
        PassPoints found;
        found.slowest = SlowestPoint(points, start, end);

        if (found.slowest) {
            found.braking = BrakingPoint(points, start, *found.slowest);
            found.fullThrottle = FullThrottlePoint(points, *found.slowest, end);
        }

        return found;
    }

    // How many metres `point` is after `other`. Not known unless both passes have the point.
    PassDifference MetresAfter(std::optional<size_t> point, std::optional<size_t> other) {
        if (!point || !other) {
            return {};
        }

        return {true, CornerReference::kStep * (static_cast<float>(*point) - static_cast<float>(*other))};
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

    if (pass.lost > kIncidentS) {
        incidentEnd_ = lapStart_ + endTime;
    }

    pass_ = pass;
}

void CornerReference::Compare(size_t zone, size_t start, size_t end, ZonePass* pass) const {
    const Zone& z = track_.zones[zone];
    const Point* best = track_.best;
    const size_t shared = std::min<size_t>(end, z.bestTo);

    pass->compared = true;
    pass->lost = pass->time - z.bestTime;
    pass->incident = pass->lost > kIncidentS || (pass->lost > 0 && IsAfterIncident(start));

    if (pass->incident || shared <= start) {
        return;
    }

    const PassPoints bestPoints = PassPointsOf(best, start, shared);

    if (!bestPoints.slowest) {
        return;  // nothing divides the zone, and no other point of the best pass is known
    }

    const size_t slowest = *bestPoints.slowest;
    const float ownEntry = points_[slowest].time - points_[start].time;
    const float bestEntry = best[slowest].time - best[start].time;
    const float lostEntry = ownEntry - bestEntry;
    pass->lostSides = {true, lostEntry, pass->lost - lostEntry};

    const PassPoints ownPoints = PassPointsOf(points_, start, shared);
    pass->brakeEarlier = MetresAfter(bestPoints.braking, ownPoints.braking);
    pass->throttleLater = MetresAfter(ownPoints.fullThrottle, bestPoints.fullThrottle);

    if (ownPoints.slowest) {
        pass->slowestLower = {true, best[slowest].speed - points_[*ownPoints.slowest].speed};
    }
}

bool CornerReference::IsAfterIncident(size_t start) const {
    const double started = lapStart_ + points_[start].time;

    return std::abs(started - incidentEnd_) < kSameMomentS;
}

size_t CornerReference::NextZone() const {
    size_t zone = 0;

    while (zone < track_.zoneCount && EndPoint(zone) < nextPoint_) {
        zone++;
    }

    return zone;
}
