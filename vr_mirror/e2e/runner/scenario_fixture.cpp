// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "scenario_fixture.h"

#include "capture.h"
#include "measures.h"
#include "runner_options.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"

namespace {

    // The tool to test: `tool` (--tool), else the mirror app that the build made.
    fs::path ToolExe(const fs::path& root, const fs::path& tool) {
        return tool.empty() ? root / "mirror_app" / "simoptix_vr_mirror.exe" : tool;
    }

    // The width / height of a tool window of `size` (WxH).
    double OutputAspect(const std::string& size) {
        const size_t x = size.find('x');
        const double width = std::atof(size.substr(0, x).c_str());
        const double height = x != std::string::npos ? std::atof(size.substr(x + 1).c_str()) : 0;

        return height > 0 ? width / height : 16.0 / 9.0;
    }

    // A scenario's folder: a private copy of the real tool next to the fake runtime, and the tool's ini,
    // with the settings of `options` and the window's client `size` (WxH).
    fs::path
    PrepareFolder(const Scenario& sc, const fs::path& root, const Options& options, const std::string& size) {
        const fs::path dir = root / "e2e" / "out" / sc.name;
        fs::remove_all(dir);
        fs::create_directories(dir);

        // A private copy of the real tool next to the fake runtime. A distinct exe name keeps the
        // tool's handle lookup away from any other simoptix_vr_mirror.exe that may be running.
        const fs::path exe = dir / "simoptix_vr_mirror_e2e.exe";
        fs::copy_file(ToolExe(root, options.tool), exe);
        fs::copy_file(root / "e2e" / "bin" / "libPVRClient64.dll", dir / "libPVRClient64.dll");

        std::ofstream(dir / "simoptix_vr_mirror.ini") << [&] {
            std::ostringstream ini;
            ini << "[mirror]\n";

            for (const auto& kv : sc.settings) {
                ini << kv.first << "=" << kv.second << "\n";
            }

            for (const auto& kv : options.settings) {
                if (!sc.settings.count(kv.first)) {
                    ini << kv.first << "=" << kv.second << "\n";
                }
            }

            const size_t x = size.find('x');

            if (x != std::string::npos) {
                ini << "output_width=" << size.substr(0, x) << "\noutput_height=" << size.substr(x + 1)
                    << "\n";
            }

            return ini.str();
        }();

        return dir;
    }

    void PrintLines(const std::vector<std::string>& lines) {
        for (const std::string& line : lines) {
            printf("%s\n", line.c_str());
        }

        fflush(stdout);
    }

    // Writes the settings of the scenario's fake (the runtime or the game) into `path`: the motion, the
    // fake's log beside the file, the event that stops the fake game (`stopEvent`, empty for the fake
    // runtime), and the scenario's own settings, which `fake` (--fake) replaces.
    bool WriteScenarioFile(
        const fs::path& path,
        const Scenario& sc,
        const std::map<std::string, std::string>& fake,
        const std::string& stopEvent
    ) {
        std::ofstream file(path);
        file << "motion=" << sc.motion << "\nlog=" << (path.parent_path() / "fake.log").string() << "\n";

        if (!stopEvent.empty()) {
            file << "stop_event=" << stopEvent << "\n";
        }

        for (const auto& setting : sc.fake) {
            if (!fake.count(setting.first)) {
                file << setting.first << "=" << setting.second << "\n";
            }
        }

        for (const auto& setting : fake) {
            file << setting.first << "=" << setting.second << "\n";
        }

        file.close();

        return file.good();
    }

    void RecordMeasures(const ScenarioRuns& runs) {
        for (int k = 0; k < kSmoothings; k++) {
            const std::vector<Measure>& measures = runs.results[k].measures;

            for (size_t i = 0; i < measures.size(); i++) {
                testing::Test::RecordProperty(MeasureName(k, measures, i), Formatted(measures[i].value));
            }
        }
    }

    // The scenario at smoothing `smoothing`, with its limits.
    Scenario AtSmoothing(const Scenario& instant, int smoothing, const Limits& limits) {
        Scenario sc = instant;
        sc.smoothing = smoothing;
        sc.limits = limits;
        // settings.h: 1 Instant, 2 Look-ahead
        sc.settings["smoothing"] = std::to_string(smoothing + 1);

        if (smoothing > 0) {
            sc.name += "_lookahead";
        }

        return sc;
    }

}

std::string Formatted(double value) {
    char text[32];
    snprintf(text, sizeof(text), "%.9g", value);

    return text;
}

std::string MeasureName(int smoothing, const std::vector<Measure>& measures, size_t i) {
    const std::string& name = measures[i].name;
    const size_t start = name.find_first_not_of(' ');

    if (start == 0 || start == std::string::npos) {
        return std::string(SmoothingName(smoothing)) + ": " + name;
    }

    size_t owner = i;

    while (owner > 0 && measures[owner].name[0] == ' ') {
        owner--;
    }

    return std::string(SmoothingName(smoothing)) + ": " + measures[owner].name + ": " + name.substr(start);
}

void ScenarioTest::SetUp() {
    const fs::path tool = ToolExe(Root(), g_options.tool);
    ASSERT_TRUE(fs::exists(tool)) << tool.string() << " not found: build the mirror app first";
}

void ScenarioTest::TearDown() {
    StopProcesses();
}

ScenarioRuns
ScenarioTest::RunAtBothSmoothings(const Scenario& scenario, const Limits& instant, const Limits& lookahead) {
    const Limits* const limits[kSmoothings] = {&instant, &lookahead};
    ScenarioRuns runs;
    runs.scenario = AtSmoothing(scenario, 0, instant);
    std::string error;

    if (UsesOpenXr(scenario) && !TakeOpenXrTestLock(&error)) {
        for (Result& result : runs.results) {
            AddError(result, error);
        }

        return runs;
    }

    for (int k = 0; k < kSmoothings; k++) {
        const Scenario sc = AtSmoothing(scenario, k, *limits[k]);
        printf("\n%s (%s)\n", sc.name.c_str(), SmoothingName(k));
        fflush(stdout);
        runs.results[k] = Run(sc);
        PrintLines(runs.results[k].lines);
    }

    RecordMeasures(runs);

    return runs;
}

Result ScenarioTest::Run(const Scenario& sc) {
    Result r;
    const std::string& size = g_options.outputSize.empty() ? sc.output : g_options.outputSize;
    const fs::path dir = PrepareFolder(sc, Root(), g_options, size);
    Measured d;
    const bool recorded = Record(sc, dir, &d.caps, r);
    StopProcesses();

    if (!recorded || !LoadRun(sc, dir, &d, r)) {
        return r;
    }

    MeasureRun(sc, d, OutputAspect(size), r);

    return r;
}

bool ScenarioTest::Record(const Scenario& sc, const fs::path& dir, std::vector<ViewSample>* caps, Result& r) {
    const fs::path exe = dir / "simoptix_vr_mirror_e2e.exe";
    const fs::path scenarioFile = dir / "scenario.cfg";

    // frame_source=openxr: the frames come from the fake game with the OpenXR layer's frames, a
    // process of its own beside the tool, which stops when this event is set.
    const bool openxr = UsesOpenXr(sc);

    const std::wstring stopEvent = L"Local\\simoptix_fake_openxr_stop_"
                                   + std::to_wstring(GetCurrentProcessId());

    if (!WriteScenarioFile(scenarioFile, sc, g_options.fake, openxr ? Narrow(stopEvent) : "")) {
        AddError(r, "the fake's settings were not written (" + scenarioFile.string() + ")");
        return false;
    }

    const fs::path fakeGame = Root() / "e2e" / "bin" / "fake_openxr.exe";

    if (openxr && !game_.Launch(dir, fakeGame, scenarioFile, stopEvent)) {
        AddError(r, "the fake game (fake_openxr.exe) did not start");
        return false;
    }

    if (!tool_.Launch(dir, exe, scenarioFile)) {
        AddError(r, "tool did not start or show its window (see tool.log)");
        return false;
    }

    if (g_options.foreground) {
        const UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW;
        SetWindowPos(tool_.Window(), HWND_TOPMOST, 0, 0, 0, 0, flags);
    }

    Sleep(1500);  // let the filter settle and the window show real frames

    // A fake game that stopped by itself: its output says why.
    if (openxr && game_.HasEnded()) {
        AddError(r, "the fake game (fake_openxr.exe) stopped: " + FakeGameOutput(dir));
        return false;
    }

    // Never destroyed: Windows can still be inside a capture callback after Stop(), and one
    // small object per scenario is cheaper than racing that.
    WindowCapture& cap = *new WindowCapture();

    if (!cap.Start(tool_.Window())) {
        AddError(r, "window capture failed to start");
        return false;
    }

    Sleep(static_cast<DWORD>(sc.seconds * 1000));
    cap.Stop();
    StopProcesses();
    *caps = cap.Samples();

    return true;
}

void ScenarioTest::StopProcesses() {
    tool_.Close();
    game_.Stop();
}
