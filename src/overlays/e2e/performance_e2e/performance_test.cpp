// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The performance overlay test: the Performance Overlay in the real, built Overlays plugin, with the OpenXR
// layer's own frame timing. Needs OBS installed, and OBS, LMU, and the VR games and apps that use OpenXR
// closed. The tests take about a minute (the first run longer: it copies OBS).
//
// Usage: performance_e2e.exe [GoogleTest's options], from anywhere. Each test works in its own folder,
// src\overlays\e2e\out\performance\<test>\.
#include "performance_expect.h"
#include "performance_fixture.h"

namespace {

    // If both games wrote their frame times, the overlay would show those of the game that wrote last. The
    // older one is the faster, so that is mostly its own. The overlay takes one reading a second, and the
    // newer one's quarter of a frame moves each reading to another point between its frames.
    TEST_F(PerformanceOverlayTest, ShouldShowOnlyNewerGame_WhenTwoGamesRun) {
        PerformanceGame older;
        older.refreshHz = 120;
        older.cpuMs = 3;
        older.drawsScene = true;

        PerformanceGame newer;
        newer.refreshHz = 45.25;
        newer.cpuMs = 13;
        newer.drawsScene = false;

        const OverlayRun run = RecordOverlayWithTwoGames(older, newer);

        ASSERT_EQ(run.error, "");
        ExpectGameShown(run, older);
        ExpectGameShown(run, newer);
        ExpectOlderGameNotBack(run);
        ExpectQuickChangeToNewerGame(run);
        ExpectOnlyNewerGameOnceShown(run);
        ExpectNewerGameShownUntilItsEnd(run);
    }

    TEST_F(PerformanceOverlayTest, ShouldShowNoNumbers_AfterGameCloses) {
        PerformanceGame game;
        game.refreshHz = 90;
        game.cpuMs = 5;
        game.drawsScene = true;

        const OverlayRun run = RecordOverlayWithOneGame(game);

        ASSERT_EQ(run.error, "");
        ExpectGameShown(run, game);
        ExpectNoNumbersAtEnd(run);
    }

}
