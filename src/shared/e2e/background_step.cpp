// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/background_step.h"

#include <utility>

BackgroundStep::BackgroundStep(Step step) {
    thread_ = std::thread([this, step = std::move(step)] {
        // An exception that escapes a thread would end the test program, and its other tests with it.
        try {
            succeeded_ = step(&error_);
        } catch (...) {
            succeeded_ = false;
            error_ = "a step of the test stopped by an unexpected error";
        }
    });
}

BackgroundStep::~BackgroundStep() {
    if (thread_.joinable()) {
        thread_.join();
    }
}

bool BackgroundStep::Finish(std::string* error) {
    thread_.join();

    if (!succeeded_) {
        *error = error_;
    }

    return succeeded_;
}
