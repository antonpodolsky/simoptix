// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_fixture.h"

#include <windows.h>

#include <memory>

#include "shared/e2e/fake_lmu_process.h"
#include "shared/e2e/obs_names.h"
#include "shared/e2e/obs_test_setup.h"
#include "shared/e2e/test_files.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/reference_file.h"

namespace fs = std::filesystem;

namespace {

    // The fake LMU runs this much longer than its scripts, and OBS holds this much longer for the last
    // corner (the reader looks for a game once a second, and the corner closes 1.5 s after full throttle).
    constexpr double kAfterS = 15;

    // Long enough for the first zone of the lap after the last, whose pass must not come.
    constexpr DWORD kNextLapMs = 10000;

    fs::path OutFolder() {
        return RepoFolder() / "overlays" / "e2e" / "out" / "coach";
    }

    // Reads whether each zone has a best pass from the reference file that the run left in `appData`, with
    // the plugin's own code, which looks in %LOCALAPPDATA%. `hasBest` stays empty without a file that this
    // build can read.
    bool ReadReference(const fs::path& appData, std::vector<bool>* hasBest, std::string* error) {
        if (!SetEnvironmentVariableW(L"LOCALAPPDATA", appData.c_str())) {
            *error = "%LOCALAPPDATA% was not set (error " + std::to_string(GetLastError()) + ")";
            return false;
        }

        const auto track = std::make_unique<CornerReference::Track>();  // about 160 KB: not on the stack

        if (!LoadReference(kScriptCar, kScriptTrack, track.get())) {
            return true;
        }

        for (uint32_t i = 0; i < track->zoneCount; i++) {
            hasBest->push_back(track->zones[i].hasBest);
        }

        return true;
    }

}

void CoachOverlayTest::SetUp() {
    if (!IsFakeLmuBuilt()) {
        GTEST_SKIP() << kFakeLmuNotBuilt;
    }

    files_.dir = OutFolder();
    files_.appData = files_.dir / "appdata";  // the reader makes only its own folder in it

    std::string error;
    ASSERT_TRUE(SetUpObsTest(files_.dir, files_.dir, {}, &obs_, &error)) << error;
    ASSERT_TRUE(MakeEmptyFolder(files_.appData, &error)) << error;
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
    setup.holdUntilLogged = kZonePassLine;
    setup.holdUntilTimes = kScriptZones * kScriptLaps;
    setup.holdUntilMs = static_cast<DWORD>(runS * 1000);
    setup.holdMs = kNextLapMs;
    setup.localAppData = files.appData;
    setup.logFolder = files.dir;

    if (!RunObs(obs_, setup, &files.obsLog, &files.error)) {
        return files;
    }

    if (!lmuError.empty()) {
        files.error = lmuError;
        return files;
    }

    files.log = ReadCoachLog(files.obsLog);
    (void)ReadReference(files.appData, &files.referenceHasBest, &files.error);  // a failure is in `files`

    return files;
}
