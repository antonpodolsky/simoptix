// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

    constexpr double kSpanS = 12;        // the trace's span, up to the moment shown
    constexpr float kNotchGap = 2;       // columns between notches, at least
    constexpr float kUnderRange = 0.5f;  // grip use from 100 % down to 50 % fills the room below the line
    constexpr float kSlipFrom = 1, kSlipRange = 2;  // slip from 1 to 3 times the peak fills the room above
    constexpr float kMinSize = 1.0f / 19;           // a column below the line is at least 1 px
    constexpr float kUnknown = -1e6f;               // a point of the corner that isn't known yet

    const char* const kStageLower[kCornerStages] =
        {"under braking", "on entry", "on exit", "at full throttle"};
    const char* const kStageUpper[kCornerStages] =
        {"Under braking", "On entry", "On exit", "At full throttle"};
    const char* const kOverName[3] = {"Off road", "Front slide", "Rear slide"};  // in OverKind order

    const char* FindingName(CornerFinding f) {
        switch (f) {
            case CornerFinding::kAtLimit:
                return "At the limit";
            case CornerFinding::kSpareGrip:
                return "Spare grip";
            case CornerFinding::kUndersteer:
                return "Understeer";
            case CornerFinding::kFrontSlide:
                return "Front slide";
            case CornerFinding::kRearSlide:
                return "Rear slide";
            case CornerFinding::kOffRoad:
                return "Off road";
            default:
                return "";
        }
    }

}

const char* ActionText(CornerAction a) {
    switch (a) {
        case CornerAction::kBrakeHarderAndShorter:
            return "Brake harder and shorter";
        case CornerAction::kTurnInEarlier:
            return "Turn in earlier, carry more speed";
        case CornerAction::kLessLock:
            return "Less lock: the front is scrubbing";
        case CornerAction::kFullThrottleSooner:
            return "Full throttle sooner";
        case CornerAction::kRotateThenThrottle:
            return "Rotate the car, then full throttle";
        case CornerAction::kBrakeOffBeforeSlowest:
            return "Brake off before the slowest point";
        case CornerAction::kTurnInSlower:
            return "Turn in slower, with less lock";
        case CornerAction::kLessLockBeforeThrottle:
            return "Less lock before the throttle";
        case CornerAction::kReleaseBrakeSlower:
            return "Release the brake more slowly";
        case CornerAction::kLessThrottleLater:
            return "Less throttle, later";
        case CornerAction::kLessEntrySpeed:
            return "Less entry speed, or a later apex";
        default:
            return "";
    }
}

namespace {

    CoachColour FindingColour(CornerFinding f) {
        switch (f) {
            case CornerFinding::kAtLimit:
                return CoachColour::kAtLimit;
            case CornerFinding::kSpareGrip:
            case CornerFinding::kUndersteer:
                return CoachColour::kUnder;
            default:
                return CoachColour::kOver;
        }
    }

    int Share(float part, float time) {
        return time > 0 ? static_cast<int>(std::lround(100.0 * part / time)) : 0;
    }

    // Which of two moments a column shows: the worse state, then the worse value.
    int Rank(GripState s) {
        switch (s) {
            case GripState::kOver:
                return 3;
            case GripState::kUnder:
                return 2;
            case GripState::kAtLimit:
                return 1;
            default:
                return 0;
        }
    }

    bool Worse(const CoachMoment& a, const CoachMoment& b) {
        if (Rank(a.state) != Rank(b.state)) {
            return Rank(a.state) > Rank(b.state);
        }
        return a.state == GripState::kOver ? a.slip > b.slip : a.gripUse < b.gripUse;
    }

    CoachColumn ColumnOf(const CoachMoment& m) {
        CoachColumn c;
        c.drawn = true;

        if (m.state == GripState::kOver) {
            c.above = true;
            c.colour = CoachColour::kOver;
            c.size = m.overKind == OverKind::kOffRoad
                         ? 1
                         : std::clamp((m.slip - kSlipFrom) / kSlipRange, 0.0f, 1.0f);
            return c;
        }

        c.colour = m.state == GripState::kUnder     ? CoachColour::kUnder
                   : m.state == GripState::kAtLimit ? CoachColour::kAtLimit
                                                    : CoachColour::kFaint;
        c.size = std::clamp((1 - m.gripUse) / kUnderRange, kMinSize, 1.0f);
        return c;
    }

}

CoachHistory::CoachHistory() : moments_(kSize) {}

void CoachHistory::Add(const CornerData& c) {
    const size_t at = (first_ + count_) % kSize;
    moments_[at] = {c.t, c.state, c.overKind, c.gripUse, c.slip};

    if (count_ < kSize) {
        count_++;
    } else {
        first_ = (first_ + 1) % kSize;
    }
}

const CoachMoment& CoachHistory::At(size_t i) const {
    return moments_[(first_ + i) % kSize];
}

CoachView ViewOf(const CornerData& corner, const ZonePass* pass, const CoachHistory& history, double now) {
    CoachView view;
    const double start = now - kSpanS;
    auto column = [&](double t) { return static_cast<float>((t - start) / kSpanS * CoachView::kColumns); };

    // The trace: each column's worst moment, of the last 12 s.
    CoachMoment worst[CoachView::kColumns];
    bool any[CoachView::kColumns] = {};

    for (size_t i = 0; i < history.Count(); i++) {
        const CoachMoment& m = history.At(i);
        if (m.t < start || m.t > now) {
            continue;
        }
        const int c = std::min(static_cast<int>(column(m.t)), CoachView::kColumns - 1);
        if (!any[c] || Worse(m, worst[c])) {
            worst[c] = m;
            any[c] = true;
        }
    }

    for (int c = 0; c < CoachView::kColumns; c++) {
        if (any[c]) {
            view.columns[c] = ColumnOf(worst[c]);
        }
    }

    if (corner.corner == 0) {
        return view;
    }

    view.hasCorner = true;
    const double last = corner.ended ? corner.end : now;

    // The stage line and its notches, kept apart, while they are in the trace's span.
    view.ruleStart = std::max(column(corner.lift), 0.0f);
    view.ruleEnd = std::min(column(last), static_cast<float>(CoachView::kColumns));
    const double points[3] = {corner.turnIn, corner.slowest, corner.fullThrottle};
    float previous = column(corner.lift) - kNotchGap;
    // Where each stage starts on the line, and where the last ends: kUnknown while unknown. A point before
    // the trace's span has a column below 0.
    float stageAt[kCornerStages + 1] = {column(corner.lift), kUnknown, kUnknown, kUnknown, view.ruleEnd};

    for (int i = 0; i < 3; i++) {
        if (points[i] <= 0) {
            continue;
        }
        const float x = std::max(column(points[i]), previous + kNotchGap);
        stageAt[i + 1] = x;
        previous = x;

        if (x >= 0) {
            view.notches[view.notchCount++] = x;
        }
    }

    if (!corner.ended) {
        view.underShare = Share(corner.under, corner.time);
        view.overShare = Share(corner.over, corner.time);
        view.underColour = corner.underFound ? CoachColour::kUnder : CoachColour::kWhite;
        view.overColour = corner.overFound ? CoachColour::kOver : CoachColour::kWhite;
        view.underDetail = corner.under > 0 ? kStageUpper[static_cast<int>(corner.underStage)] : "";

        if (corner.over > 0) {
            snprintf(
                view.overDetail,
                sizeof(view.overDetail),
                "%s %s",
                kOverName[static_cast<int>(corner.overStageKind)],
                kStageLower[static_cast<int>(corner.overStage)]
            );
        }
        return view;
    }

    // The verdict.
    view.verdict = true;
    view.whyColour = FindingColour(corner.finding);
    view.action = ActionText(corner.action);
    if (pass && pass->compared) {
        view.timed = true;
        view.lost = pass->lost;
    }

    if (corner.finding == CornerFinding::kAtLimit) {
        snprintf(view.why, sizeof(view.why), "%s", FindingName(corner.finding));
        return view;
    }

    snprintf(
        view.why,
        sizeof(view.why),
        "%s %s",
        FindingName(corner.finding),
        kStageLower[static_cast<int>(corner.findingStage)]
    );
    view.share = static_cast<int>(std::lround(100.0 * corner.findingShare));

    // The finding's stage on the stage line: between its notches (the next known one ends it).
    const int st = static_cast<int>(corner.findingStage);
    if (stageAt[st] > kUnknown) {
        int next = st + 1;
        while (stageAt[next] <= kUnknown) {
            next++;
        }
        view.marked = true;
        view.markFrom = std::max(stageAt[st], view.ruleStart);
        view.markTo = std::min(stageAt[next], view.ruleEnd);
        view.markColour = view.whyColour;
    }

    return view;
}

void VerdictText(const CornerData& corner, char* out, size_t size) {
    const char* action = ActionText(corner.action);

    if (corner.finding == CornerFinding::kAtLimit) {
        snprintf(out, size, "At the limit");
        return;
    }

    snprintf(
        out,
        size,
        "%s %s, %d %%%s%s",
        FindingName(corner.finding),
        kStageLower[static_cast<int>(corner.findingStage)],
        static_cast<int>(std::lround(100.0 * corner.findingShare)),
        *action ? ": " : "",
        action
    );
}

void CornerText(const CornerData& corner, char* out, size_t size) {
    char verdict[96];
    VerdictText(corner, verdict, sizeof(verdict));

    snprintf(
        out,
        size,
        "corner %u: %.2f s, under %.2f s, over %.2f s: %s",
        corner.corner,
        corner.time,
        corner.under,
        corner.over,
        verdict
    );
}

namespace {

    // `v` rounded to `step`, so that a value that rounds to 0 isn't written with a minus.
    float Rounded(float v, float step) {
        return std::round(v / step) * step + 0.0f;
    }

    // Adds `value` to `text`, between `label` and `unit`. Adds nothing if it isn't known.
    void AddDifference(std::string* text, const char* label, PassDifference value, const char* unit) {
        if (!value.known) {
            return;
        }

        char part[64];
        snprintf(part, sizeof(part), ", %s %+.1f %s", label, Rounded(value.value, 0.1f), unit);
        *text += part;
    }

    // The line's differences from the best pass, those that are known.
    std::string DifferencesText(const ZonePass& pass) {
        std::string text;

        if (pass.lostSides.known) {
            char sides[64];
            snprintf(
                sides,
                sizeof(sides),
                " (entry %+.2f s, exit %+.2f s)",
                Rounded(pass.lostSides.entry, 0.01f),
                Rounded(pass.lostSides.exit, 0.01f)
            );
            text += sides;
        }

        const PassDifference slowestLowerKmh = {pass.slowestLower.known, pass.slowestLower.value * 3.6f};
        AddDifference(&text, "brakes", pass.brakeEarlier, "m earlier");
        AddDifference(&text, "slowest speed", slowestLowerKmh, "km/h lower");
        AddDifference(&text, "full throttle", pass.throttleLater, "m later");

        return text;
    }

}

void PassText(const ZonePass& pass, char* out, size_t size) {
    if (!pass.compared) {
        snprintf(out, size, "zone %u: %.2f s, the first pass", pass.zone, pass.time);
        return;
    }

    snprintf(
        out,
        size,
        "zone %u: %.2f s, %+.2f s%s%s%s",
        pass.zone,
        pass.time,
        Rounded(pass.lost, 0.01f),
        DifferencesText(pass).c_str(),
        pass.incident ? ", an incident" : "",
        pass.best ? ", the best pass" : ""
    );
}
