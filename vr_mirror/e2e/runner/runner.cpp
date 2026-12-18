// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// End-to-end test of simoptix_vr_mirror.exe, in GoogleTest: one test per scenario, which runs the
// scenario at Instant and at Look-ahead, and then compares Look-ahead with Instant (compare.h).
//
// For each run: runs a copy of the real simoptix_vr_mirror.exe against the fake PVR runtime
// (vr_mirror/e2e/fake_pvr), or, with frame_source=openxr, against the fake game with the OpenXR
// layer's frames (vr_mirror/e2e/fake_openxr), captures its output window with Windows Graphics Capture (the
// method OBS uses for "Windows 10 (1903 and up)" window capture), samples it like a 60 fps OBS recording, and
// reads from the pixel colors where the stabilized view points in every frame. That view track is then
// compared with the true head motion from the fake's log (measures.h). Each measure goes into the JUnit
// XML (RecordProperty). Each limit of the scenario, and each measure the look-ahead may not make worse
// than Instant, is an assertion.
//
// Usage: e2e_runner.exe [GoogleTest's options] [--background] [--tool <exe>] [--set key=value]
//   [--fake key=value] [--output WxH]
// (--gtest_filter=*/<scenario> runs one scenario, --gtest_list_tests lists them: .agents\skills\dev\
// reference\e2e.md.)

#include <windows.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <tlhelp32.h>

#include <cctype>

#include "analysis.h"
#include "capture.h"
#include "common.h"
#include "compare.h"
#include "measures.h"
#include "scenarios.h"
#include "shared/unique_handle.h"
#include "tool_process.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"

// What GoogleTest shows of a test's scenarios, in a list of the tests or a failure: their name. In the
// type's own namespace, where GoogleTest looks for it.
void PrintTo(const ScenarioSmoothings& scenario, std::ostream* out) {
    *out << scenario.name;
}

namespace {

    // The runner's own options (ParseArguments).
    struct Options {
        bool foreground = true;  // keep the tool window on top (unoccluded); --background turns this off
        std::string outputSize;  // --output WxH: tool window size for every scenario
        fs::path tool;           // --tool <exe>: test this build instead of mirror_app\simoptix_vr_mirror.exe
        std::map<std::string, std::string> settings;  // --set key=value: tool setting for every scenario
        // --fake key=value: fake runtime setting for every scenario (a scenario's own settings take
        // precedence)
        std::map<std::string, std::string> fake;
    };

    Options g_options;

    // Command-line text to a std::string (the arguments are plain ASCII: names, numbers, paths aren't
    // passed this way).
    std::string Narrow(const std::wstring& text) {
        std::string narrow;

        for (wchar_t letter : text) {
            narrow += static_cast<char>(letter < 128 ? letter : '?');
        }

        return narrow;
    }

    // vr_mirror\: the folder that holds mirror_app\ and e2e\, two above the runner in e2e\bin\.
    // Empty when Windows doesn't return the runner's path.
    fs::path Root() {
        wchar_t path[MAX_PATH];
        const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);

        if (length == 0 || length == MAX_PATH) {
            return {};
        }

        return fs::path(path).parent_path().parent_path().parent_path();
    }

    // The tool to test: `tool` (--tool), else the mirror app that the build made.
    fs::path ToolExe(const fs::path& root, const fs::path& tool) {
        return tool.empty() ? root / "mirror_app" / "simoptix_vr_mirror.exe" : tool;
    }

    bool IsRunning(const wchar_t* exe) {
        const UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        PROCESSENTRY32W entry = {sizeof(entry)};

        if (!snapshot || !Process32FirstW(snapshot.Get(), &entry)) {
            return false;
        }

        do {
            if (_wcsicmp(entry.szExeFile, exe) == 0) {
                return true;
            }
        } while (Process32NextW(snapshot.Get(), &entry));

        return false;
    }

    // OBS's own OpenXR Mirror source, or the real mirror app's OpenXR source, reads the same shared
    // memory as the fake game's frames (vr_mirror\frame_sources\openxr\openxr_share.h) and would take
    // some of them, making the OpenXR scenarios miss frames for a reason that has nothing to do with
    // the build under test (seen with OBS open: reference\e2e_results.md, run 10).
    void WarnIfCompetingForFrames() {
        if (IsRunning(L"obs64.exe")) {
            printf("WARNING: OBS (obs64.exe) is running. If it has an OpenXR Mirror source, the OpenXR\n");
            printf("  scenarios will miss frames to it. Close OBS before running them.\n\n");
        }

        if (IsRunning(L"simoptix_vr_mirror.exe")) {
            printf("WARNING: the mirror app (simoptix_vr_mirror.exe) is running. If its source reads the\n");

            printf(
                "  OpenXR layer, the OpenXR scenarios will miss frames to it. Close it before running "
                "them.\n\n"
            );
        }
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

    // A value as the JUnit XML holds it: enough digits to tell runs apart.
    std::string Formatted(double value) {
        char text[32];
        snprintf(text, sizeof(text), "%.9g", value);

        return text;
    }

    // A measure's name in the JUnit XML: the smoothing, and for a measure that belongs to the one before
    // it, that one's name too ("Instant: arrival to present: its spread").
    std::string PropertyName(int smoothing, const std::vector<Measure>& measures, size_t i) {
        const std::string& name = measures[i].name;
        const size_t start = name.find_first_not_of(' ');

        if (start == 0 || start == std::string::npos) {
            return std::string(SmoothingName(smoothing)) + ": " + name;
        }

        size_t owner = i;

        while (owner > 0 && measures[owner].name[0] == ' ') {
            owner--;
        }

        return std::string(SmoothingName(smoothing)) + ": " + measures[owner].name + ": "
               + name.substr(start);
    }

    void PrintLines(const std::vector<std::string>& lines) {
        for (const std::string& line : lines) {
            printf("%s\n", line.c_str());
        }

        fflush(stdout);
    }

    // Records each measure of a run at `smoothing` in the JUnit XML, and grades the run: each error, and
    // each measure that has a limit.
    void Grade(const Result& result, int smoothing) {
        for (const std::string& error : result.errors) {
            ADD_FAILURE() << error;
        }

        for (size_t i = 0; i < result.measures.size(); i++) {
            const Measure& measure = result.measures[i];
            const std::string name = PropertyName(smoothing, result.measures, i);
            testing::Test::RecordProperty(name, Formatted(measure.value));

            if (!measure.limit) {
                continue;
            }

            const double value = measure.value, limit = *measure.limit;

            if (measure.lessIsBetter) {
                EXPECT_LE(value, limit) << name;
            } else {
                EXPECT_GE(value, limit) << name;
            }
        }
    }

    // A graded measure's value at a smoothing other than Instant, no worse than Instant's by more than the
    // comparison allows (WithinAllowed). On a failure it shows Instant's value, how much worse the
    // comparison allows, and the allowed value.
    MATCHER_P(
        IsNoWorseThanInstant,
        compared,
        std::string(negation ? "is worse than" : "is no worse than") + " Instant's "
            + Formatted(*compared.values[0]) + " by more than "
            + Formatted(std::fabs(compared.allowed - *compared.values[0])) + ": "
            + (compared.lessIsBetter ? "at most " : "at least ") + Formatted(compared.allowed)
    ) {
        return WithinAllowed(compared, arg);
    }

    // Records the allowed value of each graded measure in the JUnit XML, and grades each.
    void GradeComparison(const Comparison& comparison) {
        for (const ComparedMeasure& compared : comparison.graded) {
            testing::Test::RecordProperty(
                "Look-ahead compared with Instant: " + compared.measure + ": allowed",
                Formatted(compared.allowed)
            );

            for (int k = 1; k < kSmoothings; k++) {
                if (!compared.isGraded[k]) {
                    continue;
                }

                SCOPED_TRACE(std::string(SmoothingName(k)) + " compared with Instant: " + compared.measure);
                const double measured = *compared.values[k];
                EXPECT_THAT(measured, IsNoWorseThanInstant(compared));
            }
        }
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

    // Each test runs the tool, and for OpenXR the fake game, once at each smoothing. TearDown stops them
    // where a run stopped midway.
    class ScenarioTest : public testing::TestWithParam<ScenarioSmoothings> {
    protected:
        void SetUp() override {
            root_ = Root();
            const fs::path tool = ToolExe(root_, g_options.tool);
            ASSERT_TRUE(fs::exists(tool)) << tool.string() << " not found: build the mirror app first";
        }

        void TearDown() override { StopProcesses(); }

        // Runs the scenario, and measures what the run left.
        Result Run(const Scenario& sc) {
            Result r;

            if (!sc.error.empty()) {
                AddError(r, sc.error);
                return r;
            }

            const std::string& size = g_options.outputSize.empty() ? sc.output : g_options.outputSize;
            const fs::path dir = PrepareFolder(sc, root_, g_options, size);
            Measured d;
            const bool recorded = Record(sc, dir, &d.caps, r);
            StopProcesses();

            if (!recorded || !LoadRun(sc, dir, &d, r)) {
                return r;
            }

            MeasureRun(sc, d, OutputAspect(size), r);

            return r;
        }

    private:
        // Runs the tool (and, for OpenXR, the fake game) for the scenario's time while its window is
        // captured. False, with the reason in the result, when something didn't start.
        bool Record(const Scenario& sc, const fs::path& dir, std::vector<ViewSample>* caps, Result& r) {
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

            const fs::path fakeGame = root_ / "e2e" / "bin" / "fake_openxr.exe";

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

        // Closes the tool, then stops the fake game; each only if it runs.
        void StopProcesses() {
            tool_.Close();
            game_.Stop();
        }

        fs::path root_;
        FakeGameProcess game_;
        ToolProcess tool_;
    };

    TEST_P(ScenarioTest, InstantAndLookahead) {
        const ScenarioSmoothings& scenario = GetParam();

        if (UsesOpenXr(scenario.bySmoothing[0])) {
            std::string error;
            ASSERT_TRUE(TakeOpenXrTestLock(&error)) << error;
        }

        Result results[kSmoothings];

        for (int k = 0; k < kSmoothings; k++) {
            const Scenario& sc = scenario.bySmoothing[k];
            printf("\n%s: %s\n", sc.name.c_str(), sc.description.c_str());
            fflush(stdout);
            results[k] = Run(sc);
            PrintLines(results[k].lines);

            SCOPED_TRACE(sc.name + " (" + SmoothingName(k) + ")");
            Grade(results[k], k);
        }

        const Comparison comparison = CompareSmoothings(scenario.bySmoothing[0], results);
        printf("\nLook-ahead compared with Instant\n");
        PrintLines(ComparisonLines(comparison));
        GradeComparison(comparison);
    }

    // The scenario's name, where GoogleTest permits only letters, digits and underscores: a replay's file
    // name can have others, which become underscores.
    std::string TestName(const testing::TestParamInfo<ScenarioSmoothings>& info) {
        std::string name = info.param.name;

        for (char& letter : name) {
            if (!std::isalnum(static_cast<unsigned char>(letter))) {
                letter = '_';
            }
        }

        return name;
    }

    INSTANTIATE_TEST_SUITE_P(
        E2e,
        ScenarioTest,
        testing::ValuesIn(AllScenarios(Root() / "e2e" / "replay")),
        TestName
    );

    // Reads the runner's own options, which InitGoogleTest left, into `options`. False, with the reason
    // printed, on an option it doesn't know.
    bool ParseArguments(int argc, wchar_t** argv, Options* options) {
        for (int i = 1; i < argc; i++) {
            const std::wstring option = argv[i];

            if (option == L"--background") {
                options->foreground = false;
                continue;
            }

            if (option == L"--tool" && i + 1 < argc) {
                options->tool = fs::absolute(argv[++i]);
                continue;
            }

            if ((option == L"--set" || option == L"--fake") && i + 1 < argc) {
                const std::wstring setting = argv[++i];
                const size_t equals = setting.find(L'=');
                auto& settings = option == L"--set" ? options->settings : options->fake;

                if (equals != std::wstring::npos) {
                    settings[Narrow(setting.substr(0, equals))] = Narrow(setting.substr(equals + 1));
                }

                continue;
            }

            if (option == L"--output" && i + 1 < argc) {
                options->outputSize = Narrow(argv[++i]);
                continue;
            }

            printf(
                "unknown option %s (to run one scenario: --gtest_filter=*/<scenario>)\n",
                Narrow(option).c_str()
            );

            return false;
        }

        return true;
    }

}

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    if (!ParseArguments(argc, argv, &g_options)) {
        return 1;
    }

    // A list of the tests (gtest_discover_tests reads it) holds nothing else.
    if (GTEST_FLAG_GET(list_tests)) {
        return RUN_ALL_TESTS();
    }

    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave the mirror app or the fake game running\n");
    }

    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WarnIfCompetingForFrames();

    return RUN_ALL_TESTS();
}
