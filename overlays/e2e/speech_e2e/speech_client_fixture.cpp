// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_client_fixture.h"

#include <chrono>
#include <memory>
#include <thread>

#include "overlays/coach/speech_client.h"
#include "overlays/e2e/speech_model.h"
#include "shared/log.h"
#include "shared/unique_handle.h"
#include "speech_process.h"

namespace {

    constexpr double kStopS = 2;
    constexpr DWORD kEndMs = 5000;

    // What the client logs. Static, because the log's function has no context.
    SpeechReports g_log;

    bool EndRunningProgram() {
        const std::vector<DWORD> programs = RunningSpeechPrograms();

        if (programs.size() != 1) {
            return false;
        }

        const UniqueHandle process(OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, programs[0]));

        return process && TerminateProcess(process.Get(), 1)
               && WaitForSingleObject(process.Get(), kEndMs) == WAIT_OBJECT_0;
    }

    void Call(const ClientStep& step, SpeechClient* client, ClientStepResult* out) {
        const double start = SpeechClock();

        if (step.action == ClientStep::Action::kStart) {
            client->Start(SpeechProgramPath().wstring(), step.voice, step.line);
        } else if (step.action == ClientStep::Action::kSay) {
            out->accepted = client->Say(step.line.c_str());
        } else if (step.action == ClientStep::Action::kStop) {
            client->Stop();
        }

        out->callS = SpeechClock() - start;
    }

    // Takes one step. False, with the reason, if its outcome did not come.
    bool Take(const ClientStep& step, SpeechClient* client, ClientStepResult* out, std::string* error) {
        const size_t logged = g_log.Count();
        Call(step, client, out);

        if (step.action == ClientStep::Action::kEndProgram && !EndRunningProgram()) {
            *error = "the test could not end the speech program";
            return false;
        }

        if (step.action == ClientStep::Action::kStop && !WaitForNoSpeechProgram(kStopS)) {
            *error = "the speech program did not end";
            return false;
        }

        if (!step.waitFor.empty() && !g_log.Wait(step.waitFor, logged, kReadyS + kLineS)) {
            *error = "no \"" + step.waitFor + "\" in the log. " + TextOf(g_log.From(logged));
            return false;
        }

        std::this_thread::sleep_for(std::chrono::duration<double>(step.thenWaitS));
        out->programs = RunningSpeechPrograms();

        return true;
    }

}

ClientStep StartVoice(const std::string& voice) {
    return {ClientStep::Action::kStart, voice, "", kSpeechReady};
}

ClientStep StartVoiceWithSample(const std::string& voice) {
    return {ClientStep::Action::kStart, voice, kVoiceLines[0], kSpeechSampleSpoken};
}

ClientStep SayLine() {
    return {ClientStep::Action::kSay, "", kVoiceLines[1], kSpeechSpoken};
}

ClientStep SayLineInVain() {
    return {ClientStep::Action::kSay, "", kVoiceLines[1], ""};
}

ClientStep StopVoice() {
    return {ClientStep::Action::kStop, "", "", ""};
}

ClientStep EndProgram() {
    return {ClientStep::Action::kEndProgram, "", "", kSpeechFailed};
}

ClientRun SpeechClientTest::RunClient(const std::vector<ClientStep>& steps) const {
    ClientRun run;
    const std::filesystem::path appData = OutFolder() / "appdata";

    if (!LinkSpeechModel(appData, &run.error)) {
        return run;
    }

    if (!SetEnvironmentVariableW(L"LOCALAPPDATA", appData.c_str())) {
        run.error = "%LOCALAPPDATA% was not set (error " + std::to_string(GetLastError()) + ")";
        return run;
    }

    SetCoreLog([](const char* line) { g_log.Add(line); });
    const size_t logged = g_log.Count();
    auto client = std::make_unique<SpeechClient>(nullptr);

    for (const ClientStep& step : steps) {
        ClientStepResult result;

        if (!Take(step, client.get(), &result, &run.error)) {
            run.error = "step " + std::to_string(run.steps.size() + 1) + ": " + run.error;
            break;
        }

        run.steps.push_back(result);
    }

    const double start = SpeechClock();
    client.reset();
    run.destroyS = SpeechClock() - start;
    run.programsAfter = RunningSpeechPrograms();
    run.log = g_log.From(logged);
    SetCoreLog(nullptr);

    return run;
}
