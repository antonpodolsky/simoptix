// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "auto_sync_expect.h"

#include <cmath>

namespace {

    // The two runs' lags against the lags put in, and the second measuring's against the first: only auto
    // sync's measuring is left in them, which times each highlight to the frame.
    constexpr double kMovedToleranceS = 0.01;

    constexpr double kSavedToleranceS = 0.0015;  // the log rounds the delay and the correction to whole ms

    // The plugin's key in each source's private settings.
    constexpr const char* kShiftKey = "simoptix_vr_mirror_sync_shift_ns";

}

void ExpectSoundFound(const MenuRunResult& result) {
    EXPECT_FALSE(result.first.line.empty()) << result.run.folder << ": auto sync was not done in time";
    EXPECT_TRUE(result.first.hasSound) << result.run.folder << ": auto sync did not find the game's sound";
}

void ExpectSyncOffsetSaved(const MenuRunResult& result) {
    SCOPED_TRACE(result.run.folder);
    long long delayMs = 0, syncNs = 0;
    ASSERT_TRUE(result.last.hasSound) << "auto sync did not find the game's sound";
    ASSERT_TRUE(ReadDelay(result.log, &delayMs)) << "OBS's log has no delay";

    ASSERT_TRUE(ReadNumber(result.desktopAudio, "sync", &syncNs))
        << "the saved Desktop Audio has no sync offset";

    const double delayS = static_cast<double>(delayMs) / 1000;

    EXPECT_NEAR(static_cast<double>(syncNs) / 1e9, delayS + result.last.correctionS, kSavedToleranceS)
        << "Desktop Audio's saved sync offset (s) is not the delay plus auto sync's correction";
}

void ExpectUserSyncOffsetKept(const MenuRunResult& result) {
    SCOPED_TRACE(result.run.folder);
    long long syncNs = 0, shiftNs = 0;

    ASSERT_TRUE(ReadNumber(result.desktopAudio, "sync", &syncNs))
        << "the saved Desktop Audio has no sync offset";

    ASSERT_TRUE(ReadNumber(result.desktopAudio, kShiftKey, &shiftNs))
        << "the saved Desktop Audio has no plugin's shift";

    EXPECT_EQ(syncNs - shiftNs, result.run.userOffsetMs * 1000000)
        << "Desktop Audio's user sync offset (the saved sync offset minus the plugin's shift), in ns, "
           "is not the one it started with";
}

void ExpectSameLagAfterRestart(const MenuRunResult& result) {
    SCOPED_TRACE(result.run.folder);

    EXPECT_NE(
        result.log.find("auto sync: measuring again (the game's frames started again changed)"),
        std::string::npos
    ) << "auto sync did not measure again once the game's frames started again";

    ASSERT_TRUE(result.last.hasSound) << "auto sync did not find the game's sound again";

    EXPECT_NEAR(result.last.soundLag, result.first.soundLag, kMovedToleranceS)
        << "the sound's lag measured again is not the one measured first (s)";
}

void ExpectLagMovedAsPutIn(const MenuRunResult& from, const MenuRunResult& to) {
    ASSERT_TRUE(from.first.hasSound && to.first.hasSound)
        << "auto sync did not find the game's sound in both runs";

    const double moved = to.first.soundLag - from.first.soundLag;
    const double putIn = (to.run.soundLagMs - from.run.soundLagMs) / 1000;
    testing::Test::RecordProperty("the sound's lag moved, ms", moved * 1000);

    EXPECT_NEAR(moved, putIn, kMovedToleranceS)
        << "the sound's lag did not move as much as the lags put in (s)";
}
