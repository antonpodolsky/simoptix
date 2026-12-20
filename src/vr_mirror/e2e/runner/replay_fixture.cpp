// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "replay_fixture.h"

#include "replays.h"

void ReplayTest::SetUp() {
    ASSERT_NO_FATAL_FAILURE(ScenarioTest::SetUp());

    ASSERT_TRUE(fs::exists(ReplayScenario(GetParam()).fake.at("thumbs")))
        << "no real thumbnails (src\\vr_mirror\\recording_analysis\\export_thumbs.py)";
}
