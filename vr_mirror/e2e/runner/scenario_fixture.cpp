// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "scenario_fixture.h"

#include "capture.h"
#include "measures.h"
#include "runner_options.h"
#include "shared/e2e/openxr_test_lock.h"
#include "shared/e2e/test_requirements.h"

namespace {

    // The copy of the mirror app in a scenario's folder.
    constexpr const char* kAppCopy = "simoptix_vr_mirror_e2e.exe";

    // The mirror app to test: `tool` (--tool), else the one that the build made.
    fs::path AppExe(const fs::path& root, const fs::path& tool) {
        return tool.empty() ? root / "mirror_app" / "simoptix_vr_mirror.exe" : tool;
    }

    fs::path FakeGameExe() {
        return Root() / "e2e" / "bin" / "fake_openxr.exe";
    }

    // The width / height of a window of `size` (WxH).
    double OutputAspect(const std::string& size) {
        const size_t x = size.find('x');
        const double width = std::atof(size.substr(0, x).c_str());
        const double height = x != std::string::npos ? std::atof(size.substr(x + 1).c_str()) : 0;

        return height > 0 ? width / height : 16.0 / 9.0;
    }

    // The mirror app's ini: the scenario's settings, those of --set (`extra`) that it doesn't set itself, and
    // the window's client `size` (WxH).
    std::string
    MirrorIni(const Scenario& sc, const std::map<std::string, std::string>& extra, const std::string& size) {
        std::ostringstream ini;
        ini << "[mirror]\n";

        for (const auto& setting : sc.settings) {
            ini << setting.first << "=" << setting.second << "\n";
        }

        for (const auto& setting : extra) {
            if (!sc.settings.count(setting.first)) {
                ini << setting.first << "=" << setting.second << "\n";
            }
        }

        const size_t x = size.find('x');

        if (x != std::string::npos) {
            ini << "output_width=" << size.substr(0, x) << "\noutput_height=" << size.substr(x + 1) << "\n";
        }

        return ini.str();
    }

    // Makes the scenario's folder `dir`: a private copy of the real mirror app (`app`) next to the fake
    // runtime, and the mirror app's ini (`ini`). False, with the reason, when a file isn't made.
    bool PrepareFolder(
        const fs::path& dir,
        const fs::path& app,
        const fs::path& fakeRuntime,
        const std::string& ini,
        std::string* error
    ) {
        std::error_code ec;
        fs::remove_all(dir, ec);

        if (!ec) {
            fs::create_directories(dir, ec);
        }

        // A file name of its own keeps the mirror app's handle lookup away from any other
        // simoptix_vr_mirror.exe that may be running.
        if (!ec) {
            fs::copy_file(app, dir / kAppCopy, ec);
        }

        if (!ec) {
            fs::copy_file(fakeRuntime, dir / "libPVRClient64.dll", ec);
        }

        if (ec) {
            *error = "the scenario's folder was not made (" + dir.string() + "): " + ec.message();
            return false;
        }

        std::ofstream file(dir / "simoptix_vr_mirror.ini");
        file << ini;
        file.close();

        if (!file) {
            *error = "the mirror app's ini was not written in " + dir.string();
        }

        return file.good();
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
    Scenario AtSmoothing(const Scenario& scenario, int smoothing, const Limits& limits) {
        Scenario sc = scenario;
        sc.smoothing = smoothing;
        sc.limits = limits;
        // The setting's values are 1 Instant and 2 Look-ahead (settings.h).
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
    const fs::path app = AppExe(Root(), RunnerOptions().tool);
    std::error_code ec;
    ASSERT_TRUE(fs::exists(app, ec)) << app.string() << " not found: build the mirror app first";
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
    const Options& options = RunnerOptions();
    const std::string size = options.outputSize.empty() ? sc.output : options.outputSize;
    const fs::path dir = Root() / "e2e" / "out" / sc.name;
    const fs::path fakeRuntime = Root() / "e2e" / "bin" / "libPVRClient64.dll";
    const std::string ini = MirrorIni(sc, options.settings, size);
    std::string error;

    if (!PrepareFolder(dir, AppExe(Root(), options.tool), fakeRuntime, ini, &error)) {
        AddError(r, error);
        return r;
    }

    Measured measured;
    const bool recorded = Record(sc, dir, &measured.caps, r);
    StopProcesses();

    if (!recorded || !LoadRun(sc, dir, &measured, r)) {
        return r;
    }

    MeasureRun(sc, measured, OutputAspect(size), r);

    return r;
}

bool ScenarioTest::Record(const Scenario& sc, const fs::path& dir, std::vector<ViewSample>* caps, Result& r) {
    const fs::path exe = dir / kAppCopy;
    const fs::path scenarioFile = dir / "scenario.cfg";

    // With frame_source=openxr, the frames come from the fake game with the OpenXR layer's frames, a
    // process of its own beside the mirror app, which stops when this event is set.
    const bool openxr = UsesOpenXr(sc);

    const std::wstring stopEvent = L"Local\\simoptix_fake_openxr_stop_"
                                   + std::to_wstring(GetCurrentProcessId());

    if (!WriteScenarioFile(scenarioFile, sc, RunnerOptions().fake, openxr ? Narrow(stopEvent) : "")) {
        AddError(r, "the fake's settings were not written (" + scenarioFile.string() + ")");
        return false;
    }

    std::string error;

    if (!sc.olderGameMotion.empty() && !LaunchOlderGame(sc, dir, &error)) {
        AddError(r, error);
        return false;
    }

    if (openxr && !game_.Launch(dir, FakeGameExe(), scenarioFile, stopEvent)) {
        AddError(r, "the fake game (fake_openxr.exe) did not start");
        return false;
    }

    if (!tool_.Launch(dir, exe, scenarioFile)) {
        AddError(r, "the mirror app did not start or show its window (see tool.log)");
        return false;
    }

    // Not checked: where Windows refuses, the window may be covered, and the capture's measures show it.
    if (RunnerOptions().foreground) {
        const UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW;
        (void)SetWindowPos(tool_.Window(), HWND_TOPMOST, 0, 0, 0, 0, flags);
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

    Sleep(static_cast<DWORD>(sc.seconds * 500));
    olderGame_.Stop();  // nothing without one
    Sleep(static_cast<DWORD>(sc.seconds * 500));
    cap.Stop();
    StopProcesses();
    *caps = cap.Samples();

    return true;
}

bool ScenarioTest::LaunchOlderGame(const Scenario& scenario, const fs::path& dir, std::string* error) {
    Scenario older;
    older.motion = scenario.olderGameMotion;
    older.fake = scenario.olderGameSettings;

    const fs::path folder = dir / "older_game";
    const fs::path scenarioFile = folder / "scenario.cfg";

    const std::wstring stopEvent = L"Local\\simoptix_older_fake_openxr_stop_"
                                   + std::to_wstring(GetCurrentProcessId());

    std::error_code ec;
    fs::create_directories(folder, ec);

    if (ec || !WriteScenarioFile(scenarioFile, older, {}, Narrow(stopEvent))) {
        *error = "the older fake game's settings were not written (" + scenarioFile.string() + ")";
        return false;
    }

    if (!olderGame_.Launch(folder, FakeGameExe(), scenarioFile, stopEvent)) {
        *error = "the older fake game (fake_openxr.exe) did not start";
        return false;
    }

    for (int i = 0; i < 100 && !LayerMemoryExists(); i++) {
        Sleep(100);
    }

    if (!LayerMemoryExists()) {
        *error = "the older fake game (fake_openxr.exe) did not share its frames: " + FakeGameOutput(folder);
        return false;
    }

    Sleep(1000);

    return true;
}

void ScenarioTest::StopProcesses() {
    tool_.Close();
    game_.Stop();
    olderGame_.Stop();
}
