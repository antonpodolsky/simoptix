// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixtures of the speech test: each run starts the speech program as built (speech_process.h), without
// OBS, and returns what it reported. Knows nothing about what the program must report (speech_expect.h).
#pragma once

#include <windows.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "speech_reports.h"

constexpr double kReadyS = 60;    // the model's check and load, on a busy PC
constexpr double kLineS = 20;     // a whole line, spoken
constexpr double kEndWaitS = 10;  // for the program's end, longer than a test allows (speech_expect.cpp)

// Some of the overlay's lines (src\overlays\coach\coach_voice.h), of different lengths.
constexpr const char* kVoiceLines[] = {
    "Three tenths on entry. Braked twelve metres early. Brake harder and shorter.",
    "One tenth on exit. Full throttle sooner.",
    "One point four seconds on entry. Slowest speed six kilometres an hour lower. Turn in earlier, carry "
    "more speed.",
    "Five tenths on exit. Full throttle eighteen metres later. Rotate the car, then full throttle.",
    "Two tenths on entry. Less lock: the front is scrubbing.",
    "One second on entry. Braked twenty five metres early. Brake off before the slowest point.",
    "Seven tenths on exit. Slowest speed four kilometres an hour lower. Less lock before the throttle.",
    "Four tenths on entry. Turn in slower, with less lock.",
    "Two point three seconds on entry. Braked forty metres early. Release the brake more slowly.",
    "Six tenths on exit. Full throttle eight metres later. Less throttle, later.",
};

// Checks that no speech program runs, and makes the test's folder and the tests' copy of the voice model. The
// first run downloads the copy (366 MB).
class SpeechTest : public testing::Test {
protected:
    void SetUp() override;
    // Deletes the test's folder, which can have a copy of the voice model.
    void TearDown() override;

    static std::filesystem::path OutFolder();
};

// A line that a run gives the program, `afterS` after the line before it, or after the program was ready.
struct SpokenLine {
    std::string text;
    double afterS = 0;
};

struct SpeechSetup {
    std::string sample;  // the program's --sample, or "" for none
    std::vector<SpokenLine> lines;
    bool waitForReady = true;         // before the first line
    bool closeWhileSpeaking = false;  // closes the program's input 0.5 s after the last line
};

struct SpeechRun {
    std::vector<SpeechReport> reports;
    double readyT = 0;              // when it reported that it was ready
    std::vector<double> lineTimes;  // when it got each line
    double endS = 0;                // from the close of its input to its end
    DWORD exitCode = 0;
    std::string error;  // why the run failed, or empty
};

class SpeechProgramTest : public SpeechTest {
protected:
    // Waits until the program has spoken the last line. Then it closes the program's input, and waits for its
    // end.
    SpeechRun RunSpeechProgram(const SpeechSetup& setup) const;
};
