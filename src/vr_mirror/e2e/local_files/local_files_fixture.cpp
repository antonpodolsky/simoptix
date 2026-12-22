// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_fixture.h"

#include <algorithm>

#include "fake_pvr_scenario.h"
#include "local_files_folder.h"
#include "shared/e2e/background_step.h"
#include "shared/e2e/fake_game_process.h"
#include "shared/e2e/fake_lmu_process.h"
#include "shared/e2e/obs_names.h"
#include "shared/e2e/openxr_test_lock.h"
#include "shared/e2e/test_environment.h"
#include "shared/e2e/test_files.h"
#include "shared/e2e/test_requirements.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/unique_handle.h"

namespace {

    // The fake LMU's options: a race for 300 s, which is longer than any run lasts.
    constexpr const wchar_t* kRaceOptions = L"300 --race";

    // The fake LMU's options: LMU's menus, also for 300 s.
    constexpr const wchar_t* kMenusOptions = L"300 --menus";

    // The fake LMU's options: the laps after its corner scripts for 90 s, from 14 s before lap 1, in which
    // the reader connects.
    std::wstring LapsOptions() {
        constexpr double kBeforeLapsS = 14;

        return L"90 --corners --start " + std::to_wstring(CornerScriptLapsStart() - kBeforeLapsS);
    }

    fs::path OutFolder() {
        return RepoFolder() / "src" / "vr_mirror" / "e2e" / "out" / "local_files";
    }

    bool WriteFakeOpenXrScenario(
        const fs::path& file,
        const RunFiles& files,
        GameDraws draws,
        const std::wstring& stopEvent
    ) {
        const std::string text = FakeGameSettingsBesideObs(files.dir, stopEvent)
                                 + "layer_log=1\nlog_burst=" + std::to_string(kBurstLines)
                                 + "\nscene=" + (draws == GameDraws::kScene ? "1" : "0") + "\n";

        return Touch(file, text.c_str());
    }

    bool ShowsOpenXrMirror(const ObsRun& setup) {
        return std::find(setup.sources.begin(), setup.sources.end(), kOpenXrMirror) != setup.sources.end();
    }

    // The plugins that OBS's log has no version line of.
    std::string PluginsNotLoaded(const std::string& obsLog) {
        std::string missing;

        for (const char* plugin : {kVrMirror, kOverlays}) {
            if (obsLog.find(std::string(plugin) + " loaded") == std::string::npos) {
                missing += std::string(missing.empty() ? "" : ", ") + plugin;
            }
        }

        return missing;
    }

    const wchar_t* HandshakeOption(Handshake handshake) {
        switch (handshake) {
            case Handshake::kRight:
                return L"--handshake";
            case Handshake::kOfAnotherLayer:
                return L"--wrong-name";
            default:
                return L"";
        }
    }

    // Runs the fake game that loads the built layer's DLL, with `appData` as its %LOCALAPPDATA%.
    bool RunLayerGame(const fs::path& appData, Handshake handshake, std::string* error) {
        const fs::path exe = RepoFolder() / "src" / "vr_mirror" / "e2e" / "bin" / "fake_layer_game.exe";

        const fs::path layer = RepoFolder() / "src" / "vr_mirror" / "frame_sources" / "openxr" / "bin"
                               / "XR_APILAYER_SIMOPTIX_frame_source.dll";

        std::wstring environment = EnvironmentWith({L"LOCALAPPDATA=" + appData.wstring()});

        std::wstring command = L"\"" + exe.wstring() + L"\" \"" + layer.wstring() + L"\" "
                               + HandshakeOption(handshake);

        STARTUPINFOW startup = {sizeof(startup)};
        PROCESS_INFORMATION process = {};

        const BOOL started = CreateProcessW(
            exe.c_str(),
            command.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_UNICODE_ENVIRONMENT,
            environment.data(),
            exe.parent_path().c_str(),
            &startup,
            &process
        );

        if (!started) {
            *error = "the fake game that loads the layer didn't start: " + std::to_string(GetLastError());
            return false;
        }

        const UniqueHandle processHandle(process.hProcess);
        const UniqueHandle threadHandle(process.hThread);

        if (WaitForSingleObject(processHandle.Get(), 10000) != WAIT_OBJECT_0) {
            // Without the wait, the next test could still find the game, and fail. Neither call is checked:
            // this test fails in any case.
            (void)TerminateProcess(processHandle.Get(), 1);
            (void)WaitForSingleObject(processHandle.Get(), 5000);
            *error = "the fake game that loads the layer didn't end within 10 s";

            return false;
        }

        DWORD code = 1;

        if (!GetExitCodeProcess(processHandle.Get(), &code) || code != 0) {
            *error = "the layer did not load, or did not answer the handshake as it must";
            return false;
        }

        return true;
    }

}

void RunFolderTest::SetUp() {
    ASSERT_FALSE(RepoFolder().empty()) << "Windows did not return this program's path";

    std::string error;
    ASSERT_TRUE(AreObsAndLmuClosed(&error)) << error;

    files_.dir = OutFolder() / testing::UnitTest::GetInstance()->current_test_info()->name();
    files_.appData = files_.dir / "appdata";
    files_.simoptix = files_.appData / "simoptix";
    files_.traces = files_.simoptix / "traces";
    files_.references = files_.simoptix / "references";
    files_.recordings = files_.dir / "recordings";

    const bool made = MakeEmptyFolder(files_.dir, &error) && MakeEmptyFolder(files_.traces, &error)
                      && MakeEmptyFolder(files_.recordings, &error);

    ASSERT_TRUE(made) << error;
}

void RunFolderTest::MakeFile(const fs::path& file) {
    if (!Touch(file)) {
        files_.error = "an older file was not written: " + file.string();
    }
}

void RunFolderTest::MakeOtherFiles(const fs::path& folder, const std::vector<const wchar_t*>& names) {
    for (const wchar_t* name : names) {
        MakeFile(folder / name);
    }
}

void LocalFilesTest::SetUp() {
    ASSERT_NO_FATAL_FAILURE(RunFolderTest::SetUp());

    std::string error;

    const bool
        prepared = PrepareObs(RepoFolder(), OutFolder(), {FakePvrRuntime(RepoFolder())}, &obs_, &error);

    ASSERT_TRUE(prepared) << error;
}

void LocalFilesTest::SeedOlderTraces(int count) {
    for (int i = 0; i < count; i++) {
        MakeFile(files_.traces / (SeedStem(kTraceName, i) + L"_ticks.csv"));
        MakeFile(files_.traces / (SeedStem(kTraceName, i) + SourceEnding(i)));
    }

    MakeOtherFiles(files_.traces, kOtherTraceFiles);
}

void LocalFilesTest::SeedOlderCrashDumps(int count) {
    for (int i = 0; i < count; i++) {
        const wchar_t* ending = i % 2 ? L"_c0000005_vr_mirror.dmp" : L"_c0000005_overlays.dmp";
        MakeFile(files_.simoptix / (SeedStem(kCrashDumpName, i) + ending));
    }

    MakeOtherFiles(files_.simoptix, kOtherCrashDumps);
}

RunFiles LocalFilesTest::RunObsWithoutGame(const ObsRun& setup) const {
    RunFiles files = files_;

    if (files.error.empty() && ShowsOpenXrMirror(setup) && !ClaimOpenXrLayer(&files.error)) {
        return files;
    }

    return Run(setup, kNever);
}

RunFiles LocalFilesTest::RunObsWithPimaxGame(const ObsRun& setup) const {
    return Run(setup, 0);
}

RunFiles LocalFilesTest::RunObsWithOpenXrGame(const ObsRun& setup, GameDraws draws) const {
    RunFiles files = files_;

    if (!files.error.empty() || !ClaimOpenXrLayer(&files.error)) {
        return files;
    }

    const std::wstring stopEvent = L"Local\\simoptix_local_files_stop_"
                                   + std::to_wstring(GetCurrentProcessId()) + L"_"
                                   + files.dir.filename().wstring();

    const fs::path scenario = files.dir / "fake_openxr.cfg";

    if (!WriteFakeOpenXrScenario(scenario, files, draws, stopEvent)) {
        files.error = "the fake game's settings were not written: " + scenario.string();
        return files;
    }

    FakeGameProcess game;
    const std::vector<std::wstring> set = {L"LOCALAPPDATA=" + files.appData.wstring()};

    if (!game.Launch(files.dir, scenario, stopEvent, set, &files.error)) {
        return files;
    }

    files = Run(setup, kNever);
    game.Stop();

    return files;
}

RunFiles LocalFilesTest::Run(ObsRun setup, double gameStartS) const {
    RunFiles files = files_;

    if (!files.error.empty()) {
        return files;
    }

    // Also where no fake OpenXR game runs: the OpenXR source would read the frames of another test's game.
    if (ShowsOpenXrMirror(setup) && !TakeOpenXrTestLock(&files.error)) {
        return files;
    }

    const fs::path pvrScenario = files.dir / "fake_pvr.cfg";
    setup.localAppData = files.appData;
    setup.logFolder = files.dir;
    setup.environment = FakePvrEnvironment(pvrScenario);

    if (!WriteFakePvrScenario(pvrScenario, gameStartS)) {
        files.error = "the fake runtime's settings were not written: " + pvrScenario.string();
        return files;
    }

    if (!RunObs(obs_, setup, &files.obsLog, &files.error)) {
        return files;
    }

    const std::string notLoaded = PluginsNotLoaded(files.obsLog);

    if (!notLoaded.empty()) {
        files.error = "OBS did not load " + notLoaded;
    }

    return files;
}

void LmuTest::SetUp() {
    if (!IsFakeLmuBuilt()) {
        GTEST_SKIP() << kFakeLmuNotBuilt;
    }

    ASSERT_NO_FATAL_FAILURE(LocalFilesTest::SetUp());
}

RunFiles LmuTest::RunObsWithFakeLmu(const ObsRun& setup, const std::wstring& options) const {
    RunFiles files = files_;
    FakeLmuProcess lmu;

    if (!files.error.empty() || !lmu.Launch(options, &files.error)) {
        return files;
    }

    return RunObsWithPimaxGame(setup);
}

void FullTelemetryTest::SeedOlderFullTelemetry(int count) {
    for (int i = 0; i < count; i++) {
        MakeFile(files_.traces / (SeedStem(kFullTelemetryName, i) + kFullTelemetryEnding));
    }

    MakeOtherFiles(files_.traces, kOtherFullTelemetryFiles);
}

RunFiles FullTelemetryTest::RunObsWithRace(const ObsRun& setup) const {
    return RunObsWithFakeLmu(setup, kRaceOptions);
}

RunFiles FullTelemetryTest::RunObsWithMenus(const ObsRun& setup) const {
    return RunObsWithFakeLmu(setup, kMenusOptions);
}

void CornerReferenceTest::SeedOtherReferences() {
    if (!MakeEmptyFolder(files_.references, &files_.error)) {
        return;
    }

    MakeOtherFiles(files_.references, kOtherReferenceFiles);
}

RunFiles CornerReferenceTest::RunObsWithLaps(const ObsRun& setup) const {
    return RunObsWithFakeLmu(setup, LapsOptions());
}

void LayerLogTest::SeedOlderLayerLogs(int count) {
    for (int i = 0; i < count; i++) {
        MakeFile(files_.simoptix / (SeedStem(kLayerLogName, i) + L".log"));
    }

    MakeOtherFiles(files_.simoptix, kOtherLayerLogs);
}

void LayerLogTest::SeedLayerLogsOfNextSeconds(int seconds) {
    std::vector<std::wstring> stems;

    if (!StemsOfNextSeconds(kLayerLogName, seconds, &stems, &files_.error)) {
        return;
    }

    for (const std::wstring& stem : stems) {
        files_.logsOfNextSeconds.push_back(stem + L".log");
        MakeFile(files_.simoptix / files_.logsOfNextSeconds.back());
    }
}

RunFiles LayerLogTest::RunGameWithLayer(Handshake handshake) const {
    RunFiles files = files_;

    if (files.error.empty() && TakeOpenXrTestLock(&files.error)) {
        (void)RunLayerGame(files.appData, handshake, &files.error);  // a failure is in `files`
    }

    return files;
}

RunFiles LayerLogTest::RunTwoGamesWithLayerAtOnce(Handshake handshake) const {
    RunFiles files = files_;

    if (!files.error.empty() || !TakeOpenXrTestLock(&files.error)) {
        return files;
    }

    BackgroundStep second([&](std::string* error) { return RunLayerGame(files.appData, handshake, error); });
    const bool firstRan = RunLayerGame(files.appData, handshake, &files.error);
    std::string secondError;

    if (!second.Finish(&secondError) && firstRan) {
        files.error = secondError;
    }

    return files;
}
