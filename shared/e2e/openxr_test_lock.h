// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The OpenXR test lock: only one OpenXR test runs on the PC at a time. An OpenXR test runs a fake OpenXR
// game (fake_openxr.exe or fake_layer_game), the OpenXR check program, or an OpenXR Mirror source in OBS.
// The OpenXR layer shares its frames and frame times by fixed names (openxr_share.h), so two such tests at
// once, from two worktrees say, would read each other's frames. CTest runs one at a time (the
// simoptix_openxr_test_lock resource lock), but only in one build; this lock, a named mutex, holds across
// builds. Knows nothing about the tests, nor about the layer.
#pragma once

#include <string>

// Takes the lock for the rest of this process's life, or finds that the program that started this one
// holds it. The programs that this one starts from then on run under its lock. A test program calls it
// before it starts the mirror app, OBS or a fake game; the OpenXR check program before its first OpenXR
// call; and a fake game when it starts, for a game started by hand. Call it on the main thread, which holds
// the mutex. False, with the reason, if another program holds the lock or a Windows call failed.
bool TakeOpenXrTestLock(std::string* error);
