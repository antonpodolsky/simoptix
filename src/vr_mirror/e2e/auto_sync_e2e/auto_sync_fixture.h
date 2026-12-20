// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the auto sync test: runs the built VR Mirror plugin in the test's own OBS while the fake
// game (fake_openxr.exe) plays the menu cut, with its sound a chosen lag late. A run returns what auto sync
// did. Knows nothing about what auto sync must do (auto_sync_expect.h).
#pragma once

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "auto_sync_log.h"
#include "auto_sync_menu_cut.h"
#include "shared/e2e/private_obs.h"

namespace fs = std::filesystem;

struct MenuRun {
    std::string folder;  // in src\vr_mirror\e2e\out\auto_sync\<test>\, for the run's files
    double soundLagMs = 0;
    // The game's frames stop for a few seconds after auto sync is done, as when LMU restarts, and the menus
    // play again.
    bool gameRestarts = false;
    // Desktop Audio's Sync Offset as the user set it in OBS, without the plugin's shift.
    long long userOffsetMs = 0;
};

struct MenuRunResult {
    MenuRun run;
    std::string error;         // why the run failed, or empty
    std::string log;           // OBS's
    Settled first;             // the first "auto sync done" line
    Settled last;              // after the restart, if the game restarted, else the first one
    std::string desktopAudio;  // the source as OBS saved it at exit (JSON)
};

// Skips the test without the menu cut. OBS and LMU must be closed.
class AutoSyncTest : public testing::Test {
protected:
    void SetUp() override;

    MenuRunResult PlayMenus(const MenuRun& run) const;

private:
    fs::path dir_;  // of the test's runs
    MenuCut cut_;
    ObsCopy obs_;
};
