// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_voice.h"

#include <cmath>
#include <cstdio>

#include "coach_view.h"

namespace {

    // The smallest differences that the line gives as a reason.
    constexpr int kMinBrakeM = 5, kMinThrottleM = 5;
    constexpr int kMinSlowerKmh = 3;

    // The time in words: "1 tenth", "3 tenths", "1 second", "1.4 seconds".
    void TimeText(int tenths, char* out, size_t size) {
        if (tenths < 10) {
            snprintf(out, size, "%d %s", tenths, tenths == 1 ? "tenth" : "tenths");
            return;
        }

        if (tenths % 10 == 0) {
            snprintf(out, size, "%d %s", tenths / 10, tenths == 10 ? "second" : "seconds");
            return;
        }

        snprintf(out, size, "%d.%d seconds", tenths / 10, tenths % 10);
    }

    // The main reason on the entry side or the exit side, as a sentence, or "" for none. On entry the brakes
    // come first, on exit full throttle, and on both the slowest speed after them.
    void ReasonText(const ZonePass& pass, bool entry, char* out, size_t size) {
        const int brakeM = static_cast<int>(std::lround(pass.brakeEarlier));
        const int throttleM = static_cast<int>(std::lround(pass.throttleLater));
        const int slowerKmh = static_cast<int>(std::lround(pass.slowerApex * 3.6f));

        if (entry && brakeM >= kMinBrakeM) {
            snprintf(out, size, "Braked %d metres early.", brakeM);
            return;
        }

        if (!entry && throttleM >= kMinThrottleM) {
            snprintf(out, size, "Full throttle %d metres later.", throttleM);
            return;
        }

        if (slowerKmh >= kMinSlowerKmh) {
            snprintf(out, size, "Slowest speed %d kilometres an hour lower.", slowerKmh);
            return;
        }

        if (size > 0) {
            *out = 0;
        }
    }

}

bool VoiceLine(const ZonePass& pass, const CornerData* corner, char* out, size_t size) {
    const int tenths = static_cast<int>(std::lround(pass.lost * 10));

    if (!pass.compared || tenths <= 0) {
        return false;
    }

    const bool entry = pass.lostEntry >= pass.lostExit;
    char time[32], reason[64];
    TimeText(tenths, time, sizeof(time));
    ReasonText(pass, entry, reason, sizeof(reason));
    const char* action = corner ? ActionText(corner->action) : "";

    snprintf(
        out,
        size,
        "%s on %s.%s%s%s%s%s",
        time,
        entry ? "entry" : "exit",
        *reason ? " " : "",
        reason,
        *action ? " " : "",
        action,
        *action ? "." : ""
    );

    return true;
}
