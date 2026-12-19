// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/obs_test_setup.h"

#include "shared/e2e/test_files.h"
#include "shared/e2e/test_requirements.h"

bool SetUpObsTest(
    const fs::path& out,
    const fs::path& dir,
    const std::vector<fs::path>& besideObs,
    ObsCopy* obs,
    std::string* error
) {
    if (RepoFolder().empty()) {
        *error = "Windows did not return this program's path";
        return false;
    }

    return AreObsAndLmuClosed(error) && ClaimOpenXrLayer(error) && MakeEmptyFolder(dir, error)
           && PrepareObs(RepoFolder(), out, besideObs, obs, error);
}
