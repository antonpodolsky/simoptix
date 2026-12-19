// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/openxr_test_lock.h"

#include <windows.h>

namespace {

    constexpr const wchar_t* kMutexName = L"Local\\simoptix_openxr_test_lock";

    // Set in a program that holds the lock, and so in the programs that it starts.
    constexpr const wchar_t* kHeldVariable = L"SIMOPTIX_OPENXR_TEST_LOCK_HELD";

}

bool TakeOpenXrTestLock(std::string* error) {
    if (GetEnvironmentVariableW(kHeldVariable, nullptr, 0) > 0) {
        return true;
    }

    // Never closed once it is taken: the process holds the lock until Windows ends it.
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, kMutexName);

    if (!mutex) {
        *error = "the OpenXR test lock was not created: CreateMutex failed (" + std::to_string(GetLastError())
                 + ")";

        return false;
    }

    // WAIT_ABANDONED: the program that held it ended without releasing it, and this one holds it now.
    const DWORD waited = WaitForSingleObject(mutex, 0);

    if (waited != WAIT_OBJECT_0 && waited != WAIT_ABANDONED) {
        CloseHandle(mutex);

        *error = "another OpenXR test (with a fake OpenXR game, the OpenXR check program or an OpenXR Mirror "
                 "source) runs on this PC: only one at a time";

        return false;
    }

    if (!SetEnvironmentVariableW(kHeldVariable, L"1")) {
        *error = "the OpenXR test lock was not passed on: SetEnvironmentVariable failed ("
                 + std::to_string(GetLastError()) + ")";

        return false;
    }

    return true;
}
