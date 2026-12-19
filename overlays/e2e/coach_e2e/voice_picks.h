// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The coach test's check of the voice sample: the line that the Coach Overlay speaks when the user selects a
// voice. It runs the overlay in OBS without the fake LMU, with a script in OBS (pick_voices.lua) that makes
// the calls of OBS's properties window. It reads what the overlay did from OBS's log. Knows nothing of the
// corners.
#pragma once

#include <filesystem>

#include "shared/e2e/private_obs.h"

// Runs OBS for about a minute and a half and checks that a selected voice speaks one sample, and that loading
// the scene, opening the properties, a change of another setting, Cancel and Undo speak none. `script`:
// pick_voices.lua. `localAppData`: has the voice model. Writes OBS's log to `logFile`. Returns the number of
// failed checks.
int CheckVoicePicks(
    const ObsCopy& obs,
    const std::filesystem::path& script,
    const std::filesystem::path& localAppData,
    const std::filesystem::path& logFile
);
