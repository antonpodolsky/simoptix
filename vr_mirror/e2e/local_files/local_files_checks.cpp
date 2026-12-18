// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_checks.h"

#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>

#include "local_files_folder.h"
#include "vr_mirror/frame_sources/openxr/openxr_share.h"

namespace {

    bool StartsWith(const std::string& text, const char* start) {
        return text.compare(0, strlen(start), start) == 0;
    }

    bool HasLineStarting(const std::vector<std::string>& lines, const char* start) {
        for (const std::string& line : lines) {
            if (StartsWith(line, start)) {
                return true;
            }
        }

        return false;
    }

    // Checks that the new trace's _ticks file has the column header first, then the settings and the eye.
    void CheckTraceSetup(const fs::path& ticks) {
        const std::vector<std::string> lines = Lines(ticks);
        EXPECT_TRUE(!lines.empty() && StartsWith(lines[0], "stamp,"))
            << "its first line is the column header";
        EXPECT_TRUE(HasLineStarting(lines, "#settings,smoothing=1 ")) << "it has the settings";
        EXPECT_TRUE(HasLineStarting(lines, "#eye,left ")) << "it has the game's eye";
    }

}

const wchar_t* SourceEnding(int i) {
    return i % 2 == 0 ? L"_pimax.csv" : L"_openxr.csv";
}

std::vector<std::wstring> TracesLogged(const std::string& log) {
    std::vector<std::wstring> stems;

    for (size_t at = log.find(kTraceLogged); at != std::string::npos; at = log.find(kTraceLogged, at + 1)) {
        const size_t start = at + strlen(kTraceLogged);
        const size_t end = log.find("_ticks.csv", start);

        if (end != std::string::npos) {
            stems.push_back(fs::path(log.substr(start, end - start)).filename().wstring());
        }
    }

    return stems;
}

void CheckOthersStay(const fs::path& dir, const std::vector<const wchar_t*>& names) {
    bool stay = true;

    for (const wchar_t* name : names) {
        stay = stay && Exists(dir / name);
    }

    EXPECT_TRUE(stay) << "files of other names stay";
}

bool HasLine(const std::vector<std::string>& lines, const char* text) {
    for (const std::string& line : lines) {
        if (line.find(text) != std::string::npos) {
            return true;
        }
    }

    return false;
}

void CheckSetupLogged(const std::string& log, const std::string& name, bool withEye) {
    const bool settings = log.find("settings (" + name + "): smoothing=1 ") != std::string::npos;
    EXPECT_TRUE(settings) << "OBS's log has the settings (" << name << ")";

    const bool eye = log.find("eye (" + name + "): left ") != std::string::npos;
    EXPECT_EQ(eye, withEye) << (withEye ? "...and the game's eye" : "...and no eye, while no game runs");
}

void CheckStatsInTrace(const Case& c, const std::string& log) {
    const std::vector<std::wstring> stems = StemsOf(TimedFiles(c.traces, L"trace", L".csv"), L"trace");
    std::vector<std::string> lines;

    for (const std::wstring& stem : stems) {
        if (stem.compare(0, 14, L"trace_20260101") != 0) {
            lines = Lines(c.traces / (stem + L"_ticks.csv"));
        }
    }

    EXPECT_TRUE(HasLine(lines, "#stats,") && HasLine(lines, " ticks in 10 s: "))
        << "the trace has the 10 s stats";
    EXPECT_TRUE(HasLine(lines, "#stats,footprint: ")) << "...and the footprint";
    EXPECT_EQ(log.find("ticks in 10 s"), std::string::npos) << "OBS's log has no 10 s stats";
    EXPECT_EQ(log.find("footprint: Pimax"), std::string::npos) << "...and no footprint";
}

void CheckOnlyVersionLogged(const std::string& log, const std::string& tag, const std::string& plugin) {
    std::string others;
    size_t count = 0;

    for (size_t at = log.find(tag); at != std::string::npos; at = log.find(tag, at + 1)) {
        const size_t end = log.find('\n', at);
        const std::string line = log.substr(
            at + tag.size(),
            end == std::string::npos ? end : end - at - tag.size()
        );

        if (!StartsWith(line, "loaded, version ")) {
            others += (count++ ? "; " : "") + line.substr(0, 60);
        }
    }

    EXPECT_EQ(count, 0u) << "OBS's log has no " << plugin << " line but the version, with Debug off"
                         << (count ? " (" + others + ")" : "");
}

void CheckMeterLogged(const std::string& log) {
    EXPECT_NE(log.find("[simoptix_overlays] G-Meter Overlay: drawn at "), std::string::npos)
        << "OBS's log has the G-meter's lines, with Debug on";
    EXPECT_NE(log.find("telemetry: reader started"), std::string::npos) << "...and the telemetry's";

    const bool firstPass = log.find("telemetry: waiting for a game") != std::string::npos
                           || log.find("telemetry: built without any game") != std::string::npos
                           || log.find("telemetry: connected to ") != std::string::npos;
    EXPECT_TRUE(firstPass) << "...from the reader's first pass";
}

void CheckRecordingNotes(const fs::path& dir, const std::string& name) {
    std::vector<fs::path> recordings;
    std::error_code ec;

    for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
        if (entry.path().extension() == ".mkv") {
            recordings.push_back(entry.path());
        }
    }

    EXPECT_EQ(recordings.size(), 1u) << "one recording";

    if (recordings.size() != 1) {
        return;
    }

    fs::path notesFile = recordings[0];
    notesFile.replace_extension(".simoptix.txt");
    const std::vector<std::string> notes = Lines(notesFile);
    EXPECT_FALSE(notes.empty()) << "a notes file beside it, " << notesFile.filename().string();
    EXPECT_TRUE(!notes.empty() && StartsWith(notes[0], "SimOptix VR Mirror "))
        << "...naming the version first";

    bool settings = false, eye = false, trace = false;

    for (const std::string& line : notes) {
        settings = settings || line.find(name + ": settings: smoothing=1 ") != std::string::npos;
        eye = eye || line.find(name + ": eye: left ") != std::string::npos;
        trace = trace || line.find(name + ": frame trace: ") != std::string::npos;
    }

    EXPECT_TRUE(settings) << "...with the settings";
    EXPECT_TRUE(eye) << "...with the game's eye";
    EXPECT_TRUE(trace) << "...with the frame trace";
}

void CheckNewTrace(const Case& c, const std::string& log, const wchar_t* sourceEnding) {
    const std::vector<std::wstring> stems = StemsOf(TimedFiles(c.traces, L"trace", L".csv"), L"trace");
    std::vector<std::wstring> made;

    for (const std::wstring& stem : stems) {
        if (stem.compare(0, 14, L"trace_20260101") != 0) {
            made.push_back(stem);
        }
    }

    EXPECT_EQ(made.size(), 1u) << "one new trace";

    if (made.size() != 1) {
        return;
    }

    const std::vector<std::wstring> logged = TracesLogged(log);
    EXPECT_TRUE(logged.size() == 1 && logged[0] == made[0]) << "OBS's log names it";

    const size_t ticks = Lines(c.traces / (made[0] + L"_ticks.csv")).size();
    EXPECT_GT(ticks, 50u) << "its _ticks file has rows (lines)";
    CheckTraceSetup(c.traces / (made[0] + L"_ticks.csv"));

    const size_t own = Lines(c.traces / (made[0] + sourceEnding)).size();
    const std::string ending = fs::path(sourceEnding).string();
    const std::string label = ending.substr(0, ending.size() - 4);  // without ".csv"
    EXPECT_GT(own, 50u) << "its " << label << " file has rows (lines)";
}

void CheckTracesKept(const Case& c, int seeded) {
    const std::vector<std::wstring> files = TimedFiles(c.traces, L"trace", L".csv");
    const std::vector<std::wstring> stems = StemsOf(files, L"trace");
    EXPECT_EQ(stems.size(), static_cast<size_t>(kKept)) << "traces left";

    const int firstKept = seeded + 1 - kKept;
    bool oldestGone = true, newestStay = true;

    for (int i = 0; i < seeded; i++) {
        const std::wstring stem = SeedStem(L"trace", i);
        const bool ticks = Exists(c.traces / (stem + L"_ticks.csv"));
        const bool own = Exists(c.traces / (stem + SourceEnding(i)));

        if (i < firstKept && (ticks || own)) {
            oldestGone = false;
        }

        if (i >= firstKept && (!ticks || !own)) {
            newestStay = false;
        }
    }

    EXPECT_TRUE(oldestGone) << "the oldest traces are gone, their _pimax and _openxr files with them";
    EXPECT_TRUE(newestStay) << "the newer older traces stay, with their _pimax and _openxr files";
    CheckOthersStay(c.traces, {L"trace_notes.txt", L"mine.csv"});
}

std::vector<std::string> NewestLayerLog(const Case& c) {
    const std::vector<std::wstring> logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log");

    if (logs.empty() || logs.back().compare(0, 28, L"openxr_frame_source_20260101") == 0) {
        return {};
    }

    return Lines(c.simoptix / logs.back());
}

void CheckSourcesRead(const Case& c) {
    size_t copied = 0, timed = 0;

    for (const std::string& line : Lines(c.dir / "fake_openxr.log")) {
        unsigned frames = 0, n = 0;

        if (sscanf_s(line.c_str(), "# frame source: %u frames, %u copied", &frames, &n) == 2) {
            copied += n;
        }

        if (sscanf_s(line.c_str(), "# frame timing: %u frames timed", &n) == 1) {
            timed += n;
        }
    }

    EXPECT_GT(copied, 0u) << "VR Mirror read the layer's frames (copied)";
    EXPECT_GT(timed, 0u) << "the performance overlay read their times (timed)";
}

void CheckLayerLog(const Case& c, int eye, bool mirrorDebug, bool overlayDebug) {
    const size_t logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log").size();

    if (!mirrorDebug && !overlayDebug) {
        EXPECT_EQ(logs, 0u) << "no layer log, with both readers' Debug off";
        return;
    }

    const std::vector<std::string> lines = NewestLayerLog(c);
    EXPECT_EQ(logs, 1u) << "one layer log";
    EXPECT_FALSE(lines.empty()) << "one layer log, with lines";

    if (mirrorDebug && overlayDebug) {
        EXPECT_TRUE(!lines.empty() && lines[0].find("loaded into process") != std::string::npos)
            << "...starting with the load line";
    }

    if (mirrorDebug) {
        const std::string reads = std::string("frame source: VR Mirror reads the ")
                                  + openxr_share::EyeName(eye) + " eye";
        EXPECT_TRUE(HasLine(lines, reads.c_str())) << "...with \"" << reads << "\"";

        // The fake game logs kBurstLines lines from each of its 4 burst threads at once, when VR
        // Mirror connects with Debug on (FakeOpenXrLayer::StartLog).
        int burst = 0;
        for (const std::string& line : lines) {
            burst += line.find("log burst: thread ") != std::string::npos ? 1 : 0;
        }

        EXPECT_EQ(burst, 4 * kBurstLines) << "...with every line that four threads logged at once";
        EXPECT_FALSE(HasLine(lines, "skipped so far")) << "...and no line skipped";
    }

    if (overlayDebug) {
        EXPECT_TRUE(HasLine(lines, "frame timing: SimOptix reads the game's frame times"))
            << "...with the performance overlay reading their times";
    }
}

void CheckPerformanceLogged(const std::string& log, bool debug) {
    if (!debug) {
        CheckOnlyVersionLogged(log, "[simoptix_overlays] ", "Overlays");
        return;
    }

    EXPECT_TRUE(
        log.find("[simoptix_overlays] Performance Overlay: drawn at ") != std::string::npos
        && log.find("[simoptix_overlays] performance: reading the game's frame times") != std::string::npos
    ) << "OBS's log has the performance overlay's lines, with Debug on";
}
