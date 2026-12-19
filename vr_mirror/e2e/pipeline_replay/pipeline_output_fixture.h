// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the Pipeline output test: runs the pipeline over the golden inputs, and writes the golden
// file (golden.h), the same as pipeline_replay --golden, into vr_mirror\e2e\out\pipeline_output\golden.txt.
// Knows nothing about which differences are meant.
#pragma once

#include <gtest/gtest.h>

#include <string>
#include <vector>

// The runs of a golden file, in its order, each with the SHA-256 of its outputs.
struct PipelineOutput {
    struct Run {
        std::string label, digest;
    };

    std::vector<Run> runs;
    std::string error;  // why there is no output, or empty
};

class PipelineOutputTest : public testing::Test {
protected:
    // After a failure it writes the golden_expected.txt of this output beside the golden file.
    void TearDown() override;

    PipelineOutput ReadExpectedOutput();
    PipelineOutput RunPipeline();

private:
    PipelineOutput output_;
};

// The labels of the runs that both have, with different outputs, a line each.
std::string ChangedRuns(const PipelineOutput& before, const PipelineOutput& after);
// The labels of the runs of `output` that `other` doesn't have, a line each.
std::string RunsOnlyIn(const PipelineOutput& output, const PipelineOutput& other);
