// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The OpenXR check: the OpenXR layer under a real loader, runtime and headset. It is skipped when there is no
// OpenXR loader, no runtime or no headset, or when the headset isn't ready (asleep, Pimax Play closed).
// openxr_check.cpp says how to run it.
#include <gmock/gmock.h>

#include "openxr_check_expect.h"
#include "openxr_check_fixture.h"
#include "openxr_check_options.h"

namespace {

    constexpr int kLeftEye = 0, kRightEye = 1;

    TEST_F(OpenXrCheckTest, LayerPublishesAndLogsTheGamesFrames) {
        const GameResult game = PlayFrames(CheckOptions().frames);

        ASSERT_THAT(game.errors, testing::IsEmpty());

        if (!game.notReady.empty()) {
            GTEST_SKIP() << game.notReady;
        }

        ASSERT_FALSE(game.log.empty()) << "the layer wrote no log of this run";
        ExpectRecordsAsSubmitted(game);
        ExpectImagesOfTheirFrames(game, kLeftEye);
        ExpectImagesOfTheirFrames(game, kRightEye);
        ExpectClockMatchesRuntime(game);
        ExpectPerformanceKnown(game);
        ExpectSessionLogged(game);
        ExpectFrameLayoutLogged(game);
        ExpectFrameSourceLogged(game);
        ExpectNoErrorLogged(game);
    }

}
