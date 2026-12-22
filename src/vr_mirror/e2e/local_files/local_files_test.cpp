// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test: the files that the OBS plugins and the OpenXR layer write into
// %LOCALAPPDATA%\simoptix, and the lines that they log, with Debug on and off. OBS, LMU, and the
// other VR games and apps that use OpenXR must be closed.
//
// Usage: local_files_e2e.exe [GoogleTest's options], from anywhere. Each test works in its own folder,
// src\vr_mirror\e2e\out\local_files\<test>\.
#include "corner_reference_expect.h"
#include "full_telemetry_expect.h"
#include "local_files_expect.h"
#include "local_files_fixture.h"
#include "shared/e2e/obs_names.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

namespace {

    constexpr int kLeftEye = 0, kRightEye = 1;

    TEST_F(LocalFilesTest, ShouldLogSettings_AndNoGameEye_WithoutGame) {
        ObsRun setup;
        setup.sources = {kPimaxMirror, kOpenXrMirror};

        const RunFiles files = RunObsWithoutGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectSettingsLogged(files, kPimaxSession);
        ExpectSettingsLogged(files, kOpenXrLayer);
        ExpectNoGameEyeLogged(files, kPimaxSession);
        ExpectNoGameEyeLogged(files, kOpenXrLayer);
        ExpectNoTrace(files);
    }

    TEST_F(LocalFilesTest, ShouldKeepOnlyNewestCrashDumps) {
        SeedOlderCrashDumps(12);

        ObsRun setup;
        setup.sources = {kPimaxMirror, kOpenXrMirror};

        const RunFiles files = RunObsWithoutGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectNewestCrashDumpsKept(files, 12);
        ExpectOtherCrashDumpsStay(files);
    }

    TEST_F(LocalFilesTest, ShouldWriteLogTraceAndNotes_WithPimaxGame_WhenDebugIsOn) {
        SeedOlderTraces(12);

        ObsRun setup;
        setup.sources = {kPimaxMirror, kGMeterOverlay};
        setup.holdUntilLogged = kTraceLogged;
        setup.holdMs = 14000;  // long enough for the first 10 s of stats to be written
        setup.recordTo = RecordingsFolder();

        const RunFiles files = RunObsWithPimaxGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectSettingsLogged(files, kPimaxSession);
        ExpectGameEyeLogged(files, kPimaxSession);
        ExpectOneNewTrace(files);
        ExpectTraceHasRows(files, L"_pimax.csv");
        ExpectTraceHasSettings(files);
        ExpectTraceHasGameEye(files);
        ExpectStatsOnlyInTrace(files);
        ExpectNewestTracesKept(files, 12);
        ExpectOtherTraceFilesStay(files);
        ExpectOneRecordingWithNotes(files, kPimaxSession);
        ExpectGMeterLogged(files);
        ExpectTelemetryReaderLogged(files);
    }

    TEST_F(LocalFilesTest, ShouldLogOnlyVersions_WithPimaxGame_WhenDebugIsOff) {
        ObsRun setup;
        setup.sources = {kPimaxMirror, kGMeterOverlay};
        setup.debug = false;
        setup.holdMs = 12000;  // with Debug on, the first stats would be written after 10 s
        setup.recordTo = RecordingsFolder();

        const RunFiles files = RunObsWithPimaxGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectOnlyVersionLogged(files, kVrMirror);
        ExpectOnlyVersionLogged(files, kOverlays);
        ExpectNoSettingsLogged(files);
        ExpectNoGameEyeLogged(files);
        ExpectNoTelemetryLogged(files);
        ExpectNoTrace(files);
        ExpectOneRecordingWithoutNotes(files);
    }

    TEST_F(FullTelemetryTest, ShouldWriteFullTelemetry_WhenDebugIsOn) {
        ObsRun setup;
        setup.sources = {kPimaxMirror, kGMeterOverlay};
        setup.holdUntilLogged = kFullTelemetryLogged;

        const RunFiles files = RunObsWithRace(setup);

        ASSERT_EQ(files.error, "");
        ExpectLmuConnected(files);
        ExpectOneNewFullTelemetry(files);
        ExpectFullTelemetryLogged(files);
        ExpectFullTelemetryHasEveryField(files);
        ExpectFullTelemetryHasColumnHeader(files);
        ExpectFullTelemetryHasRows(files);
        ExpectFullTelemetryStepsInOrder(files);
        ExpectFullTelemetryHasPlayersScoring(files);
    }

    TEST_F(FullTelemetryTest, ShouldKeepOnlyNewestFullTelemetry) {
        SeedOlderFullTelemetry(12);

        ObsRun setup;
        setup.sources = {kPimaxMirror};
        setup.holdUntilLogged = kFullTelemetryLogged;
        setup.holdMs = 1000;

        const RunFiles files = RunObsWithRace(setup);

        ASSERT_EQ(files.error, "");
        ExpectOneNewFullTelemetry(files);
        ExpectNewestFullTelemetryKept(files, 12);
        ExpectOtherFullTelemetryFilesStay(files);
    }

    TEST_F(FullTelemetryTest, ShouldWriteNoFullTelemetry_InMenus) {
        SeedOlderFullTelemetry(kKept);

        ObsRun setup;
        setup.sources = {kPimaxMirror};
        setup.holdUntilLogged = kLmuDisconnected;
        setup.holdUntilTimes = 2;  // the first connection gets one update, and the second gets none

        const RunFiles files = RunObsWithMenus(setup);

        ASSERT_EQ(files.error, "");
        ExpectLmuConnected(files);
        ExpectNoNewFullTelemetry(files);
        ExpectAllFullTelemetryKept(files, kKept);
    }

    TEST_F(FullTelemetryTest, ShouldWriteAndLogNoTelemetry_WhenDebugIsOff) {
        ObsRun setup;
        setup.sources = {kPimaxMirror, kGMeterOverlay};
        setup.debug = false;
        setup.holdMs = 12000;  // long enough for the reader to connect to LMU, which it doesn't log

        const RunFiles files = RunObsWithRace(setup);

        ASSERT_EQ(files.error, "");
        ExpectNoFullTelemetry(files);
        ExpectNoTelemetryLogged(files);
    }

    TEST_F(FullTelemetryTest, ShouldWriteNoFullTelemetry_WhenOnlyGMeterDebugIsOn) {
        ObsRun setup;
        setup.sources = {kPimaxMirror, kGMeterOverlay};
        setup.debugOff = {kPimaxMirror};
        setup.holdUntilLogged = kLmuConnected;

        const RunFiles files = RunObsWithRace(setup);

        ASSERT_EQ(files.error, "");
        ExpectLmuConnected(files);
        ExpectNoFullTelemetry(files);
    }

    TEST_F(CornerReferenceTest, ShouldSaveReference_AfterFirstLap) {
        SeedOtherReferences();

        ObsRun setup;
        setup.sources = {kCoachOverlay};
        setup.holdUntilLogged = kZonePassLine;
        setup.holdUntilTimes = kScriptZones;  // the last pass ends at the start of lap 2, which saves the
                                              // reference
        setup.holdUntilMs = 75000;
        setup.holdMs = 2000;

        const RunFiles files = RunObsWithLaps(setup);

        ASSERT_EQ(files.error, "");
        ExpectNewReferenceLogged(files);
        ExpectReferenceWritten(files);
        ExpectOtherReferencesStay(files);
    }

    TEST_F(LocalFilesTest, ShouldWriteLogsAndTrace_WithOpenXrGame_WhenDebugIsOn) {
        SeedOlderTraces(10);

        ObsRun setup;
        setup.sources = {kOpenXrMirror, kPerformanceOverlay};
        setup.openXrEye = kRightEye;
        setup.holdUntilLogged = kTraceLogged;

        const RunFiles files = RunObsWithOpenXrGame(setup, GameDraws::kScene);

        ASSERT_EQ(files.error, "");
        ExpectBothSourcesReadTheLayer(files);
        ExpectSettingsLogged(files, kOpenXrLayer);
        ExpectGameEyeLogged(files, kOpenXrLayer);
        ExpectEyeReadLogged(files, kRightEye);
        ExpectPerformanceOverlayLogged(files);
        ExpectOneNewTrace(files);
        ExpectTraceHasRows(files, L"_openxr.csv");
        ExpectTraceHasSettings(files);
        ExpectTraceHasGameEye(files);
        ExpectNewestTracesKept(files, 10);
        ExpectOtherTraceFilesStay(files);
        ExpectOneLayerLog(files);
        ExpectLayerLogStartsAtItsLoad(files);
        ExpectLayerLogHasVrMirror(files, kRightEye);
        ExpectLayerLogHasEveryBurstLine(files);
        ExpectLayerLogHasOverlay(files);
        ExpectGpuTimesKnown(files);
    }

    TEST_F(LocalFilesTest, ShouldLogOnlyVersions_WithOpenXrGame_WhenDebugIsOff) {
        ObsRun setup;
        setup.sources = {kOpenXrMirror, kPerformanceOverlay};
        setup.debug = false;
        setup.holdMs = 8000;  // long enough for both sources to read the layer

        const RunFiles files = RunObsWithOpenXrGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectBothSourcesReadTheLayer(files);
        ExpectOnlyVersionLogged(files, kVrMirror);
        ExpectOnlyVersionLogged(files, kOverlays);
        ExpectNoTrace(files);
        ExpectNoLayerLog(files);
    }

    TEST_F(LocalFilesTest, ShouldLogOnlyOverlay_WhenOnlyOverlayDebugIsOn) {
        ObsRun setup;
        setup.sources = {kOpenXrMirror, kPerformanceOverlay};
        setup.debugOff = {kOpenXrMirror};
        setup.holdMs = 8000;  // long enough for both sources to read the layer

        const RunFiles files = RunObsWithOpenXrGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectBothSourcesReadTheLayer(files);
        ExpectOnlyVersionLogged(files, kVrMirror);
        ExpectNoTrace(files);
        ExpectPerformanceOverlayLogged(files);
        ExpectOneLayerLog(files);
        ExpectLayerLogHasOverlay(files);
        ExpectGpuTimesUnknown(files);
    }

    TEST_F(LocalFilesTest, ShouldLogOnlyVrMirror_WhenOnlyVrMirrorDebugIsOn) {
        SeedOlderTraces(10);

        ObsRun setup;
        setup.sources = {kOpenXrMirror, kPerformanceOverlay};
        setup.debugOff = {kPerformanceOverlay};
        setup.holdUntilLogged = kTraceLogged;

        const RunFiles files = RunObsWithOpenXrGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectBothSourcesReadTheLayer(files);
        ExpectOnlyVersionLogged(files, kOverlays);
        ExpectSettingsLogged(files, kOpenXrLayer);
        ExpectGameEyeLogged(files, kOpenXrLayer);
        ExpectEyeReadLogged(files, kLeftEye);
        ExpectOneNewTrace(files);
        ExpectTraceHasRows(files, L"_openxr.csv");
        ExpectTraceHasSettings(files);
        ExpectTraceHasGameEye(files);
        ExpectNewestTracesKept(files, 10);
        ExpectOtherTraceFilesStay(files);
        ExpectOneLayerLog(files);
        ExpectLayerLogHasVrMirror(files, kLeftEye);
        ExpectLayerLogHasEveryBurstLine(files);
    }

    TEST_F(LayerLogTest, ShouldWriteNoLog_AfterHandshake_WhenDebugIsOff) {
        SeedOlderLayerLogs(12);

        const RunFiles files = RunGameWithLayer(Handshake::kRight);

        ASSERT_EQ(files.error, "");
        ExpectLayerLogsUntouched(files, 12);
        ExpectOtherLayerLogsStay(files);
    }

    TEST_F(LayerLogTest, ShouldWriteNoLog_WithoutHandshake_WhenDebugIsOff) {
        SeedOlderLayerLogs(12);

        const RunFiles files = RunGameWithLayer(Handshake::kNone);

        ASSERT_EQ(files.error, "");
        ExpectLayerLogsUntouched(files, 12);
        ExpectOtherLayerLogsStay(files);
    }

    TEST_F(LayerLogTest, ShouldLogRefusedHandshake_WhenDebugIsOff) {
        SeedOlderLayerLogs(12);

        const RunFiles files = RunGameWithLayer(Handshake::kOfAnotherLayer);

        ASSERT_EQ(files.error, "");
        ExpectLayerLogHasOnlyTheRefusal(files);
        ExpectNewestLayerLogsKept(files, 12);
        ExpectOtherLayerLogsStay(files);
    }

    TEST_F(LayerLogTest, ShouldNumberNewLog_WhenOlderLogHasSameSecond) {
        SeedLayerLogsOfNextSeconds(8);  // longer than the fake game takes to start

        const RunFiles files = RunGameWithLayer(Handshake::kOfAnotherLayer);

        ASSERT_EQ(files.error, "");
        ExpectNewLayerLogHasNumberTwo(files);
        ExpectLayerLogHasOnlyTheRefusal(files);
        ExpectLogsOfNextSecondsUntouched(files);
    }

    TEST_F(LayerLogTest, ShouldWriteOneLogForEachProgram_WhenTwoStartAtOnce) {
        const RunFiles files = RunTwoGamesWithLayerAtOnce(Handshake::kOfAnotherLayer);

        ASSERT_EQ(files.error, "");
        ExpectOneRefusalInEachLayerLog(files, 2);
    }

}
