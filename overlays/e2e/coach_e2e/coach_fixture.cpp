// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_fixture.h"

#include <windows.h>

#include <memory>

#include "shared/e2e/fake_lmu.h"
#include "shared/e2e/obs_names.h"
#include "shared/e2e/test_files.h"
#include "shared/e2e/test_requirements.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/reference_file.h"

namespace fs = std::filesystem;

namespace {

    // The fake LMU runs this much longer than its scripts, and OBS holds this much longer for the last
    // corner (the reader looks for a game once a second, and the corner closes 1.5 s after full throttle).
    constexpr double kAfterS = 15;

    // Long enough for the first zone of the lap after the last, whose pass must not come.
    constexpr DWORD kNextLapMs = 10000;

    // Reads the reference file that the run left in `files.appData`, with the product's own code, which looks
    // in %LOCALAPPDATA%.
    void ReadReference(CoachFiles* files) {
        if (!SetEnvironmentVariableW(L"LOCALAPPDATA", files->appData.c_str())) {
            files->error = "the test %LOCALAPPDATA% was not set (error " + std::to_string(GetLastError())
                           + ")";
            return;
        }

        const auto track = std::make_unique<CornerReference::Track>();  // about 160 kB: not on the stack

        if (!LoadReference(kScriptCar, kScriptTrack, track.get())) {
            return;
        }

        for (uint32_t i = 0; i < track->zoneCount; i++) {
            files->referenceHasBest.push_back(track->zones[i].hasBest);
        }
    }

}

void CoachOverlayTest::SetUp() {
    if (!IsFakeLmuBuilt()) {
        GTEST_SKIP() << kFakeLmuNotBuilt;
    }

    const fs::path repo = RepoFolder();
    ASSERT_FALSE(repo.empty()) << "Windows did not return this program's path";

    std::string error;
    ASSERT_TRUE(AreObsAndLmuClosed(&error)) << error;

    files_.dir = repo / "overlays" / "e2e" / "out" / "coach";
    files_.appData = files_.dir / "appdata";  // the reader makes only its own folder in it

    ASSERT_TRUE(MakeEmptyFolder(files_.dir, &error) && MakeEmptyFolder(files_.appData, &error)) << error;
    ASSERT_TRUE(PrepareObs(repo, files_.dir, {}, &obs_, &error)) << error;
}

CoachFiles CoachOverlayTest::RunObsWithCornerScripts(ObsRun setup) const {
    CoachFiles files = files_;
    const double runS = kScriptLeadS + CornerScriptStart(CornerScriptCount()) + kAfterS;
    const std::wstring options = std::to_wstring(static_cast<int>(runS)) + L" --corners";
    FakeLmuProcess lmu;
    std::string lmuError = "the telemetry reader never waited for a game";

    // The scripts start once the reader waits for a game, so that no corner goes by before.
    setup.cues.push_back({kWaitingForGame, [&] {
                              lmuError.clear();
                              (void)lmu.Launch(options, &lmuError);  // its error is in lmuError
                          }});

    // The last zone pass ends at the line after the last corner.
    setup.holdUntilLogged = kZonePassLogged;
    setup.holdUntilTimes = kScriptZones * kScriptLaps;
    setup.holdUntilMs = static_cast<DWORD>(runS * 1000);
    setup.holdMs = kNextLapMs;
    setup.localAppData = files.appData;

    const bool ran = RunObs(obs_, setup, &files.obsLog, &files.error);
    KeepObsLog(files.dir, files.obsLog);

    if (!ran) {
        files.error = "OBS did not run: " + files.error;
        return files;
    }

    if (!lmuError.empty()) {
        files.error = lmuError;
        return files;
    }

    files.log = ReadCoachLog(files.obsLog);
    ReadReference(&files);

    return files;
}
