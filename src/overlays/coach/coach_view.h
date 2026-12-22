// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CoachView: what the coach overlay shows of the telemetry's corner (src\shared\telemetry\telemetry_data.h,
// CornerData), part by part (design\README.md):
// - the trace: one column for each 1/200 of the last 12 s, up to the moment shown, so it moves to the
//   left as time goes on. A column shows its moments' worst state: over, under, at the limit or not rated, in
//   that order. Over rises above the line with the slip angle (1 to 3 times the peak), or to the top off
//   the road. The others go below it with the grip use (100 % to 50 %).
// - the stage line from the lift to now, or to the corner's end, with a notch at the turn-in, the slowest
//   point and full throttle, at least 2 columns apart. It moves with the trace, and leaves it at the left.
// - during the corner, the UNDER and OVER rows: the stage that holds most of each, and its share of the
//   corner's time. After it, the verdict: what happened and what to do, with the finding's stage marked
//   on the stage line. When the car leaves the corner's zone
//   (src\shared\telemetry\analyses\corner_reference.h), the pass's time against the zone's best pass replaces
//   the verdict's share.
// It shows the last corner until the next one counts. Before the first, the rows show a dash.
//
// Plain logic: it knows nothing of OBS, drawing or the shared memory.
#pragma once

#include <cstdint>
#include <vector>

#include "shared/telemetry/telemetry_data.h"

// One rated moment, as the overlay keeps it.
struct CoachMoment {
    double t;
    GripState state;
    OverKind overKind;
    float gripUse, slip;
};

// The moments of the last 2 minutes, oldest first: room is made once.
class CoachHistory {
public:
    CoachHistory();
    void Add(const CornerData& c);  // a corner's data with a moment (hasMoment)
    size_t Count() const { return count_; }
    const CoachMoment& At(size_t i) const;  // 0: the oldest

private:
    static constexpr size_t kSize = 12000;
    std::vector<CoachMoment> moments_;
    size_t first_ = 0, count_ = 0;
};

enum class CoachColour : uint8_t { kWhite, kUnder, kOver, kAtLimit, kFaint };

struct CoachColumn {
    bool drawn = false;
    CoachColour colour = CoachColour::kWhite;
    bool above = false;  // over the line (over), else below it
    float size = 0;      // 0 to 1 of the room above (14 px) or below (19 px) the line
};

struct CoachView {
    static constexpr int kColumns = 200;

    bool hasCorner = false;  // a corner has counted
    CoachColumn columns[kColumns];
    float ruleStart = 0, ruleEnd = 0;  // the stage line, in columns from the trace's left: none if not after
    int notchCount = 0;
    float notches[3] = {};
    bool marked = false;  // the finding's stage is marked on the stage line
    float markFrom = 0, markTo = 0;
    CoachColour markColour = CoachColour::kWhite;

    bool verdict = false;  // the corner has ended: the verdict replaces the rows

    // The rows. A share is a whole percentage; -1 before the first corner (a dash).
    const char* underDetail = "";
    char overDetail[40] = {};
    int underShare = -1, overShare = -1;
    CoachColour underColour = CoachColour::kWhite, overColour = CoachColour::kWhite;

    // The verdict: what happened, its share (-1: none), and what to do ("" for none).
    char why[48] = {};
    CoachColour whyColour = CoachColour::kWhite;
    int share = -1;
    const char* action = "";

    // In place of the share: the zone pass's time against the best pass (s, + slower).
    bool timed = false;
    float lost = 0;
};

// The view of `corner` (the newest corner data) at the moment `now`, with the moments in `history`.
// `pass`: the zone pass that ended after the corner, or null for none.
CoachView ViewOf(const CornerData& corner, const ZonePass* pass, const CoachHistory& history, double now);

// The action in words, as the verdict shows it: "Brake harder and shorter", or "" for none.
const char* ActionText(CornerAction action);

// The verdict in words, for the log: "Understeer on exit, 24 %: Brake off before the slowest point".
void VerdictText(const CornerData& corner, char* out, size_t size);

// The longest text of CornerText and of PassText, with its end, fits in this many characters.
inline constexpr size_t kCoachTextSize = 192;

// A closed corner (its verdict final) in words, for the log: "corner 3: 4.15 s, under 0.69 s, over 0.00 s: "
// and its VerdictText.
void CornerText(const CornerData& corner, char* out, size_t size);

// A zone pass in words, for the log: "zone 7: 21.06 s, +0.15 s (entry +0.10 s, exit +0.04 s), brakes +10.0 m
// earlier, slowest speed +3.1 km/h lower, full throttle +0.0 m later", with ", the best pass" if it is the
// zone's best now. It leaves out each difference that isn't known. A pass with an incident: "zone 7: 28.91 s,
// +8.00 s, an incident". A pass with no best pass to compare with: "zone 7: 21.06 s, the first pass".
void PassText(const ZonePass& pass, char* out, size_t size);
