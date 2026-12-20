// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// Ending every process that an e2e test starts when the test ends, however it ends. For the tests of
// both plugins (src\vr_mirror\e2e\, src\overlays\e2e\). Knows nothing about what the processes do.
#pragma once

// Puts this process in a job that Windows ends, with every process it starts afterwards, when this
// process ends: a test stopped midway (Ctrl+C, or a cancelled run on GitHub) leaves no mirror app, fake
// game or OBS running, holding its files. Call it first in wmain. False if Windows refused.
bool EndChildrenWithThisProcess();
