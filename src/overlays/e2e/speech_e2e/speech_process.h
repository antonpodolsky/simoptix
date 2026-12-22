// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The speech program (src\overlays\speech\, simoptix_speech.exe) as built, which a test starts with pipes of
// its own, and the list of the speech programs that run. Knows nothing about what the program must report.
#pragma once

#include <windows.h>

#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#include "shared/unique_handle.h"
#include "speech_reports.h"

// The built speech program.
std::filesystem::path SpeechProgramPath();

// How long the test waits for the end of a program that it has ended.
constexpr DWORD kKilledProgramMs = 5000;

// The process ids of the speech programs that run on this PC. False, with the reason, if Windows did not
// list the programs.
bool RunningSpeechPrograms(std::vector<DWORD>* ids, std::string* error);

// Waits until no speech program runs. False, with the reason, if one still runs after `seconds`.
bool WaitForNoSpeechProgram(double seconds, std::string* error);

struct SpeechOptions {
    std::filesystem::path model;  // the voice model's folder
    std::wstring address;         // where it downloads the model from. "": the program's own
    std::string sample;           // "": none
};

// A running speech program. It owns the process: destroying it ends the program.
class SpeechProcess {
public:
    SpeechProcess() = default;
    SpeechProcess(const SpeechProcess&) = delete;
    SpeechProcess& operator=(const SpeechProcess&) = delete;
    ~SpeechProcess();

    // False, with the reason, if it didn't start. Call it once.
    bool Launch(const SpeechOptions& options, std::string* error);

    // Gives it a line to speak.
    void Say(const std::string& line);
    void CloseInput() { input_.Reset(); }

    // Waits for its end. False if it still runs after `seconds`.
    bool WaitForEnd(double seconds, DWORD* exitCode) const;

    // What it reports. Closed at its end.
    SpeechReports reports;

private:
    void ReadReports();

    UniqueHandle process_;
    UniqueHandle input_;
    UniqueHandle output_;  // Launch sets it, and then the reader thread reads it
    std::thread reader_;
};
