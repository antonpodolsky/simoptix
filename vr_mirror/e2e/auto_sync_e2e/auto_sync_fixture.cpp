// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "auto_sync_fixture.h"

#include <algorithm>
#include <cstdio>

#include "local_files_folder.h"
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

        void Set() const { SetEvent(handle.Get()); }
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

    fs::path WriteFakeOpenXrScenario(
        const fs::path& dir,
        const MenuRun& run,
        const MenuCut& cut,
        double menuS,
        const GameEvents& events
    ) {
        char text[2048];
        snprintf(text, sizeof(text), "menu,0,%.6f,%.6f\n", menuS, cut.first);
        const fs::path plan = dir / "plan.csv";
        Touch(plan, text);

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
            cut.rate,
            cut.soundStart - cut.first,
            run.soundLagMs,
            run.gameRestarts ? events.restart.Name().c_str() : "",
            kRestartS
        );

        const fs::path scenario = dir / "fake_openxr.cfg";
        Touch(scenario, text);

        return scenario;
    }

    // The fake runtime, which only the Pimax source loads, with no game.
    fs::path WriteFakePvrScenario(const fs::path& dir) {
        const fs::path scenario = dir / "fake_pvr.cfg";
        const std::string text = "log=" + (dir / "fake_pvr.log").string() + "\ngame_start_s=1e6\n";
        Touch(scenario, text.c_str());

        return scenario;
    }

    // OBS with the OpenXR source and Desktop Audio, until auto sync is done (twice when the game restarts).
    ObsRun
    ObsWithDesktopAudio(const fs::path& dir, const MenuRun& run, double menuS, const GameEvents& events) {
        ObsRun obs;
        obs.sources = {"simoptix_openxr_mirror"};
        obs.desktopAudio = true;
        obs.desktopAudioSyncNs = run.userOffsetMs * 1000000;
        obs.localAppData = dir / "appdata";
        obs.fakePvrScenario = WriteFakePvrScenario(dir);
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
    ASSERT_TRUE(MakeEmptyFolder(OutFolder(), &error)) << error;
    ASSERT_TRUE(PrepareObs(RepoFolder(), OutFolder(), &obs_, &error)) << error;
}

MenuRunResult AutoSyncTest::PlayMenus(const MenuRun& run) {
    MenuRunResult result;
    result.run = run;
    const fs::path dir = OutFolder() / run.folder;

    if (!MakeEmptyFolder(dir / "appdata", &result.error)) {
        return result;
    }

    const double menuS = std::min(kMenuMostS, cut_.last - cut_.first);
    const GameEvents events;
    const fs::path scenario = WriteFakeOpenXrScenario(dir, run, cut_, menuS, events);
    const fs::path exe = RepoFolder() / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe";
    FakeGameProcess game;

    if (!game.Launch(dir, exe, scenario, events.stop)) {
        result.error = "the fake game (fake_openxr.exe) didn't start";
        return result;
    }

    const bool ran = RunObs(obs_, ObsWithDesktopAudio(dir, run, menuS, events), &result.log, &result.error);
    game.Stop();
    Touch(dir / "obs.log", result.log.c_str());

    if (!ran) {
        result.error = "OBS did not run: " + result.error;
    }

    result.first = ReadSettled(result.log);
    result.last = run.gameRestarts ? ReadSettled(result.log, 1) : result.first;
    result.desktopAudio = SavedSource(SavedSceneCollection(obs_), "Desktop Audio");

    printf("%s: auto sync done, %s\n", run.folder.c_str(), result.first.line.c_str());

    if (run.gameRestarts) {
        printf("%s: done again, %s\n", run.folder.c_str(), result.last.line.c_str());
    }

    RecordProperty(run.folder + ": the ticks after their highlights, ms", result.first.soundLag * 1000);

    return result;
}
