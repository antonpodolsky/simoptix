// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// NewPasses: which zone passes the Coach Overlay reports: those that end while it reads the telemetry. When
// OBS shows the overlay again, the telemetry has also the last seconds before that. Thus the overlay sees the
// passes that ended while OBS hid it, if another overlay kept the reader on the corner data. These passes
// are old, so it does not log, show or speak them.
//
// Plain logic: it knows nothing of OBS, the log or the speech.
#pragma once

#include "shared/telemetry/telemetry_data.h"

class NewPasses {
public:
    // The overlay reads the telemetry from the moment `t` (performance-counter seconds): no pass from before
    // it is new.
    void StartAt(double t);

    // Reads the zone pass of the sample at `t`. True if the pass ended since the last call. Call it with
    // each sample, oldest first.
    bool Read(double t, const ZonePass& pass);

private:
    double start_ = 0;
    bool known_ = false;  // a sample since StartAt has set last_
    unsigned last_ = 0;   // the last sample's ZonePass::count
};
