// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "coach_fixture.h"

#include <fstream>

#include "shared/e2e/fake_lmu.h"
#include "shared/e2e/test_processes.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

namespace fs = std::filesystem;

namespace {

    constexpr const char* kWaiting = "telemetry: waiting for a game";

    // The fake LMU runs this much longer than its scripts, and OBS holds this much longer for the last
    // corner (the reader looks for a game once a second, and the corner closes 1.5 s after full throttle).
    constexpr double kAfterS = 15;

    // Long enough for the first zone of the lap after the last, whose pass must not come.
    constexpr DWORD kNextLapMs = 10000;

}

void CoachOverlayTest::SetUp() {
    if (!IsFakeLmuBuilt()) {
        GTEST_SKIP() << "the fake LMU (lmu_fake.exe) isn't built: the build didn't find LMU's headers";
    }

    const fs::path repo = RepoFolder();
    ASSERT_FALSE(repo.empty()) << "Windows did not return this program's path";
    ASSERT_FALSE(IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) << "close OBS and LMU first";

    files_.dir = repo / "overlays" / "e2e" / "out" / "coach";
    files_.appData = files_.dir / "appdata";  // the reader makes only its own folder in it

    std::string error;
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
    setup.cues.push_back({kWaiting, [&] {
                              lmuError.clear();
                              (void)lmu.Launch(options, &lmuError);  // its error is in lmuError
                          }});

    // The last zone pass ends at the line after the last corner.
    setup.holdUntilLogged = kPassLine;
    setup.holdUntilTimes = kZones * kLaps;
    setup.holdUntilMs = static_cast<DWORD>(runS * 1000);
    setup.holdMs = kNextLapMs;
    setup.localAppData = files.appData;

    const bool ran = RunObs(obs_, setup, &files.obsLog, &files.error);
    std::ofstream(files.dir / "obs.log", std::ios::binary) << files.obsLog;  // for a person to read

    if (!ran) {
        files.error = "OBS did not run: " + files.error;
    } else {
        files.error = lmuError;
    }

    files.log = ReadCoachLog(files.obsLog);
    return files;
}
