// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The coach scripts test: the Coach Overlay's verdicts, zone passes and voice lines for the fake LMU's
// corner scripts, from the corner analysis alone. Needs neither OBS nor LMU.
//
// Usage: coach_scripts.exe [GoogleTest's options], from anywhere.
#include "coach_expect.h"
#include "coach_scripts_fixture.h"

namespace {

    TEST_F(CoachScriptsTest, ShouldHaveExpectedVerdict_ForEachScript) {
        ExpectRowForEachScript();
    }

    TEST_F(CoachScriptsTest, ShouldLogVerdict_OfEachCorner) {
        const CoachLog log = RunScripts();

        ExpectOneLineForEachCorner(log);
        ExpectVerdictOfEachCorner(log);
    }

    TEST_F(CoachScriptsTest, ShouldLogOneCorner_WhenCarTurnsTwice) {
        const CoachLog log = RunScripts();

        ExpectLongCornersInOneLine(log);
    }

    TEST_F(CoachScriptsTest, ShouldCompareEachZonePass_AfterFirstLap) {
        const CoachLog log = RunScripts();

        ExpectEachZonePassedOnceALap(log);
        ExpectOnlyFirstLapNotCompared(log);
    }

    TEST_F(CoachScriptsTest, ShouldLogLostTime_WhenSlowestSpeedIsLower) {
        const CoachLog log = RunScripts();

        ExpectSlowerPassWithLowerSpeed(log, kSlowerPass);
    }

    TEST_F(CoachScriptsTest, ShouldMakeFasterPassTheBest) {
        const CoachLog log = RunScripts();

        ExpectFasterPassIsTheBest(log, kFasterPass);
    }

    TEST_F(CoachScriptsTest, ShouldSpeakOnlySlowerPass) {
        const CoachLog log = RunScripts();

        ExpectOnlyPassSpoken(log, kSlowerPass);
    }

    TEST_F(CoachScriptsTest, ShouldNotLogOrSpeakPass_WhenItEndsWhileHidden) {
        const CoachLog log = RunScriptsHiddenAtEndOf(kSlowerPass);

        ExpectOnlyPassNotLogged(log, kSlowerPass);
        ExpectNothingSpoken(log);
    }

}
