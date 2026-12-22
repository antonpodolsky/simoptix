// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_voice.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>

#include "coach_view.h"

namespace {

    // The smallest differences that the line gives as a reason.
    constexpr int kMinBrakeM = 5, kMinThrottleM = 5;
    constexpr int kMinSlowerKmh = 3;

    constexpr const char* kSmallNumbers[] = {
        "zero",     "one",     "two",     "three",     "four",     "five",     "six",
        "seven",    "eight",   "nine",    "ten",       "eleven",   "twelve",   "thirteen",
        "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen",
    };
    constexpr const char* kTens[] = {
        "",
        "",
        "twenty",
        "thirty",
        "forty",
        "fifty",
        "sixty",
        "seventy",
        "eighty",
        "ninety",
    };
    constexpr int kMaxNumber = 999;

    // 0 to 999 in words: "twelve", "forty five", "one hundred and five". A larger number is spoken as 999.
    std::string NumberText(int number) {
        number = std::min(number, kMaxNumber);

        if (number >= 100) {
            const std::string hundreds = std::string(kSmallNumbers[number / 100]) + " hundred";
            return number % 100 == 0 ? hundreds : hundreds + " and " + NumberText(number % 100);
        }

        if (number >= 20) {
            const std::string tens = kTens[number / 10];
            return number % 10 == 0 ? tens : tens + " " + kSmallNumbers[number % 10];
        }

        return kSmallNumbers[number];
    }

    static_assert(kIncidentS <= 1, "TimeText has no words for more than a second");

    // The time in words, as the start of a sentence: "One tenth", "Three tenths", "One second". A pass that
    // lost more had an incident, and gets no line.
    std::string TimeText(int tenths) {
        if (tenths >= 10) {
            return "One second";
        }

        std::string text = NumberText(tenths) + (tenths == 1 ? " tenth" : " tenths");
        text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    // The main reason on the entry side or the exit side, as a sentence, or "" for none. On entry the brakes
    // come first, on exit full throttle, and on both the slowest speed after them.
    std::string ReasonText(const ZonePass& pass, bool entry) {
        // A difference that isn't known is 0, which is never large enough.
        const int brakeM = static_cast<int>(std::lround(pass.brakeEarlier.value));
        const int throttleM = static_cast<int>(std::lround(pass.throttleLater.value));
        const int slowerKmh = static_cast<int>(std::lround(pass.slowestLower.value * 3.6f));

        if (entry && brakeM >= kMinBrakeM) {
            return "Braked " + NumberText(brakeM) + " metres early.";
        }

        if (!entry && throttleM >= kMinThrottleM) {
            return "Full throttle " + NumberText(throttleM) + " metres later.";
        }

        if (slowerKmh >= kMinSlowerKmh) {
            return "Slowest speed " + NumberText(slowerKmh) + " kilometres an hour lower.";
        }

        return {};
    }

}

bool VoiceLine(const ZonePass& pass, const CornerData* corner, char* out, size_t size) {
    const int tenths = static_cast<int>(std::lround(pass.lost * 10));

    if (!pass.compared || pass.incident || tenths <= 0) {
        return false;
    }

    const bool entry = pass.lostSides.entry >= pass.lostSides.exit;
    const std::string reason = ReasonText(pass, entry);
    const std::string action = corner ? ActionText(corner->action) : "";
    std::string line = TimeText(tenths);

    if (pass.lostSides.known) {
        line += entry ? " on entry" : " on exit";
    }

    line += ".";

    if (!reason.empty()) {
        line += " " + reason;
    }

    if (!action.empty()) {
        line += " " + action + ".";
    }

    snprintf(out, size, "%s", line.c_str());
    return true;
}

void SampleVoiceLine(char* out, size_t size) {
    ZonePass pass = {};
    pass.compared = true;
    pass.lost = 0.3f;
    pass.lostSides = {true, pass.lost, 0};
    pass.brakeEarlier = {true, 12};

    CornerData corner = {};
    corner.action = CornerAction::kBrakeHarderAndShorter;
    (void)VoiceLine(pass, &corner, out, size);  // never false: the pass lost time, with no incident
}
