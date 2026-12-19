// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "auto_sync_fixture.h"

#include <algorithm>
#include <cstdio>

#include "fake_pvr_obs.h"
#include "local_files_folder.h"
#include "shared/e2e/obs_names.h"
#include "shared/e2e/test_processes.h"
#include "shared/unique_handle.h"
#include "tool_process.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"

namespace {

    // The plan, in seconds from its start: the menus for up to kMenuMostS. It starts once auto sync says it
    // is measuring, so no hover goes by before. In the run that checks measuring again, the game's frames
    // stop for kRestartS once auto sync is done, as when the game restarts, and the menus play once more.
    constexpr double kMenuMostS = 35, kRestartS = 3;

    // At most this long from the sources' start to auto sync measuring.
    constexpr double kMeasuringMostS = 15;

    fs::path OutFolder() {
        return RepoFolder() / "vr_mirror" / "e2e" / "out" / "auto_sync";
    }

    // An event that the fake game opens by its name.
    struct NamedEvent {
        explicit NamedEvent(const wchar_t* purpose)
            : name(
                  std::wstring(L"Local\\simoptix_auto_sync_") + purpose + L"_"
                  + std::to_wstring(GetCurrentProcessId())
              ),
              handle(CreateEventW(nullptr, TRUE, FALSE, name.c_str())) {}

        // Not checked: without the event the menus don't play, and auto sync is not done in time.
        void Set() const { (void)SetEvent(handle.Get()); }
        std::string Name() const { return fs::path(name).string(); }

        std::wstring name;
        UniqueHandle handle;
    };

    // The fake game's events: the menus start at `start`, and the game restarts at `restart`.
    struct GameEvents {
        std::wstring stop = L"Local\\simoptix_auto_sync_stop_" + std::to_wstring(GetCurrentProcessId());
        NamedEvent start{L"start"};
        NamedEvent restart{L"restart"};
    };

    // The fake game's settings and its plan. False when a file isn't written.
    bool WriteFakeOpenXrScenario(
        const fs::path& scenario,
        const MenuRun& run,
        const MenuCut& cut,
        double menuS,
        const GameEvents& events
    ) {
        const fs::path dir = scenario.parent_path();
        char text[2048];
        snprintf(text, sizeof(text), "menu,0,%.6f,%.6f\n", menuS, cut.first);
        const fs::path plan = dir / "plan.csv";

        if (!Touch(plan, text)) {
            return false;
        }

        // A quarter of the default image's sides, as the local files test: auto sync looks at grey copies
        // far smaller than that.
        snprintf(
            text,
            sizeof(text),
            "log=%s\nstop_event=%s\nwidth=1271\nheight=1042\nplan=%s\nstart_event=%s\nmenu_cut=%s\n"
            "menu_sound=%s\nmenu_sound_rate=%.0f\nmenu_sound_after=%.6f\nmenu_sound_lag_ms=%.1f\n"
            "restart_event=%s\nrestart_s=%.1f\n",
            (dir / "fake_openxr.log").string().c_str(),
            fs::path(events.stop).string().c_str(),
            plan.string().c_str(),
            events.start.Name().c_str(),
            cut.folder.string().c_str(),
            cut.sound.string().c_str(),
            cut.rateHz,
            cut.soundStart - cut.first,
            run.soundLagMs,
            run.gameRestarts ? events.restart.Name().c_str() : "",
            kRestartS
        );

        return Touch(scenario, text);
    }

    // OBS with the OpenXR source and Desktop Audio, until auto sync is done (twice when the game restarts).
    ObsRun
    ObsWithDesktopAudio(const fs::path& dir, const MenuRun& run, double menuS, const GameEvents& events) {
        ObsRun obs;
        obs.sources = {kOpenXrMirror};
        obs.desktopAudio = true;
        obs.desktopAudioSyncNs = run.userOffsetMs * 1000000;
        obs.localAppData = dir / "appdata";
        obs.holdUntilLogged = kDone;
        obs.holdUntilTimes = run.gameRestarts ? 2 : 1;

        obs.holdUntilMs = static_cast<DWORD>(
            (kMeasuringMostS + menuS + (run.gameRestarts ? kRestartS + menuS : 0) + 2) * 1000
        );

        // The menus start once auto sync measures, and the game restarts once it is done the first time.
        obs.cues.push_back({kMeasuring, [&events] { events.start.Set(); }});

        if (run.gameRestarts) {
            obs.cues.push_back({kDone, [&events] { events.restart.Set(); }});
        }

        obs.holdMs = 1000;

        return obs;
    }

}

void AutoSyncTest::SetUp() {
    const fs::path folder = CutFolder();

    if (folder.empty() || !ReadMenuCut(folder, &cut_)) {
        GTEST_SKIP()
            << "no menu cut: set SIMOPTIX_DATA, or AUTO_SYNC_MENU_CUT (export_menu_cut.py makes one)";
    }

    ASSERT_FALSE(IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) << "close OBS and LMU first";

    std::string error;
    ASSERT_TRUE(TakeOpenXrTestLock(&error)) << error;
    ASSERT_FALSE(RepoFolder().empty()) << "Windows did not return this program's path";

    dir_ = OutFolder() / testing::UnitTest::GetInstance()->current_test_info()->name();
    ASSERT_TRUE(MakeEmptyFolder(dir_, &error)) << error;

    ASSERT_TRUE(PrepareObs(RepoFolder(), OutFolder(), {FakePvrRuntime()}, &obs_, &error)) << error;
}

MenuRunResult AutoSyncTest::PlayMenus(const MenuRun& run) const {
    MenuRunResult result;
    result.run = run;
    const fs::path dir = dir_ / run.folder;

    if (!MakeEmptyFolder(dir / "appdata", &result.error)) {
        return result;
    }

    const double menuS = std::min(kMenuMostS, cut_.last - cut_.first);
    const GameEvents events;

    if (!events.start.handle || !events.restart.handle) {
        result.error = "the fake game's events were not created";
        return result;
    }

    const fs::path scenario = dir / "fake_openxr.cfg";
    const fs::path pvrScenario = dir / "fake_pvr.cfg";

    // The fake runtime, which only the Pimax source loads, has no game.
    const bool written = WriteFakeOpenXrScenario(scenario, run, cut_, menuS, events)
                         && WriteFakePvrScenario(pvrScenario, kNever);

    if (!written) {
        result.error = "the fakes' settings were not written into " + dir.string();
        return result;
    }

    const fs::path exe = RepoFolder() / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe";
    FakeGameProcess game;

    if (!game.Launch(dir, exe, scenario, events.stop)) {
        result.error = "the fake game (fake_openxr.exe) didn't start";
        return result;
    }

    ObsRun setup = ObsWithDesktopAudio(dir, run, menuS, events);
    setup.environment = FakePvrEnvironment(pvrScenario);

    const bool ran = RunObs(obs_, setup, &result.log, &result.error);
    game.Stop();
    (void)Touch(dir / "obs.log", result.log.c_str());  // for a person: the test reads result.log

    if (!ran) {
        result.error = "OBS did not run: " + result.error;
        return result;
    }

    result.first = ReadSettled(result.log);
    result.last = run.gameRestarts ? ReadSettled(result.log, 1) : result.first;
    result.desktopAudio = SavedSource(SavedSceneCollection(obs_), "Desktop Audio");

    printf("%s: auto sync done, %s\n", run.folder.c_str(), result.first.line.c_str());

    if (run.gameRestarts) {
        printf("%s: done again, %s\n", run.folder.c_str(), result.last.line.c_str());
    }

    if (result.first.hasSound) {
        RecordProperty(run.folder + ": the ticks after their highlights, ms", result.first.soundLag * 1000);
    }

    return result;
}
