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
#include "vr_mirror/e2e/fake_game/openxr_game_lock.h"

// What GoogleTest shows of a test's scenarios, in a list of the tests or a failure: their name. In the
// type's own namespace, where GoogleTest looks for it.
void PrintTo(const ScenarioSmoothings& scenario, std::ostream* out) {
    *out << scenario.name;
}

namespace {

    bool g_foreground = true;  // keep the tool window on top (unoccluded); --background turns this off
    std::string g_outputSize;  // --output WxH: tool window size for every scenario
    fs::path g_tool;           // --tool <exe>: test this build instead of mirror_app\simoptix_vr_mirror.exe
    std::map<std::string, std::string> g_settings;  // --set key=value: tool setting for every scenario
    std::map<std::string, std::string> g_fake;  // --fake key=value: fake runtime setting for every scenario
                                                // (a scenario's own settings take precedence)

    // Command-line text to a std::string (the arguments are plain ASCII: names, numbers, paths aren't
    // passed this way).
    std::string Narrow(const std::wstring& w) {
        std::string s;
        for (wchar_t c : w) {
            s += char(c < 128 ? c : '?');
        }
        return s;
    }

    // vr_mirror\: the folder that holds mirror_app\ and e2e\, two above the runner in e2e\bin\.
    fs::path Root() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        return fs::path(path).parent_path().parent_path().parent_path();
    }

    fs::path ToolExe(const fs::path& root) {
        return g_tool.empty() ? root / "mirror_app" / "simoptix_vr_mirror.exe" : g_tool;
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

    // The tool window's client size, WxH (--output, else the scenario's size).
    const std::string& OutputSize(const Scenario& sc) {
        return g_outputSize.empty() ? sc.output : g_outputSize;
    }

    // The tool window's width / height.
    double OutputAspect(const Scenario& sc) {
        const std::string& size = OutputSize(sc);
        const size_t x = size.find('x');
        const double width = std::atof(size.substr(0, x).c_str());
        const double height = x != std::string::npos ? std::atof(size.substr(x + 1).c_str()) : 0;
        return height > 0 ? width / height : 16.0 / 9.0;
    }

    // A scenario's folder: a private copy of the real tool next to the fake runtime, and the tool's ini.
    fs::path PrepareFolder(const Scenario& sc, const fs::path& root) {
        fs::path dir = root / "e2e" / "out" / sc.name;
        fs::remove_all(dir);
        fs::create_directories(dir);

        // A private copy of the real tool next to the fake runtime. A distinct exe name keeps the
        // tool's handle lookup away from any other simoptix_vr_mirror.exe that may be running.
        fs::path exe = dir / "simoptix_vr_mirror_e2e.exe";
        fs::copy_file(ToolExe(root), exe);
        fs::copy_file(root / "e2e" / "bin" / "libPVRClient64.dll", dir / "libPVRClient64.dll");

        std::ofstream(dir / "simoptix_vr_mirror.ini") << [&] {
            std::ostringstream ini;
            ini << "[mirror]\n";
            for (const auto& kv : sc.settings) {
                ini << kv.first << "=" << kv.second << "\n";
            }
            for (const auto& kv : g_settings) {
                if (!sc.settings.count(kv.first)) {
                    ini << kv.first << "=" << kv.second << "\n";
                }
            }

            const std::string& size = OutputSize(sc);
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
    void Grade(const Result& r, int smoothing) {
        for (const std::string& error : r.errors) {
            ADD_FAILURE() << error;
        }

        for (size_t i = 0; i < r.measures.size(); i++) {
            const Measure& m = r.measures[i];
            const std::string name = PropertyName(smoothing, r.measures, i);
            testing::Test::RecordProperty(name, Formatted(m.value));

            if (!m.limit) {
                continue;
            }

            const double value = m.value, limit = *m.limit;

            if (m.lessIsBetter) {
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
    void GradeComparison(const Comparison& c) {
        for (const ComparedMeasure& m : c.graded) {
            testing::Test::RecordProperty(
                "Look-ahead compared with Instant: " + m.measure + ": allowed",
                Formatted(m.allowed)
            );

            for (int k = 1; k < kSmoothings; k++) {
                if (!m.graded[k]) {
                    continue;
                }

                SCOPED_TRACE(std::string(SmoothingName(k)) + " compared with Instant: " + m.measure);
                const double measured = *m.values[k];
                EXPECT_THAT(measured, IsNoWorseThanInstant(m));
            }
        }
    }

    // Each test runs the tool, and for OpenXR the fake game, once at each smoothing. TearDown stops them
    // where a run stopped midway.
    class ScenarioTest : public testing::TestWithParam<ScenarioSmoothings> {
    protected:
        void SetUp() override {
            root_ = Root();
            const fs::path tool = ToolExe(root_);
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

            const fs::path dir = PrepareFolder(sc, root_);
            Measured d;
            const bool recorded = Record(sc, dir, &d.caps, r);
            StopProcesses();

            if (!recorded || !LoadRun(sc, dir, &d, r)) {
                return r;
            }

            MeasureRun(sc, d, OutputAspect(sc), r);
            return r;
        }

    private:
        // Runs the tool (and, for OpenXR, the fake game) for the scenario's time while its window is
        // captured. False, with the reason in the result, when something didn't start.
        bool Record(const Scenario& sc, const fs::path& dir, std::vector<ViewSample>* caps, Result& r) {
            const fs::path exe = dir / "simoptix_vr_mirror_e2e.exe";
            const fs::path scenarioFile = dir / "scenario.cfg", logFile = dir / "fake.log";

            // frame_source=openxr: the frames come from the fake game with the OpenXR layer's frames, a
            // process of its own beside the tool, which stops when this event is set.
            const bool openxr = UsesOpenXr(sc);
            const std::wstring stopEvent = L"Local\\SimOptix.FakeOpenXR.Stop."
                                           + std::to_wstring(GetCurrentProcessId());

            {
                std::ofstream cfg(scenarioFile);
                cfg << "motion=" << sc.motion << "\nlog=" << logFile.string() << "\n";
                if (openxr) {
                    cfg << "stop_event=" << Narrow(stopEvent) << "\n";
                }
                for (const auto& kv : sc.fake) {
                    if (!g_fake.count(kv.first)) {
                        cfg << kv.first << "=" << kv.second << "\n";
                    }
                }

                for (const auto& kv : g_fake) {
                    cfg << kv.first << "=" << kv.second << "\n";
                }
            }

            const fs::path fakeGame = root_ / "e2e" / "bin" / "fake_openxr.exe";

            if (openxr && !LaunchFakeGame(dir, fakeGame, scenarioFile, stopEvent, &game_)) {
                AddError(r, "the fake game (fake_openxr.exe) did not start");
                return false;
            }

            if (!Launch(dir, exe, scenarioFile, &tool_)) {
                AddError(r, "tool did not start or show its window (see tool.log)");
                return false;
            }

            if (g_foreground) {
                SetWindowPos(tool_.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            }

            Sleep(1500);  // let the filter settle and the window show real frames

            // A fake game that stopped by itself: its output says why.
            if (openxr && HasEnded(game_)) {
                AddError(r, "the fake game (fake_openxr.exe) stopped: " + FakeGameOutput(dir));
                return false;
            }

            // Never destroyed: Windows can still be inside a capture callback after Stop(), and one
            // small object per scenario is cheaper than racing that.
            WindowCapture& cap = *new WindowCapture();
            if (!cap.Start(tool_.hwnd)) {
                AddError(r, "window capture failed to start");
                return false;
            }

            Sleep(DWORD(sc.seconds * 1000));
            cap.Stop();
            StopProcesses();
            *caps = cap.Samples();
            return true;
        }

        // Closes the tool, then stops the fake game; each only if it runs.
        void StopProcesses() {
            if (tool_.pi.hProcess) {
                Close(tool_);
            }

            tool_ = {};
            StopFakeGame(game_);
        }

        fs::path root_;
        ToolProcess tool_;
        FakeGameProcess game_;
    };

    TEST_P(ScenarioTest, InstantAndLookahead) {
        const ScenarioSmoothings& scenario = GetParam();

        if (UsesOpenXr(scenario.at[0])) {
            ASSERT_TRUE(LockOpenXrGameForTest()) << "the OpenXR tests' lock (openxr_game_lock.h)";
        }

        Result results[kSmoothings];

        for (int k = 0; k < kSmoothings; k++) {
            const Scenario& sc = scenario.at[k];
            printf("\n%s: %s\n", sc.name.c_str(), sc.description.c_str());
            fflush(stdout);
            results[k] = Run(sc);
            PrintLines(results[k].lines);

            SCOPED_TRACE(sc.name + " (" + SmoothingName(k) + ")");
            Grade(results[k], k);
        }

        const Comparison comparison = CompareSmoothings(scenario.at[0], results);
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

    // Reads the runner's own options, which InitGoogleTest left, into the g_ settings. False, with the
    // reason, on an option it doesn't know.
    bool ParseArguments(int argc, wchar_t** argv) {
        for (int i = 1; i < argc; i++) {
            std::wstring a = argv[i];
            if (a == L"--background") {
                g_foreground = false;
                continue;
            }

            if (a == L"--tool" && i + 1 < argc) {
                g_tool = fs::absolute(argv[++i]);
                continue;
            }

            if ((a == L"--set" || a == L"--fake") && i + 1 < argc) {
                std::wstring kv = argv[++i];
                const size_t eq = kv.find(L'=');
                if (eq != std::wstring::npos) {
                    (a == L"--set" ? g_settings
                                   : g_fake)[Narrow(kv.substr(0, eq))] = Narrow(kv.substr(eq + 1));
                }

                continue;
            }

            if (a == L"--output" && i + 1 < argc) {
                std::wstring v = argv[++i];
                g_outputSize = Narrow(v);
                continue;
            }

            printf(
                "unknown option %s (to run one scenario: --gtest_filter=*/<scenario>)\n",
                Narrow(a).c_str()
            );
            return false;
        }

        return true;
    }

}

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    if (!ParseArguments(argc, argv)) {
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
