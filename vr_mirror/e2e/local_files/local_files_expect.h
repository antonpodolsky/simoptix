// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the local files test: each one checks one thing that a run must have left in its
// %LOCALAPPDATA%, beside its recording or in OBS's log. Knows nothing about starting OBS or the fake games.
#pragma once

#include "local_files_run.h"

// OBS's log.
void ExpectSettingsLogged(const RunFiles& files, const char* frameSource);
void ExpectGameEyeLogged(const RunFiles& files, const char* frameSource);
void ExpectNoGameEyeLogged(const RunFiles& files, const char* frameSource);
// Neither frame source's.
void ExpectNoSettingsLogged(const RunFiles& files);
void ExpectNoGameEyeLogged(const RunFiles& files);
// `eye`: 0 left, 1 right.
void ExpectEyeReadLogged(const RunFiles& files, int eye);
void ExpectGMeterLogged(const RunFiles& files);
void ExpectPerformanceOverlayLogged(const RunFiles& files);
// The reader's start and its first pass, in which it waits for a game because none runs.
void ExpectTelemetryReaderLogged(const RunFiles& files);
void ExpectNoTelemetryLogged(const RunFiles& files);
// `plugin`: the tag of its lines (kVrMirror, kOverlays).
void ExpectOnlyVersionLogged(const RunFiles& files, const char* plugin);

// The frame traces.
void ExpectNoTrace(const RunFiles& files);
void ExpectOneNewTrace(const RunFiles& files);
// Rows in the trace's _ticks file, after the column header, and in its frame source's own file
// (`sourceEnding`: "_pimax.csv" or "_openxr.csv").
void ExpectTraceHasRows(const RunFiles& files, const wchar_t* sourceEnding);
void ExpectTraceHasSettings(const RunFiles& files);
void ExpectTraceHasGameEye(const RunFiles& files);
void ExpectStatsOnlyInTrace(const RunFiles& files);
// After a run that made one trace beside `seeded` older ones. A trace's two files go together.
void ExpectNewestTracesKept(const RunFiles& files, int seeded);
void ExpectOtherTraceFilesStay(const RunFiles& files);

// The full telemetry, the file that VR Mirror's Debug asks for while LMU runs.
void ExpectLmuConnected(const RunFiles& files);
void ExpectNoFullTelemetry(const RunFiles& files);
void ExpectOneNewFullTelemetry(const RunFiles& files);
// The new file's path, its end, and no field of LMU's that the file leaves out.
void ExpectFullTelemetryLogged(const RunFiles& files);
// Rows after the column header, each with a value for each column.
void ExpectFullTelemetryHasRows(const RunFiles& files);
void ExpectFullTelemetryStepsInOrder(const RunFiles& files);
void ExpectFullTelemetryHasPlayersScoring(const RunFiles& files);
// After a run that wrote one file beside `seeded` older ones.
void ExpectNewestFullTelemetryKept(const RunFiles& files, int seeded);
void ExpectOtherFullTelemetryFilesStay(const RunFiles& files);

// The recording.
void ExpectOneRecordingWithNotes(const RunFiles& files, const char* frameSource);
void ExpectOneRecordingWithoutNotes(const RunFiles& files);

// The crash dumps. Loading the plugins leaves room for the 2 that a crash can add.
void ExpectNewestCrashDumpsKept(const RunFiles& files, int seeded);
void ExpectOtherCrashDumpsStay(const RunFiles& files);

// The layer, from the fake OpenXR game's log: it shows the reads also when nobody logs them.
void ExpectBothSourcesReadTheLayer(const RunFiles& files);

// The layer's log.
void ExpectNoLayerLog(const RunFiles& files);
void ExpectOneLayerLog(const RunFiles& files);
// Only where both readers have Debug on: the layer discards its lines while only readers with Debug off
// are connected, and the order in which the readers connect varies.
void ExpectLayerLogStartsAtItsLoad(const RunFiles& files);
void ExpectLayerLogHasVrMirror(const RunFiles& files, int eye);
void ExpectLayerLogHasOverlay(const RunFiles& files);
// The lines that the fake game's burst threads logged at once (kBurstLines).
void ExpectLayerLogHasEveryBurstLine(const RunFiles& files);
void ExpectLayerLogsUntouched(const RunFiles& files, int seeded);
void ExpectLayerLogHasOnlyTheRefusal(const RunFiles& files);
void ExpectNewestLayerLogsKept(const RunFiles& files, int seeded);
void ExpectOtherLayerLogsStay(const RunFiles& files);
// The new log has the time of an older log, and the number 2 after it.
void ExpectLayerLogHasNumberTwo(const RunFiles& files);
void ExpectOlderLayerLogsUnchanged(const RunFiles& files, int seeded);
