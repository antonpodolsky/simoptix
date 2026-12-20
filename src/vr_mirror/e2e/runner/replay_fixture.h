// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The fixture of the e2e tests on replays: a scenario's fixture whose parameter is the replay's name. Knows
// nothing about limits (replay_test.cpp).
#pragma once

#include <gtest/gtest.h>

#include <string>

#include "scenario_fixture.h"

class ReplayTest : public ScenarioTest, public testing::WithParamInterface<std::string> {
protected:
    void SetUp() override;
};
