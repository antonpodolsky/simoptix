// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/fake_game_process.h"

#include <cwchar>
#include <fstream>
#include <sstream>

bool FakeGameProcess::Launch(
    const fs::path& dir,
    const fs::path& exe,
    const fs::path& scenarioFile,
    const std::wstring& stopEvent,
    const std::vector<std::wstring>& set
) {
    stop_.Reset(CreateEventW(nullptr, TRUE, FALSE, stopEvent.c_str()));

    if (!stop_) {
        return false;
    }

    // Builds this program's environment, where each NAME=value in `set` replaces the variable of that name.
    auto isSet = [&](const std::wstring& entry) {
        for (const std::wstring& s : set) {
            const size_t name = s.find(L'=') + 1;

            if (_wcsnicmp(entry.c_str(), s.c_str(), name) == 0) {
                return true;
            }
        }

        return false;
    };

    std::wstring env;

    for (wchar_t* e = GetEnvironmentStringsW(); *e; e += wcslen(e) + 1) {
        if (!isSet(e)) {
            env += std::wstring(e) + L'\0';
        }
    }

    for (const std::wstring& s : set) {
        env += s + L'\0';
    }

    env += L"SIMOPTIX_FAKE_OPENXR_SCENARIO=" + scenarioFile.wstring() + L'\0';
    env += L'\0';
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};

    UniqueHandle logFile(CreateFileW(
        (dir / L"fake_openxr.out").c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        &sa,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    ));

    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = logFile.Get();
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    PROCESS_INFORMATION started = {};

    const BOOL ok = CreateProcessW(
        exe.c_str(),
        cmd.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
        env.data(),
        dir.c_str(),
        &si,
        &started
    );

    if (!ok) {
        return false;
    }

    process_.Reset(started.hProcess);
    const UniqueHandle thread(started.hThread);

    return true;
}

void FakeGameProcess::Stop() {
    if (stop_) {
        SetEvent(stop_.Get());
    }

    if (process_ && WaitForSingleObject(process_.Get(), 10000) != WAIT_OBJECT_0) {
        TerminateProcess(process_.Get(), 1);
    }

    process_.Reset();
    stop_.Reset();
}

bool FakeGameProcess::HasEnded() const {
    return process_ && WaitForSingleObject(process_.Get(), 0) == WAIT_OBJECT_0;
}

std::string FakeGameOutput(const fs::path& dir) {
    std::ifstream file(dir / "fake_openxr.out");
    std::ostringstream text;
    text << file.rdbuf();

    return text.str();
}
