// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The local files test's expectations of the corner reference, the file of the best passes of each car and
// track that the telemetry reader saves for the Coach Overlay. Knows nothing about starting OBS or the fake
// LMU.
#pragma once

#include "local_files_run.h"

// The reader found no file for the fake LMU's car and track, and logged that it starts a new reference.
void ExpectNewReferenceLogged(const RunFiles& files);
void ExpectReferenceWritten(const RunFiles& files);
// The reference of another car and track, and a file with a name of another form.
void ExpectOtherReferencesStay(const RunFiles& files);
