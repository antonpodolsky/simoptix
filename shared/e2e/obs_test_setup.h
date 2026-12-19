// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// What the auto sync, performance overlay and coach tests do before their runs: checks the PC, and makes the
// test's folder and its OBS (private_obs.h). Knows nothing about what the test runs or checks.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "shared/e2e/private_obs.h"

// Checks that OBS, LMU, and the VR games and apps that use OpenXR are closed, takes the OpenXR test lock,
// empties `dir`, the test's folder, and prepares OBS in `out` with the files in `besideObs` (PrepareObs).
// False, with the reason, if any of that fails.
bool SetUpObsTest(
    const fs::path& out,
    const fs::path& dir,
    const std::vector<fs::path>& besideObs,
    ObsCopy* obs,
    std::string* error
);
