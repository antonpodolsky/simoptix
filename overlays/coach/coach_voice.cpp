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

    // The time in words, as the start of a sentence: "One tenth", "Three tenths", "One second",
    // "One point four seconds".
    std::string TimeText(int tenths) {
        std::string text;

        if (tenths < 10) {
            text = NumberText(tenths) + (tenths == 1 ? " tenth" : " tenths");
        } else if (tenths % 10 == 0) {
            text = NumberText(tenths / 10) + (tenths == 10 ? " second" : " seconds");
        } else {
            text = NumberText(tenths / 10) + " point " + NumberText(tenths % 10) + " seconds";
        }

        text[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
        return text;
    }

    // The main reason on the entry side or the exit side, as a sentence, or "" for none. On entry the brakes
    // come first, on exit full throttle, and on both the slowest speed after them.
    std::string ReasonText(const ZonePass& pass, bool entry) {
        const int brakeM = static_cast<int>(std::lround(pass.brakeEarlier));
        const int throttleM = static_cast<int>(std::lround(pass.throttleLater));
        const int slowerKmh = static_cast<int>(std::lround(pass.slowerApex * 3.6f));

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

    if (!pass.compared || tenths <= 0) {
        return false;
    }

    const bool entry = pass.lostEntry >= pass.lostExit;
    const std::string reason = ReasonText(pass, entry);
    const std::string action = corner ? ActionText(corner->action) : "";
    std::string line = TimeText(tenths) + (entry ? " on entry." : " on exit.");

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
    pass.lost = pass.lostEntry = 0.3f;
    pass.brakeEarlier = 12;

    CornerData corner = {};
    corner.action = CornerAction::kBrakeHarderAndShorter;
    (void)VoiceLine(pass, &corner, out, size);  // false only for a pass that lost no time
}
