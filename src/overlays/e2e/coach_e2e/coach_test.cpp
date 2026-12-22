// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The coach test: what the Coach Overlay logs and speaks for the fake LMU's corner scripts, in the built
// Overlays plugin in OBS, and the corner reference that the telemetry reader saves. OBS and LMU must be
// closed. Needs the voice model, which the speech test downloads. The speakers play one voice line.
// voice_sample_test.cpp has the program's other test.
//
// Usage: coach_e2e.exe [GoogleTest's options], from anywhere. It works in src\overlays\e2e\out\coach\.
#include "coach_expect.h"
#include "coach_fixture.h"
#include "shared/e2e/obs_names.h"

namespace {

    TEST_F(CoachOverlayTest, ShouldLogAndSpeakCoaching_WithCornerScripts) {
        ObsRun setup;
        setup.sources = {kCoachOverlay};
        setup.coachVoice = "af_heart";

        const CoachFiles files = RunObsWithCornerScripts(setup);

        ASSERT_EQ(files.error, "");
        ExpectOneLineForEachCorner(files.log);
        ExpectVerdictOfEachCorner(files.log);
        ExpectLongCornersInOneLine(files.log);
        ExpectEachZonePassedOnceALap(files.log);
        ExpectOnlyFirstLapNotCompared(files.log);
        ExpectSlowerPassWithLowerSpeed(files.log, kSlowerPass);
        ExpectFasterPassIsTheBest(files.log, kFasterPass);
        ExpectOnlyPassSpoken(files.log, kSlowerPass);
        ExpectSpeechReady(files.obsLog);
        ExpectVoiceLineSpokenToItsEnd(files.obsLog);
        ExpectNoSpeechFailure(files.obsLog);
        ExpectReferenceHasBestPasses(files.referenceHasBest);
    }

}
