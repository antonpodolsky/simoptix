// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "voice_picks.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <utility>

#include "overlays/coach/coach_voice.h"

namespace {

    constexpr const char* kSample = "Coach Overlay: voice sample: ";
    constexpr const char* kSampleReport = "Coach Overlay: speech: sample ";
    constexpr const char* kSampleSpoken = "Coach Overlay: speech: sample spoken";
    constexpr const char* kSampleCutOff = "Coach Overlay: speech: sample cut off";
    constexpr const char* kReady = "Coach Overlay: speech: ready";
    constexpr const char* kFailed = "Coach Overlay: speech failed";

    // The log that a test reads, and its failed checks.
    struct Picks {
        std::string log;
        int failures = 0;

        void Check(bool ok, const std::string& what) {
            printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
            failures += ok ? 0 : 1;
        }

        // The log from the script's step `from` to its step `to`, or "" if the log lacks one of them.
        std::string Between(const std::string& from, const std::string& to) const {
            const size_t start = log.find("STEP " + from);
            const size_t end = log.find("STEP " + to, start);

            if (start == std::string::npos || end == std::string::npos) {
                return {};
            }

            return log.substr(start, end - start);
        }
    };

    int Count(const std::string& text, const std::string& what) {
        int count = 0;

        for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
            count++;
        }

        return count;
    }

    // "1 sample line, 1 spoken, 0 cut off"
    std::string Summary(const std::string& log) {
        return std::to_string(Count(log, kSample)) + " sample line(s), "
               + std::to_string(Count(log, kSampleSpoken)) + " spoken, "
               + std::to_string(Count(log, kSampleCutOff)) + " cut off";
    }

}

int CheckVoicePicks(
    const ObsCopy& obs,
    const std::filesystem::path& script,
    const std::filesystem::path& localAppData,
    const std::filesystem::path& logFile
) {
    printf("the voice sample (about a minute and a half)\n");

    ObsRun run;
    run.sources = {"simoptix_coach_overlay"};
    run.coachVoice = "af_heart";
    run.localAppData = localAppData;
    run.script = script;
    run.holdUntilLogged = "STEP end";
    run.holdUntilMs = 120000;
    run.holdMs = 500;

    Picks picks;
    std::string error;
    const bool ran = RunObs(obs, run, &picks.log, &error);
    std::ofstream(logFile, std::ios::binary) << picks.log;
    picks.Check(ran, ran ? "OBS ran and closed" : "OBS ran: " + error);

    const size_t first = picks.log.find("STEP open");
    const std::string loaded = picks.log.substr(0, first);
    picks.Check(
        first != std::string::npos && Count(loaded, kReady) == 1 && Count(loaded, kSample) == 0,
        "a scene that loads with a voice starts the speech program and speaks no sample"
    );

    const std::string others = picks.Between("open", "pick");
    picks.Check(
        !others.empty() && Count(others, kSample) == 0 && Count(others, kSampleReport) == 0
            && Count(others, kReady) == 0,
        "opening the properties, and a change of Theme and Debug: " + Summary(others)
    );

    char line[kVoiceLineSize];
    SampleVoiceLine(line, sizeof(line));
    const std::string one = picks.Between("pick", "pick two: the first");
    picks.Check(
        Count(one, std::string(kSample) + line) == 1 && Count(one, kSample) == 1
            && Count(one, kSampleSpoken) == 1 && Count(one, kSampleReport) == 1,
        "a selected voice: " + Summary(one) + ": " + line
    );

    const std::string two = picks.Between("pick two: the first", "pick before cancel");
    picks.Check(
        Count(two, kSample) == 2 && Count(two, kSampleSpoken) == 1,
        "two voices, one right after the other: " + Summary(two) + ", so only the second was heard to its end"
    );

    for (const auto& [step, next] : {std::pair("cancel", "pick before off"), std::pair("undo", "end")}) {
        const std::string back = picks.Between(step, next);
        picks.Check(
            Count(back, kSample) == 0 && Count(back, kSampleCutOff) == 1 && Count(back, kSampleSpoken) == 0
                && Count(back, kReady) == 1,
            std::string(step)
                + " while a sample plays cuts it off, and the voice from before speaks none: " + Summary(back)
        );
    }

    const std::string off = picks.Between("off", "late pick");
    picks.Check(
        Count(off, kSample) == 0 && Count(off, kSampleCutOff) == 1 && Count(off, kReady) == 0,
        "Off while a sample plays cuts it off: " + Summary(off)
    );

    const std::string late = picks.Between("late pick", "pick before undo");
    picks.Check(
        Count(late, kSample) == 1 && Count(late, kSampleSpoken) == 1 && Count(late, kSampleReport) == 1,
        "a selected voice whose callback comes after the update: " + Summary(late)
    );

    picks.Check(Count(picks.log, kFailed) == 0, "no failure of the speech");
    return picks.failures;
}
