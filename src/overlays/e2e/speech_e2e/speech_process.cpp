// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_process.h"

#include <chrono>

#include "shared/e2e/test_files.h"
#include "shared/e2e/test_requirements.h"

namespace {

    // A pipe whose end for the program is `child`, and whose other end stays here.
    bool MakePipe(UniqueHandle* read, UniqueHandle* write, const UniqueHandle* child) {
        return CreatePipe(read->Receive(), write->Receive(), nullptr, 0)
               && SetHandleInformation(child->Get(), HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    }

}

fs::path SpeechProgramPath() {
    return RepoFolder() / "src" / "overlays" / "speech" / "bin" / "simoptix_speech.exe";
}

bool RunningSpeechPrograms(std::vector<DWORD>* ids, std::string* error) {
    return RunningPrograms(SpeechProgramPath().filename().c_str(), ids, error);
}

bool WaitForNoSpeechProgram(double seconds, std::string* error) {
    const double end = SpeechClock() + seconds;
    std::vector<DWORD> programs;

    while (SpeechClock() < end) {
        if (!RunningSpeechPrograms(&programs, error)) {
            return false;
        }

        if (programs.empty()) {
            return true;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    *error = "a speech program still runs";

    return false;
}

SpeechProcess::~SpeechProcess() {
    if (process_) {
        (void)TerminateProcess(process_.Get(), 0);  // it can have ended already
        // The next test checks that no speech program runs.
        (void)WaitForSingleObject(process_.Get(), kKilledProgramMs);
    }

    if (reader_.joinable()) {
        reader_.join();
    }
}

bool SpeechProcess::Launch(const SpeechOptions& options, std::string* error) {
    UniqueHandle programInput;
    UniqueHandle programOutput;

    if (!MakePipe(&programInput, &input_, &programInput)) {
        *error = "no pipe for the speech program's input (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    if (!MakePipe(&output_, &programOutput, &programOutput)) {
        *error = "no pipe for the speech program's output (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    const fs::path exe = SpeechProgramPath();

    std::wstring command = L"\"" + exe.wstring() + L"\" --voice af_heart --model \"" + options.model.wstring()
                           + L"\"";

    if (!options.address.empty()) {
        command += L" --address " + options.address;
    }

    if (!options.sample.empty()) {
        const std::wstring sample(options.sample.begin(), options.sample.end());  // ASCII
        command += L" --sample \"" + sample + L"\"";
    }

    STARTUPINFOW startup = {sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = programInput.Get();
    startup.hStdOutput = programOutput.Get();
    startup.hStdError = programOutput.Get();
    PROCESS_INFORMATION process = {};

    const BOOL started = CreateProcessW(
        exe.c_str(),
        command.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &startup,
        &process
    );

    if (!started) {
        *error = "simoptix_speech.exe didn't start (error " + std::to_string(GetLastError())
                 + "): build it first";
        return false;
    }

    const UniqueHandle thread(process.hThread);
    process_.Reset(process.hProcess);

    reader_ = std::thread([this] {
        // An exception that escapes a thread would end the test program, and its other tests with it.
        try {
            ReadReports();
        } catch (...) {
            // The test finds no more reports, and fails.
        }

        reports.Close();
    });

    return true;
}

void SpeechProcess::Say(const std::string& line) {
    const std::string text = line + "\n";
    DWORD written = 0;

    // A program that has ended takes no line. The test then finds no report of the line.
    (void)WriteFile(input_.Get(), text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

bool SpeechProcess::WaitForEnd(double seconds, DWORD* exitCode) const {
    return WaitForSingleObject(process_.Get(), static_cast<DWORD>(seconds * 1000)) == WAIT_OBJECT_0
           && GetExitCodeProcess(process_.Get(), exitCode);
}

void SpeechProcess::ReadReports() {
    std::string pending;
    char piece[512];
    DWORD size = 0;

    while (ReadFile(output_.Get(), piece, sizeof(piece), &size, nullptr)) {
        pending.append(piece, size);

        for (size_t end = pending.find('\n'); end != std::string::npos; end = pending.find('\n')) {
            reports.Add(pending.substr(0, end));
            pending.erase(0, end + 1);
        }
    }
}
