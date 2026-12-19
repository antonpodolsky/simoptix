// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The speech program (overlays\speech\, simoptix_speech.exe) as built, which a test starts with pipes of its
// own, and the list of the speech programs that run. Knows nothing about what the program must report.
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

// The process ids of the speech programs that run on this PC.
std::vector<DWORD> RunningSpeechPrograms();

// Waits until no speech program runs. False if one still runs after `seconds`.
bool WaitForNoSpeechProgram(double seconds);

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
    bool WaitForEnd(double seconds, DWORD* exitCode);

    // What it reports. Closed at its end.
    SpeechReports reports;

private:
    void ReadReports();

    UniqueHandle process_;
    UniqueHandle input_;
    UniqueHandle output_;
    std::thread reader_;
};
