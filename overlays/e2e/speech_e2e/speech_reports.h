// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lines that the speech program reports, or that the plugin's client logs, with the time of each one. One
// thread adds them, and the test waits for them. Knows nothing about which lines are right.
#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

// What the speech program reports (speech_main.cpp), as the tests look for it: the start of a report, or a
// part of it.
constexpr const char* kReady = "ready";
constexpr const char* kHalfDownloaded = "downloading the voice model: 50 %";
constexpr const char* kSpoken = "spoken (";
constexpr const char* kCutOff = "cut off";
constexpr const char* kSample = "sample ";
constexpr const char* kSampleSpoken = "sample spoken (";
constexpr const char* kSampleCutOff = "sample cut off";
constexpr const char* kFirstSound = "first sound after ";  // in a report of a line or of the sample
constexpr const char* kError = "error: ";
constexpr const char* kRefusedFile = "the download isn't the expected file";  // in an error

struct SpeechReport {
    double t = 0;  // on the clock of SpeechClock
    std::string text;
};

// Seconds since some time in the past.
double SpeechClock();

class SpeechReports {
public:
    void Add(const std::string& line);
    // No more lines come. A Wait then returns at once.
    void Close();

    // Waits until a line that starts with `text` has come, from line number `from` on. False if none came
    // within `seconds`.
    bool Wait(const std::string& text, size_t from, double seconds);

    size_t Count() const;
    // The lines from line number `from` on.
    std::vector<SpeechReport> From(size_t from) const;

private:
    mutable std::mutex mutex_;  // for the members below
    std::condition_variable wake_;
    std::vector<SpeechReport> lines_;
    bool closed_ = false;
};

// The lines that start with `text`.
std::vector<SpeechReport>
ReportsThatStartWith(const std::vector<SpeechReport>& reports, const std::string& text);

// All the lines as one text, for a test's message.
std::string TextOf(const std::vector<SpeechReport>& reports);
