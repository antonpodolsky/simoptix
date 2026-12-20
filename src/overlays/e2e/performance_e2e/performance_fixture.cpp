// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "performance_fixture.h"

#include <algorithm>
#include <cstdio>

#include "shared/e2e/fake_game_process.h"
#include "shared/e2e/obs_test_setup.h"
#include "shared/e2e/test_files.h"
#include "shared/performance/performance_share.h"
#include "shared/unique_handle.h"

namespace {

    // The runs, from the moment that the overlay reads the first game.
    constexpr DWORD kOneGameMs = 5000, kBothMs = 6000, kNewerAloneMs = 6000, kNoGameMs = 4000;
    constexpr DWORD kOverlayWaitMs = 40000;  // for OBS to start and show the overlay

    constexpr double kReadsPerSecond = 10;

    fs::path OutFolder() {
        return RepoFolder() / "src" / "overlays" / "e2e" / "out" / "performance";
    }

    // Starts the fake game in a folder of its own, `dir`.
    bool StartGame(
        const PerformanceGame& game,
        const fs::path& dir,
        FakeGameProcess* process,
        std::string* error
    ) {
        const std::wstring stopEvent = L"Local\\simoptix_performance_stop_" + dir.filename().wstring() + L"_"
                                       + std::to_wstring(GetCurrentProcessId());

        if (!MakeEmptyFolder(dir, error)) {
            return false;
        }

        const fs::path settingsFile = dir / "fake_openxr.cfg";

        const std::string settings = FakeGameSettingsBesideObs(dir, stopEvent)
                                     + "refresh_hz=" + std::to_string(game.refreshHz)
                                     + "\ncpu_ms=" + std::to_string(game.cpuMs)
                                     + "\nscene=" + (game.drawsScene ? "1" : "0") + "\n";

        if (!Touch(settingsFile, settings.c_str())) {
            *error = "the fake game's settings were not written: " + settingsFile.string();
            return false;
        }

        return process->Launch(dir, settingsFile, stopEvent, {}, error);
    }

    // Whether the overlay reads the frame times that the layer shares.
    bool IsOverlayReading() {
        const UniqueHandle mapping(OpenFileMappingW(FILE_MAP_READ, FALSE, performance_share::kMappingName));

        if (!mapping) {
            return false;
        }

        const MappedView<performance_share::Header> header(
            static_cast<performance_share::Header*>(
                MapViewOfFile(mapping.Get(), FILE_MAP_READ, 0, 0, sizeof(performance_share::Header))
            )
        );

        return header && header->readerSigned.load() != 0;
    }

    // Waits until the overlay reads the first game, which already runs.
    bool WaitForOverlay(std::string* error) {
        for (DWORD waited = 0; waited < kOverlayWaitMs; waited += 50) {
            if (IsOverlayReading()) {
                return true;
            }

            Sleep(50);
        }

        *error = "the overlay did not read the first game's frame times";

        return false;
    }

    // Closes `game`, which already runs, some time after the overlay reads it.
    bool PlayOneGame(FakeGameProcess* game, std::string* error) {
        if (!WaitForOverlay(error)) {
            return false;
        }

        Sleep(kOneGameMs);
        game->Stop();

        return true;
    }

    // Starts `newer` in `newerDir` some time after the overlay reads `older`, which already runs. Closes
    // `older` first, and `newer` later.
    bool PlayTwoGames(
        FakeGameProcess* older,
        const PerformanceGame& newer,
        const fs::path& newerDir,
        std::string* error
    ) {
        if (!WaitForOverlay(error)) {
            return false;
        }

        Sleep(kOneGameMs);
        FakeGameProcess newerProcess;

        if (!StartGame(newer, newerDir, &newerProcess, error)) {
            return false;
        }

        Sleep(kBothMs);
        older->Stop();
        Sleep(kNewerAloneMs);
        newerProcess.Stop();

        return true;
    }

    // The only file in `dir`: OBS's recording. Empty without one.
    fs::path RecordingIn(const fs::path& dir) {
        std::error_code ec;
        const fs::directory_iterator files(dir, ec);

        return files == fs::directory_iterator() ? fs::path() : files->path();
    }

    // Prints each change of what the overlay showed.
    void PrintReadings(const std::vector<DrawnReading>& readings) {
        const DrawnReading* before = nullptr;

        for (const DrawnReading& reading : readings) {
            if (!before || !std::equal(reading.text, reading.text + DrawnReading::kCells, before->text)) {
                printf("  %s\n", TextOf(reading).c_str());
            }

            before = &reading;
        }
    }

}

void PerformanceOverlayTest::SetUp() {
    dir_ = OutFolder() / testing::UnitTest::GetInstance()->current_test_info()->name();
    std::string error;
    ASSERT_TRUE(SetUpObsTest(OutFolder(), dir_, {}, &obs_, &error)) << error;
}

OverlayRun PerformanceOverlayTest::RecordOverlayWithOneGame(const PerformanceGame& game) const {
    OverlayRun run;
    FakeGameProcess process;

    if (!StartGame(game, dir_ / "game", &process, &run.error)) {
        return run;
    }

    const auto play = [&](std::string* error) { return PlayOneGame(&process, error); };
    RecordOverlay(kOneGameMs + kNoGameMs, play, &run);

    return run;
}

OverlayRun PerformanceOverlayTest::RecordOverlayWithTwoGames(
    const PerformanceGame& older,
    const PerformanceGame& newer
) const {
    OverlayRun run;
    run.older = older;
    run.newer = newer;
    run.newerGameS = (kBothMs + kNewerAloneMs) / 1000.0;

    FakeGameProcess olderProcess;

    if (!StartGame(older, dir_ / "older", &olderProcess, &run.error)) {
        return run;
    }

    const auto play = [&](std::string* error) {
        return PlayTwoGames(&olderProcess, newer, dir_ / "newer", error);
    };

    RecordOverlay(kOneGameMs + kBothMs + kNewerAloneMs + kNoGameMs, play, &run);

    return run;
}

void PerformanceOverlayTest::RecordOverlay(
    DWORD holdMs,
    const BackgroundStep::Step& play,
    OverlayRun* run
) const {
    BackgroundStep games(play);
    std::string playError;
    const bool recorded = ReadOverlay(holdMs, &run->readings, &run->error);
    const bool played = games.Finish(&playError);

    if (recorded && !played) {
        run->error = playError;
    }
}

bool PerformanceOverlayTest::ReadOverlay(
    DWORD holdMs,
    std::vector<DrawnReading>* readings,
    std::string* error
) const {
    ObsRun setup;
    setup.sources = {"simoptix_performance_overlay"};
    setup.scale = kDrawnScale;
    setup.localAppData = dir_ / "appdata";
    setup.recordTo = dir_ / "recording";
    setup.holdMs = holdMs;

    if (!MakeEmptyFolder(setup.localAppData, error) || !MakeEmptyFolder(setup.recordTo, error)) {
        return false;
    }

    std::string log;
    const bool ran = RunObs(obs_, setup, &log, error);
    (void)Touch(dir_ / "obs.log", log.c_str());  // for a person: the test doesn't read it

    if (!ran) {
        *error = "OBS did not run: " + *error;
        return false;
    }

    const fs::path recording = RecordingIn(setup.recordTo);

    if (!ReadDrawn(recording, kReadsPerSecond, readings, error)) {
        *error = "the recording (" + recording.string() + ") was not read: " + *error;
        return false;
    }

    // The overlay appears some time after the recording starts.
    const auto isDrawn = [](const DrawnReading& reading) { return reading.drawn; };
    readings->erase(readings->begin(), std::find_if(readings->begin(), readings->end(), isDrawn));

    if (readings->empty()) {
        *error = "the recording does not show the overlay";
        return false;
    }

    PrintReadings(*readings);

    return true;
}
