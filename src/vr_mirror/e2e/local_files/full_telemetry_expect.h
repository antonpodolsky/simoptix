// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's expectations of the full telemetry, the file that VR Mirror's Debug asks for while
// LMU runs. Knows nothing about starting OBS or the fake LMU.
#pragma once

#include "local_files_run.h"

// By the telemetry reader, in OBS's log.
void ExpectLmuConnected(const RunFiles& files);
void ExpectNoFullTelemetry(const RunFiles& files);
// After a run that must write no file beside `seeded` older ones.
void ExpectNoNewFullTelemetry(const RunFiles& files);
void ExpectAllFullTelemetryKept(const RunFiles& files, int seeded);
void ExpectOneNewFullTelemetry(const RunFiles& files);
// The new file's path, and its end.
void ExpectFullTelemetryLogged(const RunFiles& files);
// OBS's log mentions no field of LMU's that the file leaves out.
void ExpectFullTelemetryHasEveryField(const RunFiles& files);
void ExpectFullTelemetryHasColumnHeader(const RunFiles& files);
// Each with a value for each column.
void ExpectFullTelemetryHasRows(const RunFiles& files);
void ExpectFullTelemetryStepsInOrder(const RunFiles& files);
void ExpectFullTelemetryHasPlayersScoring(const RunFiles& files);
// After a run that wrote one file beside `seeded` older ones.
void ExpectNewestFullTelemetryKept(const RunFiles& files, int seeded);
void ExpectOtherFullTelemetryFilesStay(const RunFiles& files);
