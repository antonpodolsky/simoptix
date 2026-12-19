// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "performance_fixture.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <thread>

#include "shared/performance/performance_share.h"
#include "shared/unique_handle.h"
#include "tool_process.h"

namespace {

    // The run, from the moment that the overlay reads the older game.
    constexpr DWORD kOlderAloneMs = 5000, kBothMs = 6000, kNewerAloneMs = 6000, kNoGameMs = 4000;
    constexpr DWORD kOverlayWaitMs = 40000;  // for OBS to start and show the overlay

    constexpr double kReadsPerSecond = 10;

    fs::path OutFolder() {
        return RepoFolder() / "overlays" / "e2e" / "out" / "performance";
    }

    // Starts the fake game in a folder of its own, `dir`. False if it didn't start.
    bool StartGame(const PerformanceGame& game, const fs::path& dir, FakeGameProcess* process) {
        const fs::path exe = RepoFolder() / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe";
        const fs::path settings = dir / "fake_openxr.cfg";

        const std::string stopEvent = "Local\\simoptix_performance_stop_" + dir.filename().string() + "_"
                                      + std::to_string(GetCurrentProcessId());

        std::error_code ec;
        fs::create_directories(dir, ec);
        std::ofstream file(settings);

        // A quarter of the default image's sides: the overlay shows no image.
        file << "log=" << (dir / "fake_openxr.log").string() << "\nstop_event=" << stopEvent
             << "\nwidth=1271\nheight=1042\nrefresh_hz=" << game.refreshHz << "\ncpu_ms=" << game.cpuMs
             << "\nscene=" << (game.drawsScene ? 1 : 0) << "\n";

        file.close();

        if (ec || !file) {
            return false;
        }

        return process->Launch(dir, exe, settings, std::wstring(stopEvent.begin(), stopEvent.end()));
    }

    // Waits until the overlay reads the frame times that the layer shares. False if it doesn't within
    // kOverlayWaitMs.
    bool WaitForOverlay() {
        for (DWORD waited = 0; waited < kOverlayWaitMs; waited += 50) {
            const UniqueHandle mapping(
                OpenFileMappingW(FILE_MAP_READ, FALSE, performance_share::kMappingName)
            );

            if (mapping) {
                const MappedView<performance_share::Header> header(
                    static_cast<performance_share::Header*>(
                        MapViewOfFile(mapping.Get(), FILE_MAP_READ, 0, 0, sizeof(performance_share::Header))
                    )
                );

                if (header && header->readerSigned.load() != 0) {
                    return true;
                }
            }

            Sleep(50);
        }

        return false;
    }

    // Starts and stops the games while OBS records. `older` already runs. Returns why that failed, or an
    // empty text.
    std::string PlayGames(const PerformanceGame& newer, const fs::path& newerDir, FakeGameProcess* older) {
        if (!WaitForOverlay()) {
            older->Stop();
            return "the overlay did not read the older game's frame times";
        }

        Sleep(kOlderAloneMs);
        FakeGameProcess newerProcess;
        const bool started = StartGame(newer, newerDir, &newerProcess);
        Sleep(kBothMs);
        older->Stop();

        if (!started) {
            return "the newer fake game (fake_openxr.exe) did not start";
        }

        Sleep(kNewerAloneMs);
        newerProcess.Stop();

        return "";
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
                printf(
                    "  %.1f s: %s FPS, %s GPU HR, %s CPU HR\n",
                    reading.t,
                    reading.text[DrawnReading::kFps].c_str(),
                    reading.text[DrawnReading::kGpu].c_str(),
                    reading.text[DrawnReading::kCpu].c_str()
                );
            }

            before = &reading;
        }
    }

}

void PerformanceOverlayTest::SetUp() {
    std::string error;
    ASSERT_TRUE(ObsAndLmuClosed(&error)) << error;
    ASSERT_TRUE(ClaimOpenXrLayer(&error)) << error;
    ASSERT_FALSE(RepoFolder().empty()) << "Windows did not return this program's path";

    dir_ = OutFolder() / testing::UnitTest::GetInstance()->current_test_info()->name();
    ASSERT_TRUE(MakeEmptyFolder(dir_, &error)) << error;
    ASSERT_TRUE(PrepareObs(RepoFolder(), OutFolder(), {}, &obs_, &error)) << error;
}

OverlayRun PerformanceOverlayTest::RecordOverlayWithTwoGames(
    const PerformanceGame& older,
    const PerformanceGame& newer
) const {
    OverlayRun run;
    run.older = older;
    run.newer = newer;
    run.newerGameS = (kBothMs + kNewerAloneMs) / 1000.0;

    ObsRun setup;
    setup.sources = {"simoptix_performance_overlay"};
    setup.scale = kDrawnScale;
    setup.localAppData = dir_ / "appdata";
    setup.recordTo = dir_ / "recording";
    setup.holdMs = kOlderAloneMs + kBothMs + kNewerAloneMs + kNoGameMs;

    if (!MakeEmptyFolder(setup.localAppData, &run.error) || !MakeEmptyFolder(setup.recordTo, &run.error)) {
        return run;
    }

    FakeGameProcess olderProcess;

    if (!StartGame(older, dir_ / "older", &olderProcess)) {
        run.error = "the older fake game (fake_openxr.exe) did not start";
        return run;
    }

    std::string gamesError;
    std::thread games([&] { gamesError = PlayGames(newer, dir_ / "newer", &olderProcess); });

    std::string log;
    const bool ran = RunObs(obs_, setup, &log, &run.error);
    games.join();
    std::ofstream(dir_ / "obs.log", std::ios::binary) << log;  // for a person: the test doesn't read it

    if (!ran) {
        run.error = "OBS did not run: " + run.error;
        return run;
    }

    if (!gamesError.empty()) {
        run.error = gamesError;
        return run;
    }

    if (!ReadDrawn(RecordingIn(setup.recordTo), kReadsPerSecond, &run.readings, &run.error)) {
        run.error = "the recording was not read: " + run.error;
        return run;
    }

    // The overlay appears some time after the recording starts.
    const auto isDrawn = [](const DrawnReading& reading) { return reading.drawn; };
    const auto firstDrawn = std::find_if(run.readings.begin(), run.readings.end(), isDrawn);
    run.readings.erase(run.readings.begin(), firstDrawn);

    if (run.readings.empty()) {
        run.error = "the recording does not show the overlay";
    }

    PrintReadings(run.readings);

    return run;
}
