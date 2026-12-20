// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "pipeline_output_expect.h"

namespace {

    // The digest of the run `label`, or null when `output` doesn't have it.
    const std::string* DigestOf(const PipelineOutput& output, const std::string& label) {
        for (const PipelineOutput::Run& run : output.runs) {
            if (run.label == label) {
                return &run.digest;
            }
        }

        return nullptr;
    }

    // The labels of the runs of `output` that `other` doesn't have, a line each.
    std::string RunsOnlyIn(const PipelineOutput& output, const PipelineOutput& other) {
        std::string labels;

        for (const PipelineOutput::Run& run : output.runs) {
            labels += DigestOf(other, run.label) ? "" : "\n  " + run.label;
        }

        return labels;
    }

}

void ExpectNoRunChanged(const PipelineOutput& expected, const PipelineOutput& output) {
    std::string changed;

    for (const PipelineOutput::Run& run : output.runs) {
        const std::string* const digest = DigestOf(expected, run.label);
        changed += digest && *digest != run.digest ? "\n  " + run.label : "";
    }

    EXPECT_EQ(changed, "") << "the outputs of these runs changed";
}

void ExpectNoRunAdded(const PipelineOutput& expected, const PipelineOutput& output) {
    EXPECT_EQ(RunsOnlyIn(output, expected), "") << "new runs, not in golden_expected.txt";
}

void ExpectNoRunGone(const PipelineOutput& expected, const PipelineOutput& output) {
    EXPECT_EQ(RunsOnlyIn(expected, output), "") << "these runs of golden_expected.txt are gone";
}
