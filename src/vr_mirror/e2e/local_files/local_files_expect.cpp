// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "local_files_expect.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>

#include "local_files_folder.h"
#include "vr_mirror/frame_sources/openxr/openxr_share.h"

namespace {

    constexpr int kKept = 10;         // of each kind, as src\shared\local_files.cpp keeps
    constexpr int kBurstThreads = 4;  // of the fake OpenXR game (FakeOpenXrLayer::StartLog)

    bool Contains(const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    }

    bool StartsWith(const std::string& text, const char* start) {
        return text.compare(0, strlen(start), start) == 0;
    }

    size_t LinesWith(const std::vector<std::string>& lines, const std::string& part) {
        size_t count = 0;

        for (const std::string& line : lines) {
            count += Contains(line, part) ? 1 : 0;
        }

        return count;
    }

    bool HasLine(const std::vector<std::string>& lines, const std::string& part) {
        return LinesWith(lines, part) > 0;
    }

    bool HasLineStarting(const std::vector<std::string>& lines, const char* start) {
        for (const std::string& line : lines) {
            if (StartsWith(line, start)) {
                return true;
            }
        }

        return false;
    }

    // A file or a trace that the test made before the run (SeedStem).
    bool IsSeeded(const std::wstring& stem, const wchar_t* name) {
        const std::wstring seeded = std::wstring(name) + L"_20260101";

        return stem.compare(0, seeded.size(), seeded) == 0;
    }

    std::vector<std::wstring> TraceStems(const RunFiles& files) {
        return StemsOf(TimedFiles(files.traces, L"trace", L".csv"), L"trace");
    }

    std::vector<std::wstring> NewTraceStems(const RunFiles& files) {
        std::vector<std::wstring> made;

        for (const std::wstring& stem : TraceStems(files)) {
            if (!IsSeeded(stem, L"trace")) {
                made.push_back(stem);
            }
        }

        return made;
    }

    // The lines of the new trace's file with the ending `ending`. None without a new trace.
    std::vector<std::string> NewTraceLines(const RunFiles& files, const wchar_t* ending) {
        const std::vector<std::wstring> made = NewTraceStems(files);

        return made.empty() ? std::vector<std::string>() : Lines(files.traces / (made.back() + ending));
    }

    // The trace each "frame trace: <stem>_ticks.csv" line of OBS's log mentions.
    std::vector<std::wstring> TraceStemsLogged(const std::string& log) {
        std::vector<std::wstring> stems;

        for (size_t at = log.find(kTraceLogged); at != std::string::npos;
             at = log.find(kTraceLogged, at + 1)) {
            const size_t start = at + strlen(kTraceLogged);
            const size_t end = log.find("_ticks.csv", start);

            if (end != std::string::npos) {
                stems.push_back(fs::path(log.substr(start, end - start)).filename().wstring());
            }
        }

        return stems;
    }

    // The files in `folder`. An error isn't reported: the checks then find no recording, and fail.
    std::vector<fs::path> FilesIn(const fs::path& folder) {
        std::vector<fs::path> files;
        std::error_code ec;

        for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec)) {
            files.push_back(entry.path());
        }

        return files;
    }

    std::vector<fs::path> Recordings(const RunFiles& files) {
        std::vector<fs::path> recordings;

        for (const fs::path& file : FilesIn(files.recordings)) {
            if (file.extension() == ".mkv") {
                recordings.push_back(file);
            }
        }

        return recordings;
    }

    std::vector<std::wstring> LayerLogs(const RunFiles& files) {
        return TimedFiles(files.simoptix, L"openxr_frame_source", L".log");
    }

    // The layer logs that the test didn't make before the run.
    std::vector<std::wstring> NewLayerLogs(const RunFiles& files) {
        const std::vector<std::wstring>& seeded = files.logsOfNextSeconds;
        std::vector<std::wstring> made;

        for (const std::wstring& log : LayerLogs(files)) {
            const bool ofNextSeconds = std::find(seeded.begin(), seeded.end(), log) != seeded.end();

            if (!ofNextSeconds && !IsSeeded(log, L"openxr_frame_source")) {
                made.push_back(log);
            }
        }

        return made;
    }

    // The lines of the newest layer log that the test didn't make before the run.
    std::vector<std::string> NewestLayerLog(const RunFiles& files) {
        const std::vector<std::wstring> made = NewLayerLogs(files);

        return made.empty() ? std::vector<std::string>() : Lines(files.simoptix / made.back());
    }

    void ExpectFilesExist(const fs::path& folder, const std::vector<const wchar_t*>& names) {
        for (const wchar_t* name : names) {
            EXPECT_TRUE(Exists(folder / name)) << "a file with a name of another form was deleted";
        }
    }

}

void ExpectSettingsLogged(const RunFiles& files, const char* frameSource) {
    EXPECT_TRUE(Contains(files.obsLog, std::string("settings (") + frameSource + "): smoothing=1 "))
        << "OBS's log has no settings (" << frameSource << ")";
}

void ExpectGameEyeLogged(const RunFiles& files, const char* frameSource) {
    EXPECT_TRUE(Contains(files.obsLog, std::string("eye (") + frameSource + "): left "))
        << "OBS's log has no line of the game's eye (" << frameSource << ")";
}

void ExpectNoGameEyeLogged(const RunFiles& files, const char* frameSource) {
    EXPECT_FALSE(Contains(files.obsLog, std::string("eye (") + frameSource + "): left "))
        << "OBS's log has an eye (" << frameSource << ") while no game runs";
}

void ExpectNoSettingsLogged(const RunFiles& files) {
    EXPECT_FALSE(Contains(files.obsLog, "settings (")) << "OBS's log has settings, with Debug off";
}

void ExpectNoGameEyeLogged(const RunFiles& files) {
    EXPECT_FALSE(Contains(files.obsLog, "eye (")) << "OBS's log has an eye, with Debug off";
}

void ExpectEyeReadLogged(const RunFiles& files, int eye) {
    const std::string read = std::string("reading its ") + openxr_share::EyeName(eye) + " eye";

    EXPECT_TRUE(Contains(files.obsLog, read))
        << "OBS's log has no line of the eye that VR Mirror reads (\"" << read << "\")";
}

void ExpectGMeterLogged(const RunFiles& files) {
    EXPECT_TRUE(Contains(files.obsLog, "[simoptix_overlays] G-Meter Overlay: drawn at "))
        << "OBS's log has no G-meter line, with Debug on";
}

void ExpectPerformanceOverlayLogged(const RunFiles& files) {
    EXPECT_TRUE(Contains(files.obsLog, "[simoptix_overlays] Performance Overlay: drawn at "))
        << "OBS's log has no line of the performance overlay's size, with Debug on";

    EXPECT_TRUE(Contains(files.obsLog, "[simoptix_overlays] performance: reading the game's frame times"))
        << "OBS's log has no line of the performance overlay's reader, with Debug on";
}

void ExpectTelemetryReaderLogged(const RunFiles& files) {
    EXPECT_TRUE(Contains(files.obsLog, "telemetry: reader started"))
        << "OBS's log has no line of the telemetry reader's start";

    const bool firstPass = Contains(files.obsLog, "telemetry: waiting for a game")
                           || Contains(files.obsLog, "telemetry: built without any game")
                           || Contains(files.obsLog, "telemetry: connected to ");

    EXPECT_TRUE(firstPass) << "OBS's log has no line of the telemetry reader's first pass";
}

void ExpectNoTelemetryLogged(const RunFiles& files) {
    EXPECT_FALSE(Contains(files.obsLog, "telemetry: ")) << "OBS's log has a telemetry line, with Debug off";
}

void ExpectOnlyVersionLogged(const RunFiles& files, const char* plugin) {
    const std::string tag = std::string(plugin) + " ";
    const std::string& log = files.obsLog;
    std::string others;

    for (size_t at = log.find(tag); at != std::string::npos; at = log.find(tag, at + 1)) {
        const size_t start = at + tag.size();
        const std::string line = log.substr(start, log.find('\n', start) - start);

        if (!StartsWith(line, "loaded, version ")) {
            others += "\n  " + line.substr(0, 60);
        }
    }

    EXPECT_EQ(others, "") << "OBS's log has more " << plugin << " lines than the version, with Debug off";
}

void ExpectNoTrace(const RunFiles& files) {
    EXPECT_TRUE(TraceStems(files).empty()) << "a frame trace was written";
    EXPECT_TRUE(TraceStemsLogged(files.obsLog).empty()) << "OBS's log has a frame trace";
}

void ExpectOneNewTrace(const RunFiles& files) {
    const std::vector<std::wstring> made = NewTraceStems(files);
    EXPECT_EQ(made.size(), 1u) << "new traces, where one was expected";
    EXPECT_EQ(TraceStemsLogged(files.obsLog), made) << "OBS's log has not the line of the new trace alone";
}

void ExpectTraceHasRows(const RunFiles& files, const wchar_t* sourceEnding) {
    const std::vector<std::string> ticks = NewTraceLines(files, L"_ticks.csv");
    ASSERT_GT(ticks.size(), 50u) << "lines in the new trace's _ticks file, too few";

    EXPECT_TRUE(StartsWith(ticks[0], "stamp,"))
        << "the first line of the trace's _ticks file is not the column header";

    EXPECT_GT(NewTraceLines(files, sourceEnding).size(), 50u)
        << "lines in the new trace's " << fs::path(sourceEnding).string() << " file, too few";
}

void ExpectTraceHasSettings(const RunFiles& files) {
    EXPECT_TRUE(HasLineStarting(NewTraceLines(files, L"_ticks.csv"), "#settings,smoothing=1 "))
        << "the trace's _ticks file has no settings";
}

void ExpectTraceHasGameEye(const RunFiles& files) {
    EXPECT_TRUE(HasLineStarting(NewTraceLines(files, L"_ticks.csv"), "#eye,left "))
        << "the trace's _ticks file has no line of the game's eye";
}

void ExpectStatsOnlyInTrace(const RunFiles& files) {
    const std::vector<std::string> lines = NewTraceLines(files, L"_ticks.csv");
    EXPECT_TRUE(HasLine(lines, "#stats,")) << "the trace has no stats";
    EXPECT_TRUE(HasLine(lines, " ticks in 10 s: ")) << "the trace has no 10 s stats";
    EXPECT_TRUE(HasLine(lines, "#stats,footprint: ")) << "the trace has no footprint";

    EXPECT_FALSE(Contains(files.obsLog, "ticks in 10 s"))
        << "OBS's log has 10 s stats, which go into the trace";

    EXPECT_FALSE(Contains(files.obsLog, "footprint: Pimax"))
        << "OBS's log has a footprint, which goes into the trace";
}

void ExpectNewestTracesKept(const RunFiles& files, int seeded) {
    EXPECT_EQ(TraceStems(files).size(), static_cast<size_t>(kKept))
        << "traces left, not the newest ones alone";

    const int firstKept = seeded + 1 - kKept;

    for (int i = 0; i < seeded; i++) {
        const std::wstring stem = SeedStem(L"trace", i);
        SCOPED_TRACE("older trace " + std::to_string(i) + " of " + std::to_string(seeded));
        EXPECT_EQ(Exists(files.traces / (stem + L"_ticks.csv")), i >= firstKept) << "its _ticks file";

        EXPECT_EQ(Exists(files.traces / (stem + SourceEnding(i))), i >= firstKept)
            << "its frame source's file";
    }
}

void ExpectOtherTraceFilesStay(const RunFiles& files) {
    ExpectFilesExist(files.traces, kOtherTraceFiles);
}

void ExpectOneRecordingWithNotes(const RunFiles& files, const char* frameSource) {
    const std::vector<fs::path> recordings = Recordings(files);
    ASSERT_EQ(recordings.size(), 1u) << "recordings, where one was expected";

    fs::path notesFile = recordings[0];
    notesFile.replace_extension(".simoptix.txt");
    const std::vector<std::string> notes = Lines(notesFile);
    ASSERT_FALSE(notes.empty()) << "no notes file beside the recording: " << notesFile.filename().string();

    EXPECT_TRUE(StartsWith(notes[0], "SimOptix VR Mirror "))
        << "the first line of the notes file is not the version";

    const std::string source = frameSource;

    EXPECT_TRUE(HasLine(notes, source + ": settings: smoothing=1 ")) << "the notes file has no settings";
    EXPECT_TRUE(HasLine(notes, source + ": eye: left ")) << "the notes file has no line of the game's eye";

    EXPECT_TRUE(HasLine(notes, source + ": frame trace: "))
        << "the notes file has no line of the frame trace";
}

void ExpectOneRecordingWithoutNotes(const RunFiles& files) {
    EXPECT_EQ(Recordings(files).size(), 1u) << "recordings, where one was expected";
    EXPECT_EQ(FilesIn(files.recordings).size(), 1u) << "files in the recordings folder, with Debug off";
}

void ExpectNewestCrashDumpsKept(const RunFiles& files, int seeded) {
    constexpr int kKeptAtLoad = kKept - 2;
    const std::vector<std::wstring> dumps = TimedFiles(files.simoptix, L"obs", L".dmp");

    ASSERT_EQ(dumps.size(), static_cast<size_t>(kKeptAtLoad))
        << "crash dumps left, not the newest ones alone";

    const std::wstring oldestKept = SeedStem(L"obs", seeded - kKeptAtLoad);

    EXPECT_EQ(StemsOf(dumps, L"obs").front(), oldestKept)
        << "the oldest crash dump left is not the oldest one to keep";
}

void ExpectOtherCrashDumpsStay(const RunFiles& files) {
    ExpectFilesExist(files.simoptix, kOtherCrashDumps);
}

void ExpectBothSourcesReadTheLayer(const RunFiles& files) {
    size_t copied = 0, timed = 0;

    for (const std::string& line : Lines(files.dir / "fake_openxr.log")) {
        unsigned frames = 0, copiedFrames = 0, timedFrames = 0;

        if (sscanf_s(line.c_str(), "# frame source: %u frames, %u copied", &frames, &copiedFrames) == 2) {
            copied += copiedFrames;
        }

        if (sscanf_s(line.c_str(), "# frame timing: %u frames timed", &timedFrames) == 1) {
            timed += timedFrames;
        }
    }

    EXPECT_GT(copied, 0u) << "VR Mirror copied no frame of the layer";
    EXPECT_GT(timed, 0u) << "the layer timed no frame for the performance overlay";
}

void ExpectNoLayerLog(const RunFiles& files) {
    EXPECT_EQ(LayerLogs(files).size(), 0u) << "layer logs, with both readers' Debug off";
}

void ExpectOneLayerLog(const RunFiles& files) {
    EXPECT_EQ(LayerLogs(files).size(), 1u) << "layer logs, where one was expected";
    EXPECT_FALSE(NewestLayerLog(files).empty()) << "the layer's log is missing or empty";
}

void ExpectLayerLogStartsAtItsLoad(const RunFiles& files) {
    const std::vector<std::string> lines = NewestLayerLog(files);
    ASSERT_FALSE(lines.empty()) << "the layer's log is missing or empty";

    EXPECT_TRUE(Contains(lines[0], "loaded into process"))
        << "the first line of the layer's log is not the load line";
}

void ExpectLayerLogHasVrMirror(const RunFiles& files, int eye) {
    const std::string reads = std::string("frame source: VR Mirror reads the ") + openxr_share::EyeName(eye)
                              + " eye";

    EXPECT_TRUE(HasLine(NewestLayerLog(files), reads)) << "the layer's log has no line \"" << reads << "\"";
}

void ExpectLayerLogHasOverlay(const RunFiles& files) {
    EXPECT_TRUE(HasLine(NewestLayerLog(files), "frame timing: SimOptix reads the game's frame times"))
        << "the layer's log has no line of the performance overlay reading the frame times";
}

void ExpectGpuTimesKnown(const RunFiles& files) {
    EXPECT_TRUE(HasLine(NewestLayerLog(files), "frame timing: the game draws with Direct3D 11"))
        << "the layer's log has no line that the GPU times are known, with a game that draws a scene";
}

void ExpectGpuTimesUnknown(const RunFiles& files) {
    const std::vector<std::string> lines = NewestLayerLog(files);

    EXPECT_TRUE(HasLine(lines, "frame timing: GPU times unknown until a frame draws"))
        << "the layer's log has no line that the GPU times are unknown";

    EXPECT_FALSE(HasLine(lines, "frame timing: the game draws with Direct3D 11"))
        << "the layer's log has the GPU times as known, with a game that draws no scene";
}

void ExpectLayerLogHasEveryBurstLine(const RunFiles& files) {
    const std::vector<std::string> lines = NewestLayerLog(files);

    EXPECT_EQ(LinesWith(lines, "log burst: thread "), static_cast<size_t>(kBurstThreads * kBurstLines))
        << "lines in the layer's log of those that four threads logged at once";

    EXPECT_FALSE(HasLine(lines, "skipped so far")) << "the layer's log skipped lines";
}

void ExpectLayerLogsUntouched(const RunFiles& files, int seeded) {
    EXPECT_EQ(LayerLogs(files).size(), static_cast<size_t>(seeded))
        << "layer logs, where none is written or deleted with no reader's Debug on";
}

void ExpectLayerLogHasOnlyTheRefusal(const RunFiles& files) {
    const std::vector<std::string> lines = NewestLayerLog(files);
    ASSERT_FALSE(lines.empty()) << "no new layer log";

    EXPECT_TRUE(Contains(lines[0], "handshake refused: the layer name doesn't match"))
        << "the first line of the new layer log is not the refusal";

    EXPECT_FALSE(HasLine(lines, "loaded into process"))
        << "the layer's log has the lines that it writes only for a reader with Debug on";
}

void ExpectNewLayerLogHasNumberTwo(const RunFiles& files) {
    const std::vector<std::wstring> made = NewLayerLogs(files);
    ASSERT_EQ(made.size(), 1u) << "new layer logs, where one was expected";

    const std::vector<std::wstring>& seeded = files.logsOfNextSeconds;
    const std::wstring second = made[0].substr(0, wcslen(L"openxr_frame_source_20260101_000000"));

    EXPECT_NE(std::find(seeded.begin(), seeded.end(), second + L".log"), seeded.end())
        << "no older log has the second of the new one: " << fs::path(made[0]).string();

    EXPECT_EQ(made[0], second + L"-2.log") << "the new log's name";
}

void ExpectLogsOfNextSecondsUntouched(const RunFiles& files) {
    for (const std::wstring& log : files.logsOfNextSeconds) {
        EXPECT_EQ(Lines(files.simoptix / log), std::vector<std::string>{"older"})
            << "the layer changed the older log " << fs::path(log).string();
    }
}

void ExpectOneRefusalInEachLayerLog(const RunFiles& files, int programs) {
    const std::vector<std::wstring> made = NewLayerLogs(files);
    EXPECT_EQ(made.size(), static_cast<size_t>(programs)) << "new layer logs, not one for each program";

    for (const std::wstring& log : made) {
        EXPECT_EQ(LinesWith(Lines(files.simoptix / log), "handshake refused"), 1u)
            << "refusals in " << fs::path(log).string();
    }
}

void ExpectNewestLayerLogsKept(const RunFiles& files, int seeded) {
    EXPECT_EQ(LayerLogs(files).size(), static_cast<size_t>(kKept))
        << "layer logs left, not the newest ones alone";

    const int firstKept = seeded + 1 - kKept;
    const std::wstring newestDeleted = SeedStem(L"openxr_frame_source", firstKept - 1) + L".log";
    const std::wstring oldestKept = SeedStem(L"openxr_frame_source", firstKept) + L".log";
    EXPECT_FALSE(Exists(files.simoptix / newestDeleted)) << "a layer log older than the 10 newest is left";
    EXPECT_TRUE(Exists(files.simoptix / oldestKept)) << "a layer log of the 10 newest was deleted";
}

void ExpectOtherLayerLogsStay(const RunFiles& files) {
    ExpectFilesExist(files.simoptix, kOtherLayerLogs);
}
