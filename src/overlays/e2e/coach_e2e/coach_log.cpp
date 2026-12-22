// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_log.h"

#include <cstdlib>
#include <cstring>

#include "shared/e2e/log_lines.h"
#include "shared/e2e/obs_names.h"

namespace {

    // "Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: ..."
    CoachCorner ReadCorner(const std::string& line) {
        CoachCorner corner;
        corner.line = line;

        char* next = nullptr;
        corner.number = static_cast<unsigned>(strtoul(line.c_str() + strlen(kCornerLine), &next, 10));

        if (next[0] == ':' && next[1] == ' ') {
            corner.time = strtod(next + 2, nullptr);
        }

        const size_t over = line.find("over ");
        const size_t verdict = over == std::string::npos ? over : line.find(": ", over);

        if (verdict != std::string::npos) {
            corner.verdict = line.substr(verdict + 2);
        }

        return corner;
    }

    // Finds the number after `text` in `line`. False if the line doesn't have the text.
    bool NumberAfter(const std::string& line, const char* text, double* number) {
        const size_t at = line.find(text);

        if (at == std::string::npos) {
            return false;
        }

        *number = strtod(line.c_str() + at + strlen(text), nullptr);
        return true;
    }

    // "Coach Overlay: zone 7: 21.06 s, +0.15 s (entry ...), ..., slowest speed +3.1 km/h lower, ..."
    CoachPass ReadPass(const std::string& line) {
        CoachPass pass;
        pass.line = line;
        pass.zone = static_cast<unsigned>(strtoul(line.c_str() + strlen(kZonePassLine), nullptr, 10));
        pass.compared = line.find("the first pass") == std::string::npos;
        pass.best = line.find("the best pass") != std::string::npos;
        pass.incident = line.find("an incident") != std::string::npos;

        if (pass.compared) {
            (void)NumberAfter(line, " s, ", &pass.lost);  // the line of each compared pass has it
        }

        pass.hasSides = line.find("(entry ") != std::string::npos;
        pass.hasBrakeEarlier = line.find("brakes ") != std::string::npos;
        pass.hasSlowestLower = NumberAfter(line, "slowest speed ", &pass.slowestLowerKmh);
        pass.hasThrottleLater = NumberAfter(line, "full throttle ", &pass.throttleLaterM);

        return pass;
    }

}

CoachLog ReadCoachLog(const std::string& log) {
    CoachLog out;

    for (const std::string& line : LinesOf(log)) {
        // OBS puts the time and the plugin's tag before the overlay's text.
        const size_t start = line.find(kOverlayLine);

        if (start == std::string::npos) {
            continue;
        }

        const std::string text = line.substr(start);

        if (StartsWith(text, kCornerLine)) {
            out.corners.push_back(ReadCorner(text));
        } else if (StartsWith(text, kZonePassLine)) {
            out.passes.push_back(ReadPass(text));
        } else if (StartsWith(text, kSpokenLine)) {
            out.voiceLines.push_back({static_cast<unsigned>(out.passes.size()), text});
        }
    }

    return out;
}
