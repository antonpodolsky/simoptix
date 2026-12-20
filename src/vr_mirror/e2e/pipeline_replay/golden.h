// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The golden dump: every output of the pipeline over a fixed matrix of inputs, settings and host
// styles, each float written exactly (hex), so a refactor that must not change behaviour can be
// checked bit for bit (pipeline_replay --golden; src\vr_mirror\e2e\README.md, "Pipeline replay"), and the
// Pipeline output test can compare each run with the expected output (pipeline_output_test.cpp). Host styles:
// the window (each frame drawn at arrival, or held for the look-ahead delay) and OBS ticks (60 Hz, each
// tick's own moment with the newest due frame standing in as the image). Knows nothing about D3D.
#pragma once

#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "common/settings.h"
#include "replay_poses.h"

namespace pipeline_replay {

    struct GoldenRun {
        std::string label;
        const Input* input = nullptr;
        MirrorSettings settings;
        bool ticks = false;  // OBS ticks; else the window
        int stabilizeOff = -1,
            stabilizeOn = -1;  // ...where stabilization goes off and on again (with a reset)
    };

    // src\vr_mirror\e2e, above the bin folder of this program. Empty when Windows doesn't return the
    // program's path.
    std::filesystem::path E2eFolder();

    // The golden inputs: four replays from the folder `replays`, then two synthetic motions, in that order.
    // False, with the reason, if a replay can't be read.
    bool
    LoadInputs(const std::string& replays, std::vector<std::unique_ptr<Input>>* inputs, std::string* error);

    // The golden runs over `inputs` (LoadInputs), in the golden file's order.
    std::vector<GoldenRun> GoldenRuns(const std::vector<std::unique_ptr<Input>>& inputs);

    // Runs `run` and returns its outputs, a line each: the run's part of the golden file after its label.
    std::string GoldenOutput(const GoldenRun& run);

    // Runs `run` and appends its label line and its outputs to `out`.
    void RunGolden(const GoldenRun& run, FILE* out);

}
