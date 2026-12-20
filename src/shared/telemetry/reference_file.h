// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// ReferenceFile: the corner reference of one car on one track (analyses\corner_reference.h, Track) in a
// file of its own, %LOCALAPPDATA%\simoptix\references\corner_reference_<car> at <track>.bin
// (src\shared\local_files.h). The file holds the struct's bytes after a header with a mark, a version and the
// struct's size. A file from a build with a different struct is not read: the reference starts again, and
// the next save replaces the file.
//
// The reader's thread only. Knows nothing about the analyses' rules.
#pragma once

#include "shared/telemetry/analyses/corner_reference.h"

// Reads the reference of `car` on `track` into `out`. With no file that this build can read, `out` is an
// empty reference with these names, and the result is false.
bool LoadReference(const char* car, const char* track, CornerReference::Track* out);

// Writes `reference` into the file of its car and track, by a new file that replaces the old one. False if
// the file couldn't be written.
bool SaveReference(const CornerReference::Track& reference);
