// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "new_passes.h"

void NewPasses::StartAt(double t) {
    start_ = t;
    known_ = false;
}

bool NewPasses::Read(double t, const ZonePass& pass) {
    const bool changed = known_ && pass.count != last_;
    known_ = true;
    last_ = pass.count;

    // A count of 0 is a new driving session, with no pass yet.
    return changed && pass.count > 0 && t >= start_;
}
