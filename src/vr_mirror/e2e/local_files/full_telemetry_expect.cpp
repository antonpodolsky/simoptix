// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "full_telemetry_expect.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>

#include "local_files_folder.h"

namespace {

    std::vector<std::wstring> FullTelemetryFiles(const RunFiles& files) {
        return TimedFiles(files.traces, kFullTelemetryName, L".csv");
    }

    std::vector<std::wstring> NewFullTelemetryFiles(const RunFiles& files) {
        return NotSeeded(FullTelemetryFiles(files), kFullTelemetryName);
    }

    // The values of one line of the full telemetry. A comma always separates two values here: the fake LMU
    // writes no text with a comma.
    std::vector<std::string> Values(const std::string& line) {
        std::vector<std::string> values;
        size_t start = 0;

        for (size_t comma = line.find(','); comma != std::string::npos; comma = line.find(',', start)) {
            values.push_back(line.substr(start, comma - start));
            start = comma + 1;
        }

        values.push_back(line.substr(start));

        return values;
    }

    // The values of each line of the new full telemetry file, the column header first. None without a new
    // file.
    std::vector<std::vector<std::string>> NewFullTelemetryLines(const RunFiles& files) {
        const std::vector<std::wstring> made = NewFullTelemetryFiles(files);
        std::vector<std::vector<std::string>> lines;

        if (made.empty()) {
            return lines;
        }

        for (const std::string& line : Lines(files.traces / made.back())) {
            lines.push_back(Values(line));
        }

        return lines;
    }

    // The value of the column `name` in each row of the new full telemetry file. Empty without the column.
    // The value is empty for a row that is too short.
    std::vector<std::string> FullTelemetryColumn(const RunFiles& files, const char* name) {
        const std::vector<std::vector<std::string>> lines = NewFullTelemetryLines(files);
        std::vector<std::string> values;

        if (lines.empty()) {
            return values;
        }

        const std::vector<std::string>& header = lines[0];
        const size_t column = std::find(header.begin(), header.end(), name) - header.begin();

        if (column == header.size()) {
            return values;
        }

        for (size_t i = 1; i < lines.size(); i++) {
            values.push_back(column < lines[i].size() ? lines[i][column] : "");
        }

        return values;
    }

}

void ExpectLmuConnected(const RunFiles& files) {
    EXPECT_TRUE(Contains(files.obsLog, kLmuConnected))
        << "OBS's log has no line of the telemetry reader's connection to LMU";
}

void ExpectNoFullTelemetry(const RunFiles& files) {
    EXPECT_TRUE(FullTelemetryFiles(files).empty()) << "a full telemetry file was written";
    EXPECT_FALSE(Contains(files.obsLog, kFullTelemetryLogged)) << "OBS's log has a full telemetry file";
}

void ExpectNoNewFullTelemetry(const RunFiles& files) {
    EXPECT_EQ(NewFullTelemetryFiles(files).size(), 0u) << "new full telemetry files, where none was expected";
    EXPECT_FALSE(Contains(files.obsLog, kFullTelemetryLogged)) << "OBS's log has a full telemetry file";
}

void ExpectAllFullTelemetryKept(const RunFiles& files, int seeded) {
    for (int i = 0; i < seeded; i++) {
        const std::wstring file = SeedStem(kFullTelemetryName, i) + kFullTelemetryEnding;

        EXPECT_TRUE(Exists(files.traces / file)) << "older full telemetry file " << i << " of " << seeded;
    }
}

void ExpectOneNewFullTelemetry(const RunFiles& files) {
    EXPECT_EQ(NewFullTelemetryFiles(files).size(), 1u) << "new full telemetry files, where one was expected";
}

void ExpectFullTelemetryLogged(const RunFiles& files) {
    const std::vector<std::wstring> made = NewFullTelemetryFiles(files);
    ASSERT_FALSE(made.empty()) << "no new full telemetry file";

    const size_t start = files.obsLog.find(kFullTelemetryLogged);
    ASSERT_NE(start, std::string::npos) << "OBS's log has no line of the full telemetry file's start";
    const std::string line = files.obsLog.substr(start, files.obsLog.find('\n', start) - start);

    EXPECT_TRUE(Contains(line, fs::path(made.back()).string()))
        << "OBS's log has another file than the new one: " << line;

    EXPECT_TRUE(Contains(files.obsLog, "full telemetry closed: "))
        << "OBS's log has no line of the full telemetry file's end";
}

void ExpectFullTelemetryHasEveryField(const RunFiles& files) {
    EXPECT_FALSE(Contains(files.obsLog, "fields that it doesn't write"))
        << "LMU's headers have fields that the full telemetry leaves out";
}

void ExpectFullTelemetryHasColumnHeader(const RunFiles& files) {
    const std::vector<std::vector<std::string>> lines = NewFullTelemetryLines(files);
    ASSERT_FALSE(lines.empty()) << "the full telemetry is missing or empty";

    const std::vector<std::string>& header = lines[0];
    ASSERT_GT(header.size(), 300u) << "columns in the full telemetry, too few";
    EXPECT_EQ(header[0], "t") << "the first column";
    EXPECT_EQ(header[1], "telemetry.mID") << "the first column of LMU's fields";
}

void ExpectFullTelemetryHasRows(const RunFiles& files) {
    const std::vector<std::vector<std::string>> lines = NewFullTelemetryLines(files);
    ASSERT_GT(lines.size(), 50u) << "lines in the new full telemetry file, too few";

    const auto rowsOfOtherLength = std::count_if(lines.begin(), lines.end(), [&](const auto& values) {
        return values.size() != lines[0].size();
    });

    EXPECT_EQ(rowsOfOtherLength, 0) << "rows of the full telemetry without one value for each column";
}

void ExpectFullTelemetryStepsInOrder(const RunFiles& files) {
    std::vector<double> steps;

    for (const std::string& value : FullTelemetryColumn(files, "telemetry.mElapsedTime")) {
        steps.push_back(atof(value.c_str()));
    }

    ASSERT_FALSE(steps.empty()) << "the full telemetry has no physics steps";

    EXPECT_TRUE(std::is_sorted(steps.begin(), steps.end()))
        << "a physics step in the full telemetry goes back";
}

void ExpectFullTelemetryHasPlayersScoring(const RunFiles& files) {
    const std::vector<std::string> isPlayer = FullTelemetryColumn(files, "scoring.mIsPlayer");
    ASSERT_FALSE(isPlayer.empty()) << "the full telemetry has no scoring";

    EXPECT_EQ(std::count(isPlayer.begin(), isPlayer.end(), "1"), static_cast<ptrdiff_t>(isPlayer.size()))
        << "rows of the full telemetry with the player's scoring, not all of them";
}

void ExpectNewestFullTelemetryKept(const RunFiles& files, int seeded) {
    EXPECT_EQ(FullTelemetryFiles(files).size(), static_cast<size_t>(kKept))
        << "full telemetry files left, not the newest ones alone";

    const int firstKept = seeded + 1 - kKept;

    for (int i = 0; i < seeded; i++) {
        const std::wstring file = SeedStem(kFullTelemetryName, i) + kFullTelemetryEnding;

        EXPECT_EQ(Exists(files.traces / file), i >= firstKept)
            << "older full telemetry file " << i << " of " << seeded;
    }
}

void ExpectOtherFullTelemetryFilesStay(const RunFiles& files) {
    EXPECT_EQ(MissingFiles(files.traces, kOtherFullTelemetryFiles), "")
        << "files with names of another form, deleted";
}
