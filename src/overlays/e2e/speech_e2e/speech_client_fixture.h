// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the speech test's client: calls the plugin's client of the speech program
// (src\overlays\coach\speech_client.h) as the Coach Overlay does, step by step, and returns what each step
// did and logged. Knows nothing about what the client must do (speech_client_expect.h).
#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "overlays/e2e/speech_log.h"
#include "speech_fixture.h"

// One call of the client, or the end of its program.
struct ClientStep {
    enum class Action { kStart, kSay, kStop, kEndProgram };

    Action action = Action::kStart;
    std::string voice;     // kStart
    std::string line;      // kSay: the line. kStart: the sample, or "" for none
    std::string waitFor;   // the start of the log line that ends the step, or "" for none
    double thenWaitS = 0;  // after that
};

// The steps that the tests take. Each one waits for its outcome in the log, unless it has none.
ClientStep StartVoice(const std::string& voice);
ClientStep StartVoiceWithSample(const std::string& voice);
ClientStep SayLine();
// The client takes no line, so the step has no outcome.
ClientStep SayLineInVain();
// Waits until the program has ended.
ClientStep StopVoice();
// Ends the program from outside, as a crash does.
ClientStep EndProgram();

struct ClientStepResult {
    double callS = 0;             // how long the client's call took
    bool accepted = false;        // kSay: the client took the line
    std::vector<DWORD> programs;  // the speech programs that ran at its end
};

struct ClientRun {
    std::vector<ClientStepResult> steps;
    std::vector<SpeechReport> log;
    double destroyS = 0;               // how long the client's destructor took
    std::vector<DWORD> programsAfter;  // the speech programs that ran after the destructor
    std::string error;                 // why the run failed, or empty
};

class SpeechClientTest : public SpeechTest {
protected:
    // Takes the steps with one client, and then destroys it.
    ClientRun RunClient(const std::vector<ClientStep>& steps) const;
};
