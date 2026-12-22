// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "voice_sample_log.h"

#include <cstring>

#include "coach_log.h"
#include "overlays/e2e/speech_log.h"
#include "shared/e2e/log_lines.h"

std::vector<VoiceSampleStep> ReadVoiceSampleLog(const std::string& obsLog) {
    std::vector<VoiceSampleStep> steps(1);

    for (const std::string& line : LinesOf(obsLog)) {
        // OBS puts the time, and the script's name or the plugin's tag, before the text.
        const size_t step = line.find(kStepLine);

        if (step != std::string::npos) {
            steps.emplace_back();
            steps.back().name = line.substr(step + strlen(kStepLine));
            continue;
        }

        const size_t overlay = line.find(kOverlayLine);

        if (overlay == std::string::npos) {
            continue;
        }

        const std::string text = line.substr(overlay);
        steps.back().log += text + "\n";

        if (StartsWith(text, kSampleLine)) {
            steps.back().samples.push_back(text.substr(strlen(kSampleLine)));
        }

        steps.back().ready += StartsWith(text, kSpeechReady) ? 1 : 0;
        steps.back().spoken += StartsWith(text, kSpeechSampleSpoken) ? 1 : 0;
        steps.back().cutOff += StartsWith(text, kSpeechSampleCutOff) ? 1 : 0;
    }

    return steps;
}
