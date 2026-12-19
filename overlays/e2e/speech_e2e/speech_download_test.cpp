// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The speech test's downloads: which files of the voice model the speech program downloads, and which it
// refuses. speech_test.cpp says how to run it.
#include <gmock/gmock.h>

#include "speech_download_fixture.h"

namespace {

    using testing::ElementsAre;
    using testing::HasSubstr;
    using testing::IsEmpty;
    using testing::SizeIs;

    TEST_F(SpeechDownloadTest, ShouldDownloadWholeModel_IntoEmptyFolder) {
        DownloadSetup setup;
        setup.emptyFolder = true;

        const DownloadRun run = RunDownload(setup);

        ASSERT_EQ(run.error, "");
        EXPECT_TRUE(run.ready) << TextOf(run.reports);
        EXPECT_THAT(run.downloaded, SizeIs(5));
        EXPECT_THAT(ReportsThatStartWith(run.reports, kHalfDownloaded), SizeIs(1)) << TextOf(run.reports);
    }

    TEST_F(SpeechDownloadTest, ShouldDownloadOnlyChangedFiles) {
        DownloadSetup setup;
        setup.changedFiles = {"tokens.txt", "voices.bin"};

        const DownloadRun run = RunDownload(setup);

        ASSERT_EQ(run.error, "");
        EXPECT_TRUE(run.ready) << TextOf(run.reports);
        EXPECT_THAT(run.downloaded, ElementsAre("tokens.txt", "voices.bin"));
    }

    TEST_F(SpeechDownloadTest, ShouldNeedNoServer_WhenModelIsThere) {
        DownloadSetup setup;
        setup.serverAnswers = false;

        const DownloadRun run = RunDownload(setup);

        ASSERT_EQ(run.error, "");
        EXPECT_TRUE(run.ready) << TextOf(run.reports);
    }

    TEST_F(SpeechDownloadTest, ShouldRefuseFile_WhenServerChangedIt) {
        DownloadSetup setup;
        setup.changedFiles = {"tokens.txt"};
        setup.damagedByServer = "tokens.txt";

        const DownloadRun run = RunDownload(setup);

        ASSERT_EQ(run.error, "");
        EXPECT_FALSE(run.ready) << TextOf(run.reports);
        EXPECT_EQ(run.exitCode, 1u);
        EXPECT_THAT(TextOf(run.reports), HasSubstr(kRefusedFile));
        EXPECT_THAT(run.partFiles, IsEmpty());
    }

    TEST_F(SpeechDownloadTest, ShouldEndWithError_WhenNoServerAnswers) {
        DownloadSetup setup;
        setup.emptyFolder = true;
        setup.serverAnswers = false;

        const DownloadRun run = RunDownload(setup);

        ASSERT_EQ(run.error, "");
        EXPECT_FALSE(run.ready) << TextOf(run.reports);
        EXPECT_EQ(run.exitCode, 1u);
        EXPECT_THAT(ReportsThatStartWith(run.reports, kError), SizeIs(1)) << TextOf(run.reports);
    }

}
