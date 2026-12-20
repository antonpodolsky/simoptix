// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The auto sync test: VR Mirror's auto sync in the real, built OBS plugin, on a real recording of LMU's
// menus. Needs OBS installed, a sound output device and the menu cut (auto_sync_menu_cut.h), OBS and LMU
// closed, and no other sound playing. The menus' sound is heard.
//
// Usage: auto_sync_e2e.exe [GoogleTest's options], from anywhere. Each test works in its own folder,
// src\vr_mirror\e2e\out\auto_sync\<test>\.
#include "auto_sync_expect.h"
#include "auto_sync_fixture.h"

namespace {

    TEST_F(AutoSyncTest, ShouldCorrectSoundLag) {
        MenuRun inStep;
        inStep.folder = "sound_0";
        inStep.soundLagMs = 0;
        inStep.userOffsetMs = -120;

        MenuRun late;
        late.folder = "sound_60";
        late.soundLagMs = 60;

        const MenuRunResult inStepResult = PlayMenus(inStep);
        const MenuRunResult lateResult = PlayMenus(late);

        ASSERT_EQ(inStepResult.error, "");
        ASSERT_EQ(lateResult.error, "");
        ExpectSoundFound(inStepResult);
        ExpectSoundFound(lateResult);
        ExpectLagMovedAsPutIn(inStepResult, lateResult);
        ExpectSyncOffsetSaved(inStepResult);
        ExpectSyncOffsetSaved(lateResult);
        ExpectUserSyncOffsetKept(inStepResult);
        ExpectUserSyncOffsetKept(lateResult);
    }

    TEST_F(AutoSyncTest, ShouldCorrectSoundLagAgain_AfterGameRestart) {
        MenuRun run;
        run.folder = "sound_60_again";
        run.soundLagMs = 60;
        run.gameRestarts = true;

        const MenuRunResult result = PlayMenus(run);

        ASSERT_EQ(result.error, "");
        ExpectSoundFound(result);
        ExpectSameLagAfterRestart(result);
        ExpectSyncOffsetSaved(result);
        ExpectUserSyncOffsetKept(result);
    }

}
