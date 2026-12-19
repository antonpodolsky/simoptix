// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_lmu.h"

#include <windows.h>

#include "shared/e2e/test_files.h"

namespace {

    constexpr const wchar_t* kRaceOptions = L" 300 --race";  // 300 s: longer than any run lasts
    constexpr DWORD kRefusalMs = 500;                        // it ends within this when it refuses to run

    fs::path FakeLmuExe() {
        return RepoFolder() / "shared" / "telemetry" / "games" / "lmu" / "fake" / "lmu_fake.exe";
    }

}

bool IsFakeLmuBuilt() {
#ifdef HAVE_LMU_FAKE
    return true;
#else
    return false;
#endif
}

bool FakeLmuProcess::Launch(std::string* error) {
    const fs::path exe = FakeLmuExe();
    std::wstring command = L"\"" + exe.wstring() + L"\"" + kRaceOptions;
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};

    const BOOL started = CreateProcessW(
        exe.c_str(),
        command.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        exe.parent_path().c_str(),
        &startup,
        &process
    );

    if (!started) {
        *error = "the fake LMU (lmu_fake.exe) didn't start (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    process_.Reset(process.hProcess);
    const UniqueHandle thread(process.hThread);

    const DWORD waited = WaitForSingleObject(process_.Get(), kRefusalMs);

    if (waited == WAIT_FAILED) {
        *error = "the wait for the fake LMU failed (error " + std::to_string(GetLastError()) + ")";
        return false;
    }

    if (waited == WAIT_OBJECT_0) {
        *error = "the fake LMU (lmu_fake.exe) ended at once: is LMU or another fake LMU running?";
        return false;
    }

    return true;
}

void FakeLmuProcess::Stop() {
    if (!process_) {
        return;
    }

    // Neither call is checked: if the fake LMU still runs, the next one refuses to, and its test fails.
    (void)TerminateProcess(process_.Get(), 0);
    (void)WaitForSingleObject(process_.Get(), 5000);
    process_.Reset();
}
