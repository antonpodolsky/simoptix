// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The lock of the programs that play an OpenXR game for a test: the fake games (fake_openxr.exe and
// fake_layer_game) and the OpenXR check program. The OpenXR layer shares its frames and frame times by
// fixed names (openxr_share.h), so two such programs at once, from tests in two worktrees say, would read
// each other's frames. CTest runs one at a time (the simoptix_fake_openxr_game resource lock), but only in
// one build; the lock, a named mutex, holds across builds. A second program stops with a message, and its
// test fails.
#pragma once

#include <windows.h>

#include <cstdio>

// Takes the lock for the rest of this process's life (Windows lets go of it when the process ends).
// False, with the message printed, if another program holds it or the lock wasn't made.
inline bool LockOpenXrGame() {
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
        "another OpenXR test runs on this PC (a fake OpenXR game or the OpenXR check program): only one at a "
        "time\n"
    );

    CloseHandle(mutex);
    return false;
}
