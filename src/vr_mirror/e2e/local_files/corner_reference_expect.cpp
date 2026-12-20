// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "corner_reference_expect.h"

#include <gtest/gtest.h>

#include "local_files_folder.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"

namespace {

    // The fake LMU's car and track, as the reader logs them and its file's name has them.
    std::string CarAtTrack() {
        return std::string(kScriptCar) + " at " + kScriptTrack;
    }

}

void ExpectNewReferenceLogged(const RunFiles& files) {
    EXPECT_TRUE(Contains(files.obsLog, "telemetry: corner reference for " + CarAtTrack() + ": new"))
        << "OBS's log has no line of a new corner reference for " << CarAtTrack();
}

void ExpectReferenceWritten(const RunFiles& files) {
    const fs::path file = files.references / ("corner_reference_" + CarAtTrack() + ".bin");
    std::error_code ec;
    const uintmax_t bytes = fs::file_size(file, ec);

    ASSERT_FALSE(ec) << file.filename().string() << ": " << ec.message();
    EXPECT_GT(bytes, 0u) << file.filename().string() << " is empty";
}

void ExpectOtherReferencesStay(const RunFiles& files) {
    EXPECT_EQ(MissingFiles(files.references, kOtherReferenceFiles), "")
        << "other files in references, deleted";
}
