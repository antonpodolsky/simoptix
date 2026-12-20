// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "speech_fixture.h"

#include <chrono>
#include <cstdio>
#include <system_error>
#include <thread>

#include "overlays/e2e/speech_model.h"
#include "shared/e2e/test_files.h"
#include "speech_process.h"

namespace {

    constexpr double kDownloadS = 1500;  // 366 MB on a slow connection
    constexpr double kSpeakingS = 0.5;

    void SleepS(double seconds) {
        std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
    }

    // The program downloads the model from its own address into the tests' copy.
    bool DownloadModelCopy(std::string* error) {
        printf("downloading the voice model (366 MB) into %ls (once)\n", SpeechModelCopy().c_str());
        SpeechProcess program;

        if (!program.Launch({SpeechModelCopy(), L"", ""}, error)) {
            return false;
        }

        if (!program.reports.Wait(kReady, 0, kDownloadS)) {
            *error = "the voice model was not downloaded. " + TextOf(program.reports.From(0));
            return false;
        }

        return true;
    }

}

void SpeechTest::SetUp() {
    ASSERT_FALSE(RepoFolder().empty()) << "Windows did not return this program's path";

    std::vector<DWORD> programs;
    std::string error;
    ASSERT_TRUE(RunningSpeechPrograms(&programs, &error)) << error;

    ASSERT_TRUE(programs.empty()) << "a speech program runs: close OBS first, which can run one";
    ASSERT_TRUE(MakeEmptyFolder(OutFolder(), &error)) << error;
    ASSERT_TRUE(HasSpeechModelCopy() || DownloadModelCopy(&error)) << error;
}

void SpeechTest::TearDown() {
    std::error_code ec;
    fs::remove_all(OutFolder(), ec);  // the next test empties it again if a file stays
}

fs::path SpeechTest::OutFolder() {
    return RepoFolder() / "src" / "overlays" / "e2e" / "out" / "speech";
}

SpeechRun SpeechProgramTest::RunSpeechProgram(const SpeechSetup& setup) const {
    SpeechRun run;
    SpeechProcess program;

    if (!program.Launch({SpeechModelCopy(), L"", setup.sample}, &run.error)) {
        return run;
    }

    if (setup.waitForReady && !program.reports.Wait(kReady, 0, kReadyS)) {
        run.error = "the program was not ready. " + TextOf(program.reports.From(0));
        return run;
    }

    size_t beforeLast = 0;  // the reports before the last line

    for (const SpokenLine& line : setup.lines) {
        SleepS(line.afterS);
        beforeLast = program.reports.Count();
        run.lineTimes.push_back(SpeechClock());
        program.Say(line.text);
    }

    if (setup.closeWhileSpeaking) {
        SleepS(kSpeakingS);
    } else if (!program.reports.Wait(kSpoken, beforeLast, kReadyS + kLineS)) {
        run.error = "the program did not speak the last line. " + TextOf(program.reports.From(0));
        return run;
    }

    const double closedT = SpeechClock();
    program.CloseInput();

    if (!program.WaitForEnd(kEndWaitS, &run.exitCode)) {
        run.error = "the program did not end after its input closed";
        return run;
    }

    run.endS = SpeechClock() - closedT;
    run.reports = program.reports.From(0);
    const std::vector<SpeechReport> ready = ReportsThatStartWith(run.reports, kReady);
    run.readyT = ready.empty() ? 0 : ready[0].t;

    return run;
}
