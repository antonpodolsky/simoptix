// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// CoachReports: what the Coach Overlay logs, speaks and shows as it reads the telemetry, sample by sample:
// - each corner one time, once its verdict is final
// - each zone pass that ends while the overlay reads the telemetry. When OBS shows the overlay again, the
//   telemetry also has the last seconds before that. Thus the overlay reads the passes that ended while OBS
//   hid it, if another Coach Overlay kept the reader on the corner data. These passes are old, so the
//   overlay ignores them.
// - the corner that a pass goes with: the one that ended during the pass. In a zone where the car went too
//   slowly for a corner to count, the newest corner is an earlier zone's, and its verdict says nothing about
//   this pass.
//
// Plain logic: it knows nothing of OBS, the log or the speech.
#pragma once

#include "shared/telemetry/telemetry_data.h"

// What is new in one sample's corner data.
struct CoachReport {
    bool cornerClosed = false;   // the corner's verdict is final now
    bool passEnded = false;      // a zone pass ended
    bool passHasCorner = false;  // ...and the corner ended during that pass
};

class CoachReports {
public:
    // The overlay reads the telemetry from the moment `t` (performance-counter seconds): a pass that ended
    // before it isn't new.
    void StartAt(double t);

    // Returns what is new in `corner`, the corner data of the sample at `t`. Call it with each sample,
    // oldest first. `session`: the sample's driving session, in which the corners are counted.
    CoachReport Read(double t, unsigned session, const CornerData& corner);

    // The zone pass that the newest corner ended during, whose time goes in the verdict, or null. The
    // analysis knows a corner's end about 0.6 s late, so the car can leave the zone before that. Then the
    // pass is here once the end is known.
    const ZonePass* VerdictPass() const { return hasPass_ ? &pass_ : nullptr; }

private:
    double start_ = 0;
    unsigned closedSession_ = 0, closedCorner_ = 0;  // the last corner reported as closed
    bool hasPassCount_ = false;                      // a sample since StartAt has set passCount_
    unsigned passCount_ = 0;                         // the newest sample's ZonePass::count
    ZonePass lastPass_ = {};                         // the last pass reported
    double lastPassEnd_ = 0;                         // performance-counter seconds
    ZonePass pass_ = {};                             // the last pass that a corner ended during
    double passCornerEnd_ = 0;                       // the end of that corner (CornerData::end)
    bool hasPass_ = false;                           // that corner is the newest
};
