// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "fake_pvr_scenario.h"

#include <fstream>

fs::path FakePvrRuntime(const fs::path& repo) {
    return repo / "src" / "vr_mirror" / "e2e" / "bin" / "libPVRClient64.dll";
}

bool WriteFakePvrScenario(const fs::path& file, double gameStartS) {
    std::ofstream settings(file, std::ios::binary);

    settings << "log=" << (file.parent_path() / "fake_pvr.log").string()
             << "\ngame_start_s=" << std::to_string(gameStartS) << "\n";

    return settings.good();
}

std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario) {
    return {
        L"SIMOPTIX_FAKE_PVR_SCENARIO=" + scenario.wstring(),
        L"SIMOPTIX_VR_MIRROR_SERVER_EXE=obs64.exe",  // the fake runtime's frame signal is OBS's own
    };
}
