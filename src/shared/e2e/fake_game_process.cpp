// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/fake_game_process.h"

#include <fstream>
#include <sstream>

#include "shared/e2e/test_environment.h"
#include "shared/e2e/test_files.h"

namespace {

    constexpr const wchar_t* kOutputName = L"fake_openxr.out";

    // Why the fake game in `dir` didn't start: `call` failed just before, with Windows' last error.
    std::string StartError(const fs::path& dir, const char* call) {
        const DWORD code = GetLastError();

        return "the fake game (fake_openxr.exe) in " + dir.string() + " did not start: " + call + " failed ("
               + std::to_string(code) + ")";
    }

    // Makes the file for the fake game's output, with a handle that the fake game inherits.
    UniqueHandle MakeOutputFile(const fs::path& file) {
        SECURITY_ATTRIBUTES inherited = {sizeof(inherited), nullptr, TRUE};

        return UniqueHandle(CreateFileW(
            file.c_str(),
            GENERIC_WRITE,
            FILE_SHARE_READ,
            &inherited,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        ));
    }

}

bool FakeGameProcess::Launch(
    const fs::path& dir,
    const fs::path& settingsFile,
    const std::wstring& stopEvent,
    const std::vector<std::wstring>& set,
    std::string* error
) {
    stop_.Reset(CreateEventW(nullptr, TRUE, FALSE, stopEvent.c_str()));

    if (!stop_) {
        *error = StartError(dir, "CreateEventW");
        return false;
    }

    const UniqueHandle output = MakeOutputFile(dir / kOutputName);

    if (!output) {
        *error = StartError(dir, "CreateFileW");
        return false;
    }

    std::vector<std::wstring> variables = set;
    variables.push_back(L"SIMOPTIX_FAKE_OPENXR_SCENARIO=" + settingsFile.wstring());
    std::wstring environment = EnvironmentWith(variables);

    const fs::path exe = RepoFolder() / "src" / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe";
    std::wstring command = L"\"" + exe.wstring() + L"\"";

    STARTUPINFOW startup = {sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = startup.hStdError = output.Get();
    PROCESS_INFORMATION process = {};

    const BOOL started = CreateProcessW(
        exe.c_str(),
        command.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
        environment.data(),
        dir.c_str(),
        &startup,
        &process
    );

    if (!started) {
        *error = StartError(dir, "CreateProcessW");
        return false;
    }

    process_.Reset(process.hProcess);
    const UniqueHandle thread(process.hThread);

    return true;
}

void FakeGameProcess::Stop() {
    if (stop_) {
        (void)SetEvent(stop_.Get());  // a fake game that doesn't get it is ended below
    }

    if (process_ && WaitForSingleObject(process_.Get(), 10000) != WAIT_OBJECT_0) {
        // Not checked: Windows ends a fake game that still runs with the test program (child_processes.h).
        (void)TerminateProcess(process_.Get(), 1);
    }

    process_.Reset();
    stop_.Reset();
}

bool FakeGameProcess::HasEnded() const {
    return process_ && WaitForSingleObject(process_.Get(), 0) == WAIT_OBJECT_0;
}

std::string FakeGameSettingsBesideObs(const fs::path& dir, const std::wstring& stopEvent) {
    return "log=" + (dir / "fake_openxr.log").string() + "\nstop_event=" + fs::path(stopEvent).string()
           + "\nwidth=1271\nheight=1042\n";
}

std::string FakeGameOutput(const fs::path& dir) {
    std::ifstream file(dir / kOutputName);
    std::ostringstream text;
    text << file.rdbuf();

    return text.str();
}
