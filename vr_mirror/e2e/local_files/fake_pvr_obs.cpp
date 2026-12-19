// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "fake_pvr_obs.h"

#include "local_files_folder.h"
#include "shared/e2e/private_obs.h"

fs::path FakePvrRuntime() {
    return RepoFolder() / "vr_mirror" / "e2e" / "bin" / "libPVRClient64.dll";
}

bool WriteFakePvrScenario(const fs::path& file, double gameStartS) {
    const std::string text = "log=" + (file.parent_path() / "fake_pvr.log").string()
                             + "\ngame_start_s=" + std::to_string(gameStartS) + "\n";

    return Touch(file, text.c_str());
}

std::vector<std::wstring> FakePvrEnvironment(const fs::path& scenario) {
    return {
        L"SIMOPTIX_FAKE_PVR_SCENARIO=" + scenario.wstring(),
        L"SIMOPTIX_VR_MIRROR_SERVER_EXE=obs64.exe",  // the fake runtime's frame signal is OBS's own
    };
}
