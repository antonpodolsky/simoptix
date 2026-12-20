// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/telemetry/analyses/corner_analysis.h"

#include <algorithm>
#include <cmath>

namespace {

    // The G of the fits below (the limits were fitted with it).
    constexpr double kG = 9.81;
    constexpr double kDegreesPerRadian = 180 / 3.14159265358979323846;

    // The car and its tyres: the GT3 car of the recordings (findings\telemetry.md).
    constexpr double kLateralLimit = 1.274, kLateralLimitPerV2 = 2.198e-4;  // G, and G per (m/s)^2
    constexpr double kBrakingLimit = 1.635, kBrakingLimitPerV2 = 1.029e-4;
    constexpr double kPeakSlip = 3.0;  // degrees, both axles

    constexpr float kFullPedal = 0.98f;  // a pedal at or above this is at its end
    constexpr float kUnderUse = 0.85f;   // grip use below this is under the limit
    constexpr float kOverSlip = 2.0f;    // an axle's slip angle above this many times the peak slides
    // The rear also slides above this slip angle, where its G falls (findings\telemetry.md), when it is
    // this much above the front's toward the turn, or with opposite lock.
    constexpr float kRearSlideDeg = 3.5f, kOversteerDeg = 2;
    constexpr float kOppositeLock = 0.02f;  // steering against the turn, above this
    constexpr float kTurningG = 0.3f;       // the turn's direction is known above this lateral G
    constexpr double kChangingGps = 1.5;    // G per second: the G changes too fast to rate low grip use
    constexpr double kMinSlipSpeed = 3;     // m/s: the slip angle's speed at least this (no sign at rest)

    constexpr float kCornerG = 0.8f;         // a lift counts as a corner when the lateral G passes this
    constexpr double kMinOffS = 0.5;         // and the throttle is off this long
    constexpr double kMergeS = 1.5;          // lifts closer than this are one corner
    constexpr float kExitG = 0.5f;           // after full throttle, the corner ends below this lateral G
    constexpr double kExitHoldS = 0.5;       // held this long: a chicane at full throttle is one corner
    constexpr double kStagesKnownS = 0.3;    // the slowest point is taken as known this long after it
    constexpr float kTurnInSteering = 0.3f;  // the turn-in: this share of the steering's peak
    constexpr float kFindingS = 0.3f;        // seconds of under or over in one stage that make a finding
    constexpr float kUndersteerDeg = 1;      // an under is understeer above this mean understeer angle
    constexpr float kBrakeOn = 0.05f;        // the brake is on above this

    constexpr int kGHalf = 12;           // the G and the speed: 25 samples centred on the moment
    constexpr int kSlipHalf = 5;         // the slip angles and the steering: 11 samples
    constexpr int kMiddle = kGHalf + 1;  // the moment's place in the history
    static_assert(CornerAnalysis::kHistory == 2 * kMiddle + 1, "its rate of change needs one more each side");
    constexpr double kGapS = 0.5;  // a gap this long between samples: the history starts again
    constexpr float kMaxDt = 0.05f;

    float SlipAngle(const CarWheel& w) {
        const double forward = std::max(std::abs(static_cast<double>(w.forwardGroundSpeed)), kMinSlipSpeed);
        return static_cast<float>(
            std::atan2(static_cast<double>(w.leftGroundSpeed), forward) * kDegreesPerRadian
        );
    }

    float Sign(float x) {
        return x > 0 ? 1.0f : x < 0 ? -1.0f : 0.0f;
    }

    size_t Largest(const float* values, size_t count) {
        return static_cast<size_t>(std::max_element(values, values + count) - values);
    }

}

double LateralLimitG(double speed) {
    return kLateralLimit + kLateralLimitPerV2 * speed * speed;
}

double BrakingLimitG(double speed) {
    return kBrakingLimit + kBrakingLimitPerV2 * speed * speed;
}

CornerData CornerAnalysis::Step(const CarSample& sample, LapDistance distance) {
    if (!hasSession_ || sample.session != session_) {
        hasSession_ = true;
        session_ = sample.session;
        history_.clear();
        phase_ = Phase::kIdle;
        moments_.clear();
        counted_ = ended_ = exiting_ = false;
        corners_ = 0;
        last_ = {};
    } else if (!history_.empty() && sample.t - history_.back().t > kGapS) {
        // The samples stopped (no user read the corner, or the game paused): the corner is lost, with no
        // verdict, and the last one stays.
        history_.clear();
        phase_ = Phase::kIdle;
        moments_.clear();
        counted_ = ended_ = exiting_ = false;
    }

    Raw raw = {};
    raw.t = sample.t;
    raw.speed = static_cast<float>(
        std::hypot(static_cast<double>(sample.velocity.x), static_cast<double>(sample.velocity.y))
    );
    raw.lateralG = static_cast<float>(sample.accel.y / kG);
    raw.forwardG = static_cast<float>(sample.accel.x / kG);
    raw.frontSlip = 0.5f * (SlipAngle(sample.wheels[kFrontLeft]) + SlipAngle(sample.wheels[kFrontRight]));
    raw.rearSlip = 0.5f * (SlipAngle(sample.wheels[kRearLeft]) + SlipAngle(sample.wheels[kRearRight]));
    raw.steering = sample.steering;
    raw.throttle = sample.throttle;
    raw.brake = sample.brake;
    raw.pedal = sample.throttle >= kFullPedal || sample.brake >= kFullPedal || sample.absActive
                || sample.tcActive;
    raw.offRoad = false;
    for (const CarWheel& w : sample.wheels) {
        raw.offRoad = raw.offRoad || w.offRoad;
    }

    raw.distance = distance;
    raw.lap = sample.lap;
    const ZonePass pass = reference_.Step(sample, distance);

    if (history_.size() == kHistory) {
        history_.pop_front();
    }
    history_.push_back(raw);

    CornerData out = {};
    if (history_.size() < kHistory) {
        Summarize(&out);
        out.pass = pass;
        return out;
    }

    const Moment moment = Rate(&out);
    Follow(moment);
    Summarize(&out);
    out.pass = pass;
    return out;
}

CornerAnalysis::Moment CornerAnalysis::Rate(CornerData* out) const {
    const int m = kMiddle;

    // The G and the speed around sample j: the mean of 25 samples.
    struct Smooth {
        float speed, lateralG, forwardG;
    };
    auto smoothAt = [&](int j) {
        Smooth s = {};
        for (int k = j - kGHalf; k <= j + kGHalf; k++) {
            s.speed += history_[k].speed;
            s.lateralG += history_[k].lateralG;
            s.forwardG += history_[k].forwardG;
        }
        const float n = 2 * kGHalf + 1;
        return Smooth{s.speed / n, s.lateralG / n, s.forwardG / n};
    };

    const Smooth now = smoothAt(m);
    const Smooth before = smoothAt(m - 1);
    const Smooth after = smoothAt(m + 1);

    float frontSlip = 0, rearSlip = 0, steering = 0;
    for (int k = m - kSlipHalf; k <= m + kSlipHalf; k++) {
        frontSlip += history_[k].frontSlip;
        rearSlip += history_[k].rearSlip;
        steering += history_[k].steering;
    }
    const float n = 2 * kSlipHalf + 1;
    frontSlip /= n;
    rearSlip /= n;
    steering /= n;

    const Raw& raw = history_[m];
    const double lateralLimit = LateralLimitG(now.speed);
    const double brakingLimit = BrakingLimitG(now.speed);
    const double forwardLimit = now.forwardG < 0 ? brakingLimit : lateralLimit;
    const float use = static_cast<float>(
        std::hypot(now.lateralG / lateralLimit, now.forwardG / forwardLimit)
    );

    const double span = history_[m + 1].t - history_[m - 1].t;
    const double rate = span > 0 ? std::hypot(
                                       static_cast<double>(after.lateralG - before.lateralG),
                                       static_cast<double>(after.forwardG - before.forwardG)
                                   ) / span
                                 : 0;

    Moment moment = {};
    moment.t = raw.t;
    moment.dt = std::clamp(static_cast<float>(history_[m + 1].t - raw.t), 0.0f, kMaxDt);
    moment.speed = raw.speed;  // the slowest point is the lowest speed of a sample, not of a mean
    moment.lateralG = now.lateralG;
    moment.steering = std::abs(steering);
    moment.brake = raw.brake;
    moment.understeer = Sign(-now.lateralG) * (frontSlip - rearSlip);
    moment.off = raw.throttle < kFullPedal;
    moment.frontSlide = std::abs(frontSlip) > kOverSlip * kPeakSlip;

    // Steering is - in left turns, and the lateral G +.
    const bool oppositeLock = std::abs(now.lateralG) > kTurningG
                              && Sign(now.lateralG) * steering > kOppositeLock;
    const bool rearBreaks = std::abs(rearSlip) > kRearSlideDeg
                            && (-moment.understeer > kOversteerDeg || oppositeLock);
    moment.rearSlide = std::abs(rearSlip) > kOverSlip * kPeakSlip || rearBreaks;
    moment.offRoad = raw.offRoad;
    moment.distance = raw.distance;
    moment.lap = raw.lap;

    if (moment.frontSlide || moment.rearSlide || moment.offRoad) {
        moment.state = GripState::kOver;
    } else if (use >= kUnderUse) {
        moment.state = GripState::kAtLimit;
    } else if (raw.pedal || rate > kChangingGps) {
        moment.state = GripState::kNotRated;
    } else {
        moment.state = GripState::kUnder;
    }

    out->hasMoment = true;
    out->t = raw.t;
    out->state = moment.state;
    const bool rearWins = moment.rearSlide
                          && (!moment.frontSlide || std::abs(rearSlip) > std::abs(frontSlip));
    out->overKind = moment.offRoad                                                   ? OverKind::kOffRoad
                    : rearWins                                                       ? OverKind::kRearSlide
                    : moment.frontSlide || std::abs(frontSlip) >= std::abs(rearSlip) ? OverKind::kFrontSlide
                                                                                     : OverKind::kRearSlide;
    out->gripUse = use;
    out->slip = static_cast<float>(std::max(std::abs(frontSlip), std::abs(rearSlip)) / kPeakSlip);
    return moment;
}

void CornerAnalysis::Follow(const Moment& moment) {
    const float lateral = std::abs(moment.lateralG);

    switch (phase_) {
        case Phase::kIdle:
            if (moment.off) {
                Start(moment);
            }
            return;

        case Phase::kOff:
            if (!Add(moment)) {
                return;
            }
            if (moment.off) {
                lateralMax_ = std::max(lateralMax_, lateral);
                Count(moment);
                return;
            }
            phase_ = Phase::kOn;
            fullAt_ = moments_.size() - 1;
            onSince_ = moment.t;
            onLateralMax_ = lateral;
            break;

        case Phase::kOn:
            if (moment.off) {
                if (moment.t - onSince_ < kMergeS) {
                    // The same corner goes on: the moments on full throttle count as off.
                    if (!Add(moment)) {
                        return;
                    }
                    phase_ = Phase::kOff;
                    lateralMax_ = std::max({lateralMax_, onLateralMax_, lateral});
                    ended_ = exiting_ = false;
                    Count(moment);
                    return;
                }
                // A new lift: a corner that hasn't ended ends before it.
                if (counted_ && !ended_) {
                    endAt_ = moments_.size();
                    ended_ = true;
                }
                Close();
                Start(moment);
                return;
            }
            if (!Add(moment)) {
                return;
            }
            onLateralMax_ = std::max(onLateralMax_, lateral);
            break;
    }

    // Full throttle: the corner ends at the first moment of kExitHoldS below the exit G.
    if (counted_ && !ended_) {
        if (lateral > kExitG) {
            exiting_ = false;
        } else if (!exiting_) {
            exiting_ = true;
            exitAt_ = moments_.size() - 1;
        }

        if (exiting_ && moment.t - moments_[exitAt_].t >= kExitHoldS - 1e-6) {
            endAt_ = exitAt_;
            ended_ = true;
        }
    }

    // No lift came soon enough to go on with the corner.
    if (moment.t - onSince_ >= kMergeS && (!counted_ || ended_)) {
        Close();
    }
}

void CornerAnalysis::Start(const Moment& moment) {
    phase_ = Phase::kOff;
    moments_.clear();
    moments_.push_back(moment);
    counted_ = ended_ = exiting_ = false;
    lateralMax_ = std::abs(moment.lateralG);
    onLateralMax_ = 0;
    Count(moment);
}

bool CornerAnalysis::Add(const Moment& moment) {
    if (moments_.size() >= kMaxMoments) {
        phase_ = Phase::kIdle;
        moments_.clear();
        counted_ = ended_ = exiting_ = false;
        return false;
    }
    moments_.push_back(moment);
    return true;
}

void CornerAnalysis::Count(const Moment& moment) {
    if (!counted_ && moment.t + moment.dt - moments_.front().t >= kMinOffS - 1e-6
        && lateralMax_ >= kCornerG) {
        counted_ = true;
        corners_++;
    }
}

void CornerAnalysis::Close() {
    if (counted_) {
        if (!ended_) {
            endAt_ = moments_.size();
            ended_ = true;
        }
        Summarize(&last_);

        // The corner's stretch of track, from the lift to the end, if both are on the same lap.
        const Moment& lift = moments_.front();
        const Moment& end = moments_[std::min(endAt_, moments_.size() - 1)];

        if (lift.distance.known && end.distance.known && lift.lap == end.lap) {
            reference_.AddCorner(lift.distance.distance, end.distance.distance);
        }
    }
    phase_ = Phase::kIdle;
    moments_.clear();
    counted_ = ended_ = exiting_ = false;
}

void CornerAnalysis::Summarize(CornerData* out) const {
    if (!counted_) {
        // No corner counts now: the last one stays.
        const CornerData moment = *out;
        *out = last_;
        out->hasMoment = moment.hasMoment;
        out->t = moment.t;
        out->state = moment.state;
        out->overKind = moment.overKind;
        out->gripUse = moment.gripUse;
        out->slip = moment.slip;
        out->closed = last_.corner > 0;
        return;
    }

    const size_t n = moments_.size();
    const bool full = phase_ == Phase::kOn;
    const size_t b = full ? fullAt_ : n;
    const size_t e = ended_ ? endAt_ : n;

    size_t slowest = 0;
    for (size_t j = 1; j < std::max<size_t>(b, 1); j++) {
        if (moments_[j].speed < moments_[slowest].speed) {
            slowest = j;
        }
    }

    const bool known = full || ended_ || moments_[n - 1].t - moments_[slowest].t >= kStagesKnownS;
    size_t turnIn = 0;
    if (known) {
        float peak = 0;
        for (size_t j = 0; j <= slowest; j++) {
            peak = std::max(peak, moments_[j].steering);
        }
        while (turnIn < slowest && moments_[turnIn].steering < kTurnInSteering * peak) {
            turnIn++;
        }
    }

    auto stageOf = [&](size_t j) {
        if (!known) {
            return CornerStage::kEntry;
        }
        if (j < turnIn) {
            return CornerStage::kBraking;
        }
        if (j < slowest) {
            return CornerStage::kEntry;
        }
        return j < b ? CornerStage::kExit : CornerStage::kFullThrottle;
    };

    float time = 0, underTotal = 0, overTotal = 0;
    float under[kCornerStages] = {}, over[kCornerStages] = {};
    float kinds[kCornerStages][3] = {};  // in OverKind order
    float understeer[kCornerStages] = {}, understeerCount[kCornerStages] = {};

    for (size_t j = 0; j < e; j++) {
        const Moment& mo = moments_[j];
        const int s = static_cast<int>(stageOf(j));
        time += mo.dt;
        understeer[s] += mo.understeer;
        understeerCount[s] += 1;
        if (j < b && mo.state == GripState::kUnder) {
            under[s] += mo.dt;
            underTotal += mo.dt;
        }
        if (mo.state == GripState::kOver) {
            over[s] += mo.dt;
            overTotal += mo.dt;
            kinds[s][static_cast<int>(OverKind::kOffRoad)] += mo.offRoad ? mo.dt : 0;
            kinds[s][static_cast<int>(OverKind::kFrontSlide)] += mo.frontSlide ? mo.dt : 0;
            kinds[s][static_cast<int>(OverKind::kRearSlide)] += mo.rearSlide ? mo.dt : 0;
        }
    }

    out->corner = corners_;
    out->ended = ended_;
    out->lift = moments_.front().t;
    out->turnIn = known ? moments_[turnIn].t : 0;
    out->slowest = known ? moments_[slowest].t : 0;
    out->fullThrottle = full ? moments_[b].t : 0;
    out->end = !ended_ ? 0 : e < n ? moments_[e].t : moments_[n - 1].t + moments_[n - 1].dt;
    out->time = time;
    out->under = underTotal;
    out->over = overTotal;

    const size_t underStage = Largest(under, kCornerStages);
    const size_t overStage = Largest(over, kCornerStages);
    out->underStage = CornerStage(underStage);
    out->overStage = CornerStage(overStage);
    out->overStageKind = OverKind(Largest(kinds[overStage], 3));
    out->underFound = under[underStage] >= kFindingS;
    out->overFound = over[overStage] >= kFindingS;

    out->finding = CornerFinding::kNone;
    out->findingStage = CornerStage::kBraking;
    out->findingShare = 0;
    out->action = CornerAction::kNone;
    if (!ended_) {
        return;
    }

    const bool overWins = out->overFound && (!out->underFound || overTotal > underTotal);
    if (!out->underFound && !out->overFound) {
        out->finding = CornerFinding::kAtLimit;
        return;
    }

    const bool early = [&](CornerStage s) {
        return s == CornerStage::kBraking || s == CornerStage::kEntry;
    }(overWins ? out->overStage : out->underStage);

    if (overWins) {
        out->findingStage = out->overStage;
        out->findingShare = time > 0 ? overTotal / time : 0;
        switch (out->overStageKind) {
            case OverKind::kOffRoad:
                out->finding = CornerFinding::kOffRoad;
                out->action = CornerAction::kLessEntrySpeed;
                break;
            case OverKind::kFrontSlide:
                out->finding = CornerFinding::kFrontSlide;
                out->action = early ? CornerAction::kTurnInSlower : CornerAction::kLessLockBeforeThrottle;
                break;
            case OverKind::kRearSlide:
                out->finding = CornerFinding::kRearSlide;
                out->action = early ? CornerAction::kReleaseBrakeSlower : CornerAction::kLessThrottleLater;
                break;
        }
        return;
    }

    const int s = static_cast<int>(underStage);
    const bool understeers = understeerCount[s] > 0 && understeer[s] / understeerCount[s] > kUndersteerDeg;
    out->findingStage = out->underStage;
    out->findingShare = time > 0 ? underTotal / time : 0;
    out->finding = understeers && out->underStage != CornerStage::kBraking ? CornerFinding::kUndersteer
                                                                           : CornerFinding::kSpareGrip;

    switch (out->underStage) {
        case CornerStage::kBraking:
            out->action = CornerAction::kBrakeHarderAndShorter;
            break;
        case CornerStage::kEntry:
            out->action = understeers ? CornerAction::kLessLock : CornerAction::kTurnInEarlier;
            break;
        default:
            if (!understeers) {
                out->action = CornerAction::kFullThrottleSooner;
            } else {
                out->action = moments_[slowest].brake > kBrakeOn ? CornerAction::kBrakeOffBeforeSlowest
                                                                 : CornerAction::kRotateThenThrottle;
            }
            break;
    }
}
