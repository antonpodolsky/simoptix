// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "scenario.h"

const char* SmoothingName(int smoothing) {
    return smoothing == 0 ? "Instant" : "Look-ahead";
}

bool UsesOpenXr(const Scenario& sc) {
    const auto source = sc.settings.find("frame_source");
    return source != sc.settings.end() && source->second == "openxr";
}
