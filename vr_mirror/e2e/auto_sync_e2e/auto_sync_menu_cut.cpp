// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "auto_sync_menu_cut.h"

#include <windows.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "local_files_folder.h"

namespace {

    std::vector<std::string> Split(const std::string& line) {
        std::vector<std::string> parts;
        std::stringstream stream(line);
        std::string part;

        while (std::getline(stream, part, ',')) {
            parts.push_back(part);
        }

        return parts;
    }

}

fs::path CutFolder() {
    wchar_t value[MAX_PATH] = {};

    if (GetEnvironmentVariableW(L"AUTO_SYNC_MENU_CUT", value, MAX_PATH) > 0) {
        return value;
    }

    if (GetEnvironmentVariableW(L"SIMOPTIX_DATA", value, MAX_PATH) > 0) {
        return fs::path(value) / L"auto_sync_menu_cut";
    }

    return {};
}

bool ReadMenuCut(const fs::path& folder, MenuCut* cut) {
    std::ifstream index(folder / "menu_cut.csv"), frames(folder / "menu.csv");
    std::string line;

    while (std::getline(index, line)) {
        const std::vector<std::string> fields = Split(line);

        if (fields.size() >= 4 && fields[0] == "sound") {
            cut->soundStart = std::stod(fields[1]);
            cut->rateHz = std::stod(fields[2]);
        }
    }

    bool any = false;

    while (std::getline(frames, line)) {
        const double time = std::stod(Split(line).at(0));
        cut->first = any ? cut->first : time;
        cut->last = time;
        any = true;
    }

    cut->folder = folder;
    cut->sound = folder / "sound.f32";

    return any && cut->rateHz > 0 && Exists(cut->sound);
}
