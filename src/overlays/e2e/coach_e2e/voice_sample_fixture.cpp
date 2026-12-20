// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "voice_sample_fixture.h"

#include "overlays/e2e/speech_model.h"
#include "shared/e2e/obs_names.h"
#include "shared/e2e/obs_test_setup.h"
#include "shared/e2e/test_files.h"

void VoiceSampleTest::SetUp() {
    dir_ = RepoFolder() / "src" / "overlays" / "e2e" / "out" / "voice_sample";
    appData_ = dir_ / "appdata";

    std::string error;
    ASSERT_TRUE(SetUpObsTest(dir_, dir_, {}, &obs_, &error)) << error;
    ASSERT_TRUE(LinkSpeechModel(appData_, &error)) << error;
}

VoiceSampleRun VoiceSampleTest::RunObsWithVoiceSelections() const {
    ObsRun setup;
    setup.sources = {kCoachOverlay};
    setup.coachVoice = "af_heart";
    setup.script = RepoFolder() / "src" / "overlays" / "e2e" / "coach_e2e" / "select_voices.lua";
    setup.holdUntilLogged = std::string(kStepLine) + kLastStep;
    setup.holdUntilMs = 120000;
    setup.holdMs = 500;
    setup.localAppData = appData_;
    setup.logFolder = dir_;

    VoiceSampleRun run;

    if (RunObs(obs_, setup, &run.obsLog, &run.error)) {
        run.steps = ReadVoiceSampleLog(run.obsLog);
    }

    return run;
}
