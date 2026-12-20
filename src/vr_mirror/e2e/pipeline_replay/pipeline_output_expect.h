// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The expectations of the Pipeline output test: each one checks one way in which the pipeline's output can
// differ from golden_expected.txt. Knows nothing about running the pipeline.
#pragma once

#include "pipeline_output_fixture.h"

void ExpectNoRunChanged(const PipelineOutput& expected, const PipelineOutput& output);
// A run that golden_expected.txt doesn't have.
void ExpectNoRunAdded(const PipelineOutput& expected, const PipelineOutput& output);
// A run that only golden_expected.txt has.
void ExpectNoRunGone(const PipelineOutput& expected, const PipelineOutput& output);
