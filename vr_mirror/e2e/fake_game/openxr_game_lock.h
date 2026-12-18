// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lock of the OpenXR tests: the tests that run a fake OpenXR game (fake_openxr.exe or fake_layer_game),
// the OpenXR check program, or an OpenXR Mirror source in OBS. The OpenXR layer shares its frames and frame
// times by fixed names (openxr_share.h), so two such tests at once, from two worktrees say, would read each
// other's frames. CTest runs one at a time (the simoptix_fake_openxr_game resource lock), but only in one
// build; the lock, a named mutex, holds across builds. A second test stops before it starts a program, with a
// message, and fails.
//
// A test program takes the lock before it starts the mirror app, OBS or a fake game
// (LockOpenXrGameForTest), and the fake games that it starts run under its lock. A fake game started by
// hand, and the OpenXR check program, take the lock themselves (LockOpenXrGame).
#pragma once

#include <windows.h>

#include <cstdio>

// Set in a test program that holds the lock, and so in the fake games that it starts.
constexpr wchar_t kOpenXrTestLockHeld[] = L"SIMOPTIX_OPENXR_TEST_LOCK_HELD";

// Takes the lock for the rest of this process's life (Windows lets go of it when the process ends), or
// finds that the test program that started this one holds it. False, with the message printed, if
// another program holds it or the lock wasn't made.
inline bool LockOpenXrGame() {
    if (GetEnvironmentVariableW(kOpenXrTestLockHeld, nullptr, 0) > 0) {
        return true;
    }

    // Never closed: the process holds the lock until it ends.
    const HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\SimOptix.OpenXrGame");

    if (!mutex) {
        printf("the lock of the OpenXR test programs wasn't made (%lu)\n", GetLastError());
        return false;
    }

    // WAIT_ABANDONED: the program that held it ended without letting go, and this one holds it now.
    const DWORD taken = WaitForSingleObject(mutex, 0);

    if (taken == WAIT_OBJECT_0 || taken == WAIT_ABANDONED) {
        return true;
    }

    printf(
        "another OpenXR test (with a fake OpenXR game or the OpenXR check program) runs on this PC: only one "
        "at a time\n"
    );
    fflush(stdout);
    CloseHandle(mutex);
    return false;
}

// For a test program: takes the lock as LockOpenXrGame does, and lets the fake games that this process
// starts from now on run under it.
inline bool LockOpenXrGameForTest() {
    if (!LockOpenXrGame()) {
        return false;
    }

    SetEnvironmentVariableW(kOpenXrTestLockHeld, L"1");
    return true;
}
