// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the speech test's client: which programs the client must run, and what it must log.
// `step`: the step's place in the run, from 1. Knows nothing about how the steps were taken.
#pragma once

#include <cstddef>

#include "speech_client_fixture.h"

// One speech program ran after each step.
void ExpectOneProgram(const ClientRun& run);
void ExpectSameProgram(const ClientRun& run, size_t step, size_t other);
void ExpectOtherProgram(const ClientRun& run, size_t step, size_t other);

void ExpectLineRefused(const ClientRun& run, size_t step);
void ExpectNoSampleLogged(const ClientRun& run);
// The samples before it are cut off, or never start.
void ExpectOneSampleSpoken(const ClientRun& run);
void ExpectNoFailure(const ClientRun& run);

// OBS's graphics thread makes the calls.
void ExpectNoCallWaits(const ClientRun& run);
void ExpectProgramEndedWithClient(const ClientRun& run);
