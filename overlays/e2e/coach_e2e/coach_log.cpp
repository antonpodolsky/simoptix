// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_log.h"

#include <cstdlib>
#include <cstring>
#include <sstream>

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

    // "Coach Overlay: zone 7: 21.06 s, +0.15 s (entry ...), ..., slowest speed +3.1 km/h lower, ..."
    CoachPass ReadPass(const std::string& line) {
        CoachPass pass;
        pass.line = line;
        pass.zone = static_cast<unsigned>(strtoul(line.c_str() + strlen(kZonePassLogged), nullptr, 10));
        pass.compared = line.find("the first pass") == std::string::npos;
        pass.best = line.find("the best pass") != std::string::npos;

        constexpr const char* kApexText = "slowest speed ";
        const size_t lost = line.find(" s, ");
        const size_t apex = line.find(kApexText);

        if (pass.compared && lost != std::string::npos && apex != std::string::npos) {
            pass.lost = strtod(line.c_str() + lost + strlen(" s, "), nullptr);
            pass.slowerApexKmh = strtod(line.c_str() + apex + strlen(kApexText), nullptr);
        }

        return pass;
    }

}

CoachLog ReadCoachLog(const std::string& log) {
    CoachLog out;
    std::istringstream lines(log);
    std::string line;

    while (std::getline(lines, line)) {
        // OBS puts the time and the plugin's tag before the overlay's text.
        const size_t start = line.find(kOverlayLine);

        if (start == std::string::npos) {
            continue;
        }

        std::string text = line.substr(start);

        while (!text.empty() && text.back() == '\r') {
            text.pop_back();
        }

        if (text.rfind(kCornerLine, 0) == 0) {
            out.corners.push_back(ReadCorner(text));
        } else if (text.rfind(kZonePassLogged, 0) == 0) {
            out.passes.push_back(ReadPass(text));
        } else if (text.rfind(kSpokenLine, 0) == 0 && text.rfind(kSpeakerReady, 0) != 0) {
            out.voiceLines.push_back({static_cast<unsigned>(out.passes.size()), text});
        }
    }

    return out;
}
