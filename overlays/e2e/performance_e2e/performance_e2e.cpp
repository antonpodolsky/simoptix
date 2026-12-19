// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// performance_e2e: the Performance Overlay end to end, in the real, built Overlays plugin, with the OpenXR
// layer's own frame timing. OBS (shared\e2e\private_obs.h) shows the overlay and records it, while two fake
// OpenXR games (vr_mirror\e2e\fake_openxr) run:
//  - the older game, at 120 Hz with a CPU time of 3 ms, draws a scene, so its GPU time is known
//  - the newer game, at 45.25 Hz with a CPU time of 13 ms, draws no scene, so its GPU time isn't known. It
//    starts while the older one runs, and the older one closes first.
// The test reads the numbers back from the recording (drawn_readings.h). The overlay must show the older
// game's numbers, then only the newer game's from its start to its end, also while the older one closes, and
// then "--" in each cell.
//
// Needs OBS installed, and OBS, LMU, and the VR games and apps that use OpenXR closed. Takes about 45 s (the
// first run longer: it copies OBS).
//
// Usage: performance_e2e.exe, from anywhere. It works in overlays\e2e\out\performance\.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "drawn_readings.h"
#include "shared/e2e/child_processes.h"
#include "shared/e2e/private_obs.h"
#include "shared/performance/performance_share.h"
#include "shared/unique_handle.h"
#include "vr_mirror/e2e/runner/tool_process.h"

namespace {

    // A fake game, and the numbers that the overlay must show for it.
    struct Game {
        const char* name;
        double refreshHz;
        int cpuMs;
        bool scene;  // it draws a scene, so its GPU time is known
    };

    // If both games wrote their frame times, the overlay would show those of the game that wrote last. The
    // older one is the faster, so that is mostly its own. The overlay takes one reading a second, and the
    // newer one's quarter of a frame moves each reading to another point between its frames.
    constexpr Game kOlder = {"older", 120, 3, true};
    constexpr Game kNewer = {"newer", 45.25, 13, false};

    constexpr double kFpsMargin = 3;  // frames a second
    constexpr int kCpuMargin = 5;     // percent of the frame's time

    // The run, from the moment that the overlay reads the older game.
    constexpr DWORD kOlderAloneMs = 5000, kBothMs = 6000, kNewerAloneMs = 6000, kNoGameMs = 4000;
    constexpr DWORD kOverlayWaitMs = 40000;  // for OBS to start and show the overlay

    constexpr double kReadsPerSecond = 10;
    // A reading holds one second, so for about this long it can hold the frames of before and after a game's
    // start or end (seconds).
    constexpr double kMaxChangeS = 2.5;

    int g_failures = 0;

    void Check(bool ok, const std::string& what) {
        printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        g_failures += ok ? 0 : 1;
    }

    std::string StopEventOf(const Game& game) {
        const std::string process = std::to_string(GetCurrentProcessId());
        return "Local\\SimOptix.PerformanceE2E.Stop." + process + "." + game.name;
    }

    bool StartGame(const fs::path& repo, const fs::path& out, const Game& game, FakeGameProcess* process) {
        const fs::path dir = out / game.name, settings = dir / "fake_openxr.cfg";
        const std::string stopEvent = StopEventOf(game);
        std::error_code ec;
        fs::create_directories(dir, ec);
        // A quarter of the default image's sides: the overlay shows no image.
        std::ofstream(settings) << "log=" << (dir / "fake_openxr.log").string()
                                << "\nstop_event=" << stopEvent
                                << "\nwidth=1271\nheight=1042\nrefresh_hz=" << game.refreshHz
                                << "\ncpu_ms=" << game.cpuMs << "\nscene=" << (game.scene ? 1 : 0) << "\n";

        return LaunchFakeGame(
            dir,
            repo / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe",
            settings,
            std::wstring(stopEvent.begin(), stopEvent.end()),
            process
        );
    }

    // Waits until the overlay reads the frame times that the layer shares.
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

    // The games' starts and ends while OBS records.
    struct GamesRun {
        bool overlayRead = false, newerStarted = false;
    };

    GamesRun RunGames(const fs::path& repo, const fs::path& out, FakeGameProcess* older) {
        GamesRun run;
        FakeGameProcess newer;
        run.overlayRead = WaitForOverlay();

        if (run.overlayRead) {
            Sleep(kOlderAloneMs);
            run.newerStarted = StartGame(repo, out, kNewer, &newer);
            Sleep(kBothMs);
        }

        StopFakeGame(*older);

        if (run.newerStarted) {
            Sleep(kNewerAloneMs);
            StopFakeGame(newer);
        }

        return run;
    }

    // Whether `text` is a number from `low` to `high`, followed by `unit`.
    bool IsBetween(const std::string& text, double low, double high, const std::string& unit) {
        char* end = nullptr;
        const long value = strtol(text.c_str(), &end, 10);
        return end != text.c_str() && end == text.c_str() + text.size() - unit.size() && unit == end
               && value >= low && value <= high;
    }

    bool IsOf(const DrawnReading& r, const Game& game) {
        const double headroom = 100 - 100 * game.cpuMs * game.refreshHz / 1000;
        const std::string& gpu = r.text[DrawnReading::kGpu];
        return IsBetween(
                   r.text[DrawnReading::kFps],
                   game.refreshHz - kFpsMargin,
                   game.refreshHz + kFpsMargin,
                   ""
               )
               && IsBetween(r.text[DrawnReading::kCpu], headroom - kCpuMargin, headroom + kCpuMargin, "%")
               && (game.scene ? IsBetween(gpu, 0, 100, "%") : gpu == "--");
    }

    bool IsUnknown(const DrawnReading& r) {
        return r.text[DrawnReading::kFps] == "--" && r.text[DrawnReading::kGpu] == "--"
               && r.text[DrawnReading::kCpu] == "--";
    }

    std::string Shown(const DrawnReading& r) {
        char time[16];
        snprintf(time, sizeof(time), "%.1f s: ", r.t);
        return time + r.text[DrawnReading::kFps] + " FPS, " + r.text[DrawnReading::kGpu] + " GPU HR, "
               + r.text[DrawnReading::kCpu] + " CPU HR";
    }

    std::string Seconds(double s) {
        char text[16];
        snprintf(text, sizeof(text), "%.1f s", s);
        return text;
    }

    // Prints each change of what the overlay showed.
    void PrintReadings(const std::vector<DrawnReading>& readings) {
        std::string before;

        for (const DrawnReading& r : readings) {
            const std::string shown = Shown(r), numbers = shown.substr(shown.find(':'));

            if (numbers != before) {
                printf("        %s\n", shown.c_str());
            }

            before = numbers;
        }
    }

    void CheckReadings(const std::vector<DrawnReading>& readings) {
        const DrawnReading *firstOlder = nullptr, *lastOlder = nullptr;
        const DrawnReading *firstNewer = nullptr, *lastNewer = nullptr;

        for (const DrawnReading& r : readings) {
            if (IsOf(r, kOlder)) {
                firstOlder = firstOlder ? firstOlder : &r;
                lastOlder = &r;
            } else if (IsOf(r, kNewer)) {
                firstNewer = firstNewer ? firstNewer : &r;
                lastNewer = &r;
            }
        }

        Check(
            firstOlder != nullptr,
            "the overlay shows the older game's numbers, the GPU headroom among them"
        );
        Check(
            firstNewer != nullptr,
            "the overlay shows the newer game's numbers, with the GPU headroom as --"
        );

        if (!firstOlder || !firstNewer) {
            return;
        }

        // For a second the overlay can show neither game's numbers. The older game's don't come back then.
        Check(
            std::all_of(firstOlder, lastOlder, [](const DrawnReading& r) { return IsOf(r, kOlder); }),
            "the older game's numbers don't come back once they are gone"
        );
        Check(
            lastOlder < firstNewer && firstNewer->t - lastOlder->t <= kMaxChangeS,
            "it goes over to the newer game as that starts (in " + Seconds(firstNewer->t - lastOlder->t) + ")"
        );

        const DrawnReading* wrong = nullptr;

        for (const DrawnReading* r = firstNewer; r <= lastNewer && !wrong; r++) {
            wrong = IsOf(*r, kNewer) ? nullptr : r;
        }

        Check(
            !wrong,
            "from then on it shows only the newer game's numbers" + (wrong ? ", not " + Shown(*wrong) : "")
        );

        // Both games, then the newer one alone: the overlay shows the newer one past the older one's end.
        const double shown = lastNewer->t - firstNewer->t;
        const double least = (kBothMs + kNewerAloneMs) / 1000.0 - 2 * kMaxChangeS;
        Check(shown >= least, "...for " + Seconds(shown) + ", at least " + Seconds(least));

        const DrawnReading& last = readings.back();
        Check(IsUnknown(last), "with no game left, each cell shows --: " + Shown(last));
    }

    fs::path RecordingIn(const fs::path& dir) {
        std::error_code ec;

        for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
            return entry.path();
        }

        return {};
    }

}

int wmain() {
    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave OBS or a fake game running\n");
    }

    if (!ProgramsClosedForTest()) {
        return 2;
    }

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const fs::path repo = fs::path(self).parent_path().parent_path().parent_path().parent_path();
    const fs::path out = repo / "overlays" / "e2e" / "out" / "performance";
    std::error_code ec;
    fs::remove_all(out, ec);

    ObsRun run;
    run.sources = {"simoptix_performance_overlay"};
    run.scale = kDrawnScale;
    run.localAppData = out / "appdata";
    run.recordTo = out / "recording";
    run.holdMs = kOlderAloneMs + kBothMs + kNewerAloneMs + kNoGameMs;
    fs::create_directories(run.localAppData, ec);
    fs::create_directories(run.recordTo, ec);

    ObsCopy obs;
    std::string error;

    if (!PrepareObs(repo, out, {}, &obs, &error)) {
        printf("%s\n", error.c_str());
        return 2;
    }

    printf("the Performance Overlay with two games\n");
    FakeGameProcess older;

    if (!StartGame(repo, out, kOlder, &older)) {
        printf("the fake game (fake_openxr.exe) didn't start: build it first\n");
        return 2;
    }

    GamesRun games;
    std::thread play([&] { games = RunGames(repo, out, &older); });
    std::string log;
    const bool ran = RunObs(obs, run, &log, &error);
    play.join();
    std::ofstream(out / "obs.log", std::ios::binary) << log;

    Check(ran, ran ? "OBS ran and closed" : "OBS ran: " + error);
    Check(
        games.overlayRead && games.newerStarted,
        "the overlay read the older game, and the newer one started"
    );

    const fs::path recording = RecordingIn(run.recordTo);
    std::vector<DrawnReading> readings;

    if (!ReadDrawn(recording, kReadsPerSecond, &readings, &error)) {
        Check(false, "the recording: " + error);
    }

    // The overlay appears some time after the recording starts.
    while (!readings.empty() && !readings.front().drawn) {
        readings.erase(readings.begin());
    }

    PrintReadings(readings);

    if (readings.empty()) {
        Check(false, "the recording shows the overlay");
    } else {
        CheckReadings(readings);
    }

    printf(
        "%s (%d failed). The run's files: %ls\n",
        g_failures ? "FAILED" : "passed",
        g_failures,
        out.c_str()
    );
    return g_failures ? 1 : 0;
}
