// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// A step of a test that runs on a thread of its own, beside the rest of the test: closing a game while OBS
// records, for example. Knows nothing about what the step does.
#pragma once

#include <functional>
#include <string>
#include <thread>

class BackgroundStep {
public:
    // Returns false, with the reason, if it failed.
    using Step = std::function<bool(std::string* error)>;

    explicit BackgroundStep(Step step);
    BackgroundStep(const BackgroundStep&) = delete;
    BackgroundStep& operator=(const BackgroundStep&) = delete;
    ~BackgroundStep();

    // Waits until the step has ended, and returns what it returned. Call it once.
    bool Finish(std::string* error);

private:
    bool succeeded_ = false;  // both written by the step's thread, and read after it has ended
    std::string error_;
    std::thread thread_;
};
