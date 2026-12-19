// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The Pipeline output test: each run of the golden file (golden.h) against golden_expected.txt, beside this
// file. golden_expected.txt is the output as GitHub's runners build it. Another compiler rounds some values
// in the last bits differently, so a build elsewhere can differ from it with nothing changed. A change that
// is meant takes the golden_expected.txt that the failed Pipeline output check uploads, and commits it with
// the change.
//
// Usage: pipeline_output.exe [GoogleTest's options], from anywhere.
#include "pipeline_output_expect.h"
#include "pipeline_output_fixture.h"

namespace {

    TEST_F(PipelineOutputTest, EveryRunHasTheExpectedOutput) {
        const PipelineOutput expected = ReadExpectedOutput();
        const PipelineOutput output = RunPipeline();

        ASSERT_EQ(expected.error, "");
        ASSERT_EQ(output.error, "");
        ExpectNoRunChanged(expected, output);
        ExpectNoRunAdded(expected, output);
        ExpectNoRunGone(expected, output);
    }

}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);

    return RUN_ALL_TESTS();
}
