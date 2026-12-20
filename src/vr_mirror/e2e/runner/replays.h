// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The replays in src\vr_mirror\e2e\replay\: each .csv is a real session from the OBS plugin's frame trace,
// with the game's real thumbnails beside it (.thumbs.png), and runs as a scenario. The fake renders each
// frame with the pose the game really used, so what ends up on screen must match what the mirror app
// meant to show. Knows nothing about limits.
#pragma once

#include <string>
#include <vector>

#include "scenario.h"

// The file names of the replays, without .csv.
std::vector<std::string> ReplayNames();

// The replay's name as a test's parameter, where GoogleTest permits only letters, digits and underscores.
std::string ReplayTestName(const std::string& name);

Scenario ReplayScenario(const std::string& name);
