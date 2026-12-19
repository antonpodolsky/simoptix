// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The programs around an e2e test, for the tests of both parts (vr_mirror\e2e\, overlays\e2e\): whether a
// program runs, and ending every process a test starts when the test ends, however it ends. Knows nothing
// about what the programs do or what a test checks.
#pragma once

// Whether a program with the file name `exe` runs on this PC.
bool IsRunning(const wchar_t* exe);

// Puts this process in a job that Windows ends, with every process it starts afterwards, when this
// process ends: a test stopped midway (Ctrl+C, or a cancelled run on GitHub) leaves no mirror app, fake
// game or OBS running, holding its files. Call it first in wmain. False if Windows refused.
bool EndChildrenWithThisProcess();
