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
    constexpr double kEndS = 10;         // longer than a test allows (speech_expect.cpp)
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

const std::vector<std::string> kVoiceLines = {
    "Three tenths on entry. Braked twelve metres early. Brake harder and shorter.",
    "One tenth on exit. Full throttle sooner.",
    "One point four seconds on entry. Slowest speed six kilometres an hour lower. Turn in earlier, carry "
    "more "
    "speed.",
    "Five tenths on exit. Full throttle eighteen metres later. Rotate the car, then full throttle.",
    "Two tenths on entry. Less lock: the front is scrubbing.",
    "One second on entry. Braked twenty five metres early. Brake off before the slowest point.",
    "Seven tenths on exit. Slowest speed four kilometres an hour lower. Less lock before the throttle.",
    "Four tenths on entry. Turn in slower, with less lock.",
    "Two point three seconds on entry. Braked forty metres early. Release the brake more slowly.",
    "Six tenths on exit. Full throttle eight metres later. Less throttle, later.",
};

fs::path SpeechTest::OutFolder() {
    return RepoFolder() / "overlays" / "e2e" / "out" / "speech";
}

void SpeechTest::SetUp() {
    ASSERT_FALSE(RepoFolder().empty()) << "Windows did not return this program's path";
    ASSERT_TRUE(RunningSpeechPrograms().empty())
        << "a speech program runs: close OBS first, because its Coach Overlay can run one";

    std::string error;
    ASSERT_TRUE(MakeEmptyFolder(OutFolder(), &error)) << error;
    ASSERT_TRUE(HasSpeechModelCopy() || DownloadModelCopy(&error)) << error;
}

void SpeechTest::TearDown() {
    std::error_code ec;
    fs::remove_all(OutFolder(), ec);  // the next test empties it again if a file stays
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

    if (!program.WaitForEnd(kEndS, &run.exitCode)) {
        run.error = "the program did not end after its input closed";
        return run;
    }

    run.endS = SpeechClock() - closedT;
    run.reports = program.reports.From(0);
    const std::vector<SpeechReport> ready = ReportsThatStartWith(run.reports, kReady);
    run.readyT = ready.empty() ? 0 : ready[0].t;

    return run;
}
