// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The cut of a real recording of LMU's menus, with their sound, which the fake game plays
// (src\vr_mirror\recording_analysis\export_menu_cut.py makes one). It shows LMU's menus, with cars and
// tracks, so it stays in the data folder, outside the repo. Knows nothing about auto sync.
#pragma once

#include <filesystem>

namespace fs = std::filesystem;

// The menu cut: its frames' first and last times, and its sound's (on the recording's clock).
struct MenuCut {
    fs::path folder, sound;
    double first = 0, last = 0, soundStart = 0, rateHz = 0;
};

// The menu cut's folder: from AUTO_SYNC_MENU_CUT, else SIMOPTIX_DATA's; empty if neither is set.
fs::path CutFolder();

// Reads the times of the menu cut in `folder`. False if there is none.
bool ReadMenuCut(const fs::path& folder, MenuCut* cut);
