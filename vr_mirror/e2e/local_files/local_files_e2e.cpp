// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// local_files_e2e: the end-to-end test of the files SimOptix writes under %LOCALAPPDATA%\simoptix. It runs
// the real, built OBS plugins in a private copy of OBS (shared\e2e\private_obs.h) and the real OpenXR layer
// in a fake game (fake_layer_game), each with %LOCALAPPDATA% pointed at a test folder that holds older files
// of each kind. Then it checks what each kind left there:
//  - no_game: OBS shows the Pimax and OpenXR sources with Debug on, and no game runs (the fake runtime
//    runs but sends no frame). No frame trace is written. OBS's log has each source's settings and no eye.
//    Of 12 older crash dumps, the plugins leave the newest 8 when they load, which leaves room for the 2
//    that a crash can add.
//  - pimax_game: the Pimax source runs with the fake runtime's game next to a G-meter, and OBS records
//    from its start. OBS's log has the settings and the game's eye. One new trace (_ticks and _pimax) is
//    written with rows, and its _ticks file has the column header first, then the settings and the eye.
//    Of the new trace and 12 older traces, the newest 10 are left, and the files of each older trace
//    (_ticks, and _pimax or _openxr) are deleted together. Beside the recording, a notes file has the
//    version, the settings, the eye and the frame trace. The run lasts more than 10 s, so the 10 s stats
//    are written into the trace and not into OBS's log. OBS's log has the G-meter's lines, and the
//    telemetry reader's lines from its first pass. The fake LMU runs a race meanwhile: one new full
//    telemetry file is written, with its path in OBS's log, the column header and a row for each of the
//    fake's updates, the player's scoring in them. Of it and 12 older files, the newest 10 are left.
//  - no_debug: the same sources as in pimax_game run with Debug off, and OBS records. No notes file is
//    written beside the recording and no frame trace is written. OBS's log has no VR Mirror, Overlays or
//    telemetry line except the plugins' versions. The fake LMU runs, and no full telemetry is written.
//  - meter_debug: the same sources with the fake LMU, with Debug on in the G-meter only. The telemetry
//    reader connects to the fake, and no full telemetry is written: only VR Mirror's Debug asks for it.
//  - coach_reference: the Coach Overlay runs with the fake LMU's laps (lmu_fake.exe --corners, from just
//    before its first lap). The reader logs a new corner reference for the fake's car and track, and at the
//    start of lap 2 writes its file into references\, where an older reference of another car and track
//    stays.
//  - openxr_game, openxr_no_debug, openxr_overlay_debug and openxr_mirror_debug: the OpenXR source and a
//    performance overlay run with fake_openxr.exe's game, which runs the layer's own log. The four cases
//    have Debug on in both sources, in neither, only in the overlay and only in VR Mirror. The fake game's
//    log shows that both sources read the layer. Each plugin logs according to its own Debug setting, and
//    logs only its version while Debug is off. When VR Mirror has Debug on, the settings and the eye are
//    logged, and one new trace (_ticks and _openxr) has rows, as in pimax_game. Of the new trace and 10
//    older traces, the newest 10 are left. When VR Mirror has Debug off, no trace is written. The layer
//    writes one log, which has the line of each reader with Debug on, and no log when both readers have
//    Debug off.
//  - layer: the layer's DLL is loaded into "Le Mans Ultimate.exe", once with the loader's handshake and
//    once without. No VR Mirror source reads the layer's frames, so no reader has Debug on, and neither
//    start leaves a log. Then the fake game makes a handshake for another layer, which the layer refuses.
//    The layer writes a failure even when no reader has Debug on, so the failure goes into a new log,
//    without the buffered lines. Of the new log and 12 older logs, the newest 10 are left. The files that
//    the layer wrote before under fixed names stay.
//  - same_second: older layer logs have the names of this second and the next 7 seconds. The fake game
//    that loads the layer makes the same failure as in layer. The layer's new log has the name of an older
//    log's second with the number 2 (openxr_frame_source_<date>_<time>-2.log), and the older logs stay as
//    they were.
// The fake LMU (lmu_fake.exe) is built only with LMU's headers, like the plugins' reading of LMU. Without
// it, the checks of the full telemetry and the corner reference are skipped, and the run says so.
// Each run checks that names of any other form stay. OBS and LMU must be closed. Takes about two minutes
// (the first run longer: it copies OBS).
//
// Usage: local_files_e2e.exe, from anywhere. It works in vr_mirror\e2e\out\local_files\.
#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "local_files_folder.h"
#include "shared/e2e/private_obs.h"
#include "shared/unique_handle.h"
#include "tool_process.h"
#include "vr_mirror/frame_sources/openxr/openxr_share.h"

namespace {

    constexpr int kKept = 10;  // of each kind, as shared\local_files.cpp keeps
    constexpr int kOlder = 12;
    constexpr DWORD kNewSecondMs = 1100;  // apart, so two runs' files never share a second
    constexpr int kSameSeconds = 8;  // same_second: the seconds of older logs from now, longer than a start
    constexpr const char* kTraceLogged = "frame trace: ";  // OBS's log, as a trace starts
    constexpr const char* kLmuConnected = "telemetry: connected to Le Mans Ultimate";
    constexpr const char* kZonePass = "Coach Overlay: zone ";  // OBS's log, as the car leaves a zone

    int g_failures = 0;

    void Check(bool ok, const std::string& what) {
        printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
        g_failures += ok ? 0 : 1;
    }

    bool IsRunning(const wchar_t* exe) {
        const UniqueHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        PROCESSENTRY32W entry = {sizeof(entry)};

        if (!snapshot || !Process32FirstW(snapshot.Get(), &entry)) {
            return false;
        }

        do {
            if (_wcsicmp(entry.szExeFile, exe) == 0) {
                return true;
            }
        } while (Process32NextW(snapshot.Get(), &entry));

        return false;
    }

    std::string Narrow(const std::wstring& text) {
        return fs::path(text).string();
    }

    // The trace each "frame trace: <stem>_ticks.csv" line of OBS's log mentions, as a file name stem.
    std::vector<std::wstring> TracesLogged(const std::string& log) {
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

    bool Contains(const std::vector<std::wstring>& list, const std::wstring& item) {
        for (const std::wstring& i : list) {
            if (i == item) {
                return true;
            }
        }

        return false;
    }

    void Skip(const std::string& what) {
        printf("  skip  %s\n", what.c_str());
    }

    // The fake LMU (shared\telemetry\games\lmu\fake\lmu_fake.exe), publishing a race on LMU's interface
    // (or what `options` asks for) from its construction until its destruction, which ends it. It doesn't
    // run if it isn't built.
    class FakeLmu {
    public:
        explicit FakeLmu(const fs::path& repo, const wchar_t* options = L"300 --race") {
            const fs::path exe = repo / "shared" / "telemetry" / "games" / "lmu" / "fake" / "lmu_fake.exe";

            if (!Exists(exe)) {
                return;
            }

            std::wstring command = L"\"" + exe.wstring() + L"\" " + options;
            STARTUPINFOW startup = {sizeof(startup)};
            PROCESS_INFORMATION process = {};

            const BOOL started = CreateProcessW(
                exe.c_str(),
                command.data(),
                nullptr,
                nullptr,
                FALSE,
                CREATE_NO_WINDOW,
                nullptr,
                exe.parent_path().c_str(),
                &startup,
                &process
            );

            if (!started) {
                Check(false, "the fake LMU (lmu_fake.exe) started");
                return;
            }

            process_.Reset(process.hProcess);
            CloseHandle(process.hThread);

            // It ends at once when LMU's interface is already there.
            Check(WaitForSingleObject(process_.Get(), 500) == WAIT_TIMEOUT, "the fake LMU runs");
        }

        FakeLmu(const FakeLmu&) = delete;
        FakeLmu& operator=(const FakeLmu&) = delete;

        ~FakeLmu() {
            if (!process_) {
                return;
            }

            TerminateProcess(process_.Get(), 0);
            WaitForSingleObject(process_.Get(), 5000);
        }

        bool Built() const { return static_cast<bool>(process_); }

    private:
        UniqueHandle process_;
    };

    struct Case {
        fs::path dir;
        fs::path appData;  // the test %LOCALAPPDATA%
        fs::path simoptix;
        fs::path traces;
    };

    Case MakeCase(const fs::path& out, const char* name) {
        Case c;
        c.dir = out / name;
        c.appData = c.dir / "appdata";
        c.simoptix = c.appData / "simoptix";
        c.traces = c.simoptix / "traces";
        std::error_code ec;
        fs::create_directories(c.traces, ec);
        return c;
    }

    // The fake runtime's settings, with its game starting after `gameStartS` (1e6: never).
    fs::path FakePvrScenario(const Case& c, double gameStartS) {
        const fs::path file = c.dir / "fake_pvr.cfg";
        const std::string text = "log=" + (c.dir / "fake_pvr.log").string()
                                 + "\ngame_start_s=" + std::to_string(gameStartS) + "\n";
        Touch(file, text.c_str());
        return file;
    }

    // The frame source's own file of older trace `i`: _pimax for the even ones, _openxr for the odd ones.
    const wchar_t* SourceEnding(int i) {
        return i % 2 == 0 ? L"_pimax.csv" : L"_openxr.csv";
    }

    // Older traces 0 to count-1, each with a _ticks file and its frame source's own file, and files of other
    // names beside them.
    void SeedTraces(const Case& c, int count) {
        for (int i = 0; i < count; i++) {
            Touch(c.traces / (SeedStem(L"trace", i) + L"_ticks.csv"));
            Touch(c.traces / (SeedStem(L"trace", i) + SourceEnding(i)));
        }

        Touch(c.traces / L"trace_notes.txt");
        Touch(c.traces / L"mine.csv");
    }

    void CheckOthersStay(const fs::path& dir, const std::vector<const wchar_t*>& names) {
        bool stay = true;

        for (const wchar_t* name : names) {
            stay = stay && Exists(dir / name);
        }

        Check(stay, "files of other names stay");
    }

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

    // Checks that VR Mirror logged what the source runs with (`name` is its frame source's name): the
    // settings as the scene has them (Instant smoothing), and, if `withEye`, the game's eye once the game's
    // frames arrived.
    void CheckSetupLogged(const std::string& log, const std::string& name, bool withEye) {
        const bool settings = log.find("settings (" + name + "): smoothing=1 ") != std::string::npos;
        Check(settings, "OBS's log has the settings (" + name + ")");

        const bool eye = log.find("eye (" + name + "): left ") != std::string::npos;
        Check(eye == withEye, withEye ? "...and the game's eye" : "...and no eye, while no game runs");
    }

    // Checks that the new trace's _ticks file has the column header first, then the settings and the eye.
    void CheckTraceSetup(const fs::path& ticks) {
        const std::vector<std::string> lines = Lines(ticks);
        Check(!lines.empty() && StartsWith(lines[0], "stamp,"), "its first line is the column header");
        Check(HasLineStarting(lines, "#settings,smoothing=1 "), "it has the settings");
        Check(HasLineStarting(lines, "#eye,left "), "it has the game's eye");
    }

    // The lines that each burst thread of the fake OpenXR game logs (`log_burst`). Four threads log 48
    // lines in all, which fits in the layer log's buffer of 64 lines.
    constexpr int kBurstLines = 12;

    bool HasLine(const std::vector<std::string>& lines, const char* text) {
        for (const std::string& line : lines) {
            if (line.find(text) != std::string::npos) {
                return true;
            }
        }

        return false;
    }

    // Checks that a run of more than 10 s with Debug on wrote the 10 s stats into the trace, as `#stats,`
    // lines, and not into OBS's log.
    void CheckStatsInTrace(const Case& c, const std::string& log) {
        const std::vector<std::wstring> stems = StemsOf(TimedFiles(c.traces, L"trace", L".csv"), L"trace");
        std::vector<std::string> lines;

        for (const std::wstring& stem : stems) {
            if (stem.compare(0, 14, L"trace_20260101") != 0) {
                lines = Lines(c.traces / (stem + L"_ticks.csv"));
            }
        }

        Check(
            HasLine(lines, "#stats,") && HasLine(lines, " ticks in 10 s: "),
            "the trace has the 10 s stats"
        );
        Check(HasLine(lines, "#stats,footprint: "), "...and the footprint");
        Check(log.find("ticks in 10 s") == std::string::npos, "OBS's log has no 10 s stats");
        Check(log.find("footprint: Pimax") == std::string::npos, "...and no footprint");
    }

    // Checks that, with Debug off, OBS's log has the plugin's version line and no other line with the
    // plugin's `tag`, such as "[simoptix_vr_mirror] ". The plugins write every other line only with Debug
    // on, except failures, and this run has none. The telemetry's lines carry the tag of the plugin that
    // runs its reader.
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

        Check(
            count == 0,
            "OBS's log has no " + plugin + " line but the version, with Debug off"
                + (count ? " (" + others + ")" : "")
        );
    }

    // Checks that, with a G-meter shown with Debug on, OBS's log has the G-meter's lines and the telemetry
    // reader's lines from its first pass, in which the reader waits for a game because none runs.
    void CheckMeterLogged(const std::string& log) {
        Check(
            log.find("[simoptix_overlays] G-Meter Overlay: drawn at ") != std::string::npos,
            "OBS's log has the G-meter's lines, with Debug on"
        );
        Check(log.find("telemetry: reader started") != std::string::npos, "...and the telemetry's");

        const bool firstPass = log.find("telemetry: waiting for a game") != std::string::npos
                               || log.find("telemetry: built without any game") != std::string::npos
                               || log.find("telemetry: connected to ") != std::string::npos;
        Check(firstPass, "...from the reader's first pass");
    }

    // Checks that `dir` has the recording and the notes file beside it, and that the notes file has the
    // version and the source's settings, eye and frame trace (`name` is its frame source's name).
    void CheckRecordingNotes(const fs::path& dir, const std::string& name) {
        std::vector<fs::path> recordings;
        std::error_code ec;

        for (const fs::directory_entry& entry : fs::directory_iterator(dir, ec)) {
            if (entry.path().extension() == ".mkv") {
                recordings.push_back(entry.path());
            }
        }

        Check(recordings.size() == 1, "one recording (" + std::to_string(recordings.size()) + ")");

        if (recordings.size() != 1) {
            return;
        }

        fs::path notesFile = recordings[0];
        notesFile.replace_extension(".simoptix.txt");
        const std::vector<std::string> notes = Lines(notesFile);
        Check(!notes.empty(), "a notes file beside it, " + notesFile.filename().string());
        Check(!notes.empty() && StartsWith(notes[0], "SimOptix VR Mirror "), "...naming the version first");

        bool settings = false, eye = false, trace = false;

        for (const std::string& line : notes) {
            settings = settings || line.find(name + ": settings: smoothing=1 ") != std::string::npos;
            eye = eye || line.find(name + ": eye: left ") != std::string::npos;
            trace = trace || line.find(name + ": frame trace: ") != std::string::npos;
        }

        Check(settings, "...with the settings");
        Check(eye, "...with the game's eye");
        Check(trace, "...with the frame trace");
    }

    // The new trace: the one stem left that wasn't seeded, with rows in its _ticks file and in its frame
    // source's own file (`sourceEnding`: "_pimax.csv" or "_openxr.csv").
    void CheckNewTrace(const Case& c, const std::string& log, const wchar_t* sourceEnding) {
        const std::vector<std::wstring> stems = StemsOf(TimedFiles(c.traces, L"trace", L".csv"), L"trace");
        std::vector<std::wstring> made;

        for (const std::wstring& stem : stems) {
            if (stem.compare(0, 14, L"trace_20260101") != 0) {
                made.push_back(stem);
            }
        }

        Check(made.size() == 1, "one new trace (" + std::to_string(made.size()) + ")");

        if (made.size() != 1) {
            return;
        }

        const std::vector<std::wstring> logged = TracesLogged(log);
        Check(logged.size() == 1 && logged[0] == made[0], "OBS's log shows its path");

        const size_t ticks = Lines(c.traces / (made[0] + L"_ticks.csv")).size();
        Check(ticks > 50, "its _ticks file has rows (" + std::to_string(ticks) + " lines)");
        CheckTraceSetup(c.traces / (made[0] + L"_ticks.csv"));

        const size_t own = Lines(c.traces / (made[0] + sourceEnding)).size();
        const std::string ending = Narrow(sourceEnding);
        const std::string label = ending.substr(0, ending.size() - 4);  // without ".csv"
        Check(own > 50, "its " + label + " file has rows (" + std::to_string(own) + " lines)");
    }

    // After a run that made one trace, from `seeded` older ones: the newest 10 are left.
    void CheckTracesKept(const Case& c, int seeded) {
        const std::vector<std::wstring> files = TimedFiles(c.traces, L"trace", L".csv");
        const std::vector<std::wstring> stems = StemsOf(files, L"trace");
        Check(
            stems.size() == kKept,
            std::to_string(kKept) + " traces left (" + std::to_string(stems.size()) + ")"
        );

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

        Check(oldestGone, "the oldest traces are gone, their _pimax and _openxr files with them");
        Check(newestStay, "the newer older traces stay, with their _pimax and _openxr files");
        CheckOthersStay(c.traces, {L"trace_notes.txt", L"mine.csv"});
    }

    // Older full telemetry files 0 to count-1, and files of other names beside them.
    void SeedFullTelemetry(const Case& c, int count) {
        for (int i = 0; i < count; i++) {
            Touch(c.traces / (SeedStem(L"full_telemetry", i) + L"_lmu.csv"));
        }

        Touch(c.traces / L"full_telemetry_notes.txt");
        Touch(c.traces / L"full_telemetry.csv");
    }

    // The values of one CSV line of the full telemetry. Its texts hold no comma here: the fake LMU writes
    // none.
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

    size_t ColumnOf(const std::vector<std::string>& header, const char* name) {
        for (size_t i = 0; i < header.size(); i++) {
            if (header[i] == name) {
                return i;
            }
        }

        return header.size();
    }

    // Checks the new full telemetry file's lines: the column header first, then rows of as many columns,
    // whose telemetry steps go forward, with the player's scoring.
    void CheckFullTelemetryLines(const std::vector<std::string>& lines) {
        const std::vector<std::string> header = lines.empty() ? std::vector<std::string>() : Values(lines[0]);
        Check(
            header.size() > 300 && header[0] == "t" && header[1] == "telemetry.mID",
            "its first line is the column header (" + std::to_string(header.size()) + " columns)"
        );
        Check(lines.size() > 50, "it has rows (" + std::to_string(lines.size()) + " lines)");

        const size_t elapsed = ColumnOf(header, "telemetry.mElapsedTime");
        const size_t player = ColumnOf(header, "scoring.mIsPlayer");
        bool sameColumns = true, forward = true, scoring = true;
        double last = -1;

        for (size_t i = 1; i < lines.size(); i++) {
            const std::vector<std::string> values = Values(lines[i]);

            if (values.size() != header.size() || elapsed >= header.size() || player >= header.size()) {
                sameColumns = false;
                continue;
            }

            const double step = atof(values[elapsed].c_str());
            forward = forward && step >= last;
            last = step;
            scoring = scoring && values[player] == "1";
        }

        Check(sameColumns, "...each row with a value for each column");
        Check(forward, "...the telemetry steps going forward");
        Check(scoring, "...and the player's scoring in each row");
    }

    // Checks the full telemetry that VR Mirror's Debug wrote while the fake LMU ran: one new file, with its
    // path in OBS's log and its lines as CheckFullTelemetryLines says. Of it and `seeded` older files, the
    // newest 10 are left.
    void CheckFullTelemetry(const Case& c, const std::string& log, int seeded) {
        const std::vector<std::wstring> files = TimedFiles(c.traces, L"full_telemetry", L".csv");
        std::vector<std::wstring> made;

        for (const std::wstring& file : files) {
            if (file.compare(0, 23, L"full_telemetry_20260101") != 0) {
                made.push_back(file);
            }
        }

        Check(made.size() == 1, "one new full telemetry file (" + std::to_string(made.size()) + ")");

        if (made.size() != 1) {
            return;
        }

        Check(
            log.find("full telemetry: ") != std::string::npos
                && log.find(Narrow(made[0])) != std::string::npos,
            "OBS's log shows its path"
        );
        Check(log.find("full telemetry closed: ") != std::string::npos, "...and its end");
        Check(
            log.find("fields that it doesn't write") == std::string::npos,
            "...and no field of LMU's left out"
        );
        CheckFullTelemetryLines(Lines(c.traces / made[0]));

        Check(
            files.size() == kKept,
            std::to_string(kKept) + " full telemetry files left (" + std::to_string(files.size()) + ")"
        );

        const int firstKept = seeded + 1 - kKept;
        bool oldestGone = true, newestStay = true;

        for (int i = 0; i < seeded; i++) {
            const bool exists = Exists(c.traces / (SeedStem(L"full_telemetry", i) + L"_lmu.csv"));
            oldestGone = oldestGone && (i >= firstKept || !exists);
            newestStay = newestStay && (i < firstKept || exists);
        }

        Check(oldestGone && newestStay, "the oldest are the ones gone");
        CheckOthersStay(c.traces, {L"full_telemetry_notes.txt", L"full_telemetry.csv"});
    }

    void CheckNoFullTelemetry(const Case& c, const std::string& why) {
        Check(TimedFiles(c.traces, L"full_telemetry", L".csv").empty(), "no full telemetry, " + why);
    }

    bool RunObsCase(const ObsCopy& obs, const Case& c, const ObsRun& run, std::string* log) {
        std::string error;
        const bool ran = RunObs(obs, run, log, &error);
        Touch(c.dir / "obs.log", log->c_str());
        Check(ran, ran ? "OBS ran and closed" : "OBS ran: " + error);
        Check(log->find("[simoptix_vr_mirror] loaded") != std::string::npos, "VR Mirror loaded");
        Check(log->find("[simoptix_overlays] loaded") != std::string::npos, "Overlays loaded");
        return ran;
    }

    void NoGame(const ObsCopy& obs, const fs::path& out) {
        printf("no_game\n");
        const Case c = MakeCase(out, "no_game");

        for (int i = 0; i < kOlder; i++) {
            Touch(
                c.simoptix
                / (SeedStem(L"obs", i) + (i % 2 ? L"_c0000005_vr_mirror.dmp" : L"_c0000005_overlays.dmp"))
            );
        }

        Touch(c.simoptix / L"obs_crash.dmp");

        ObsRun run;
        run.sources = {"simoptix_pimax_mirror", "simoptix_openxr_mirror"};
        run.localAppData = c.appData;
        run.environment = FakePvrEnvironment(FakePvrScenario(c, 1e6));
        std::string log;
        RunObsCase(obs, c, run, &log);

        Check(TimedFiles(c.traces, L"trace", L".csv").empty(), "no frame trace while no game runs");
        Check(TracesLogged(log).empty(), "OBS's log names no frame trace");
        CheckSetupLogged(log, "Pimax session", false);
        CheckSetupLogged(log, "OpenXR layer", false);

        const std::vector<std::wstring> dumps = TimedFiles(c.simoptix, L"obs", L".dmp");
        Check(
            dumps.size() == kKept - 2,
            "the newest " + std::to_string(kKept - 2) + " crash dumps left (" + std::to_string(dumps.size())
                + ")"
        );
        Check(
            !dumps.empty() && dumps.front().compare(0, 19, SeedStem(L"obs", kOlder - kKept + 2)) == 0,
            "the oldest left is the right one"
        );
        CheckOthersStay(c.simoptix, {L"obs_crash.dmp"});
    }

    void PimaxGame(const ObsCopy& obs, const fs::path& repo, const fs::path& out) {
        printf("pimax_game\n");
        const Case c = MakeCase(out, "pimax_game");
        SeedTraces(c, kOlder);
        SeedFullTelemetry(c, kOlder);
        const FakeLmu lmu(repo);

        ObsRun run;
        run.sources = {"simoptix_pimax_mirror", "simoptix_gmeter_overlay"};
        run.localAppData = c.appData;
        run.environment = FakePvrEnvironment(FakePvrScenario(c, 0));
        run.holdUntilLogged = kTraceLogged;
        run.holdMs = 14000;  // long enough for the first 10 s of stats to be written
        run.recordTo = c.dir / "recordings";
        std::error_code ec;
        fs::remove_all(run.recordTo, ec);
        fs::create_directories(run.recordTo, ec);
        std::string log;

        if (!RunObsCase(obs, c, run, &log)) {
            return;
        }

        CheckSetupLogged(log, "Pimax session", true);
        CheckStatsInTrace(c, log);
        CheckNewTrace(c, log, L"_pimax.csv");
        CheckTracesKept(c, kOlder);
        CheckRecordingNotes(run.recordTo, "Pimax session");
        CheckMeterLogged(log);

        if (!lmu.Built()) {
            Skip("the full telemetry: lmu_fake.exe isn't built (no LMU headers)");
            return;
        }

        CheckFullTelemetry(c, log, kOlder);
    }

    // Runs the Pimax source and a G-meter with the fake runtime's game and Debug off while OBS records, and
    // the fake LMU. It checks that the recording gets no notes file and that no frame trace and no full
    // telemetry are written. It also checks that OBS's log has no settings, no eye and no line of either
    // plugin or the telemetry except the versions, because the plugins write those lines only with Debug
    // on.
    void NoDebug(const ObsCopy& obs, const fs::path& repo, const fs::path& out) {
        printf("no_debug\n");
        const Case c = MakeCase(out, "no_debug");
        const FakeLmu lmu(repo);

        ObsRun run;
        run.sources = {"simoptix_pimax_mirror", "simoptix_gmeter_overlay"};
        run.debug = false;
        run.holdMs = 12000;  // long enough for the source to run for more than 10 s
        run.localAppData = c.appData;
        run.environment = FakePvrEnvironment(FakePvrScenario(c, 0));
        run.recordTo = c.dir / "recordings";
        std::error_code ec;
        fs::remove_all(run.recordTo, ec);
        fs::create_directories(run.recordTo, ec);
        std::string log;

        if (!RunObsCase(obs, c, run, &log)) {
            return;
        }

        std::vector<fs::path> recordings, notes;

        for (const fs::directory_entry& entry : fs::directory_iterator(run.recordTo, ec)) {
            const std::string name = entry.path().filename().string();
            const bool isNotes = name.size() > 13 && name.compare(name.size() - 13, 13, ".simoptix.txt") == 0;
            (isNotes ? notes : recordings).push_back(entry.path());
        }

        Check(recordings.size() == 1, "one recording (" + std::to_string(recordings.size()) + ")");
        Check(notes.empty(), "no notes file beside it, with Debug off");
        Check(TimedFiles(c.traces, L"trace", L".csv").empty(), "no frame trace, with Debug off");
        Check(log.find("settings (") == std::string::npos, "no settings in OBS's log, with Debug off");
        Check(log.find("eye (") == std::string::npos, "no eye in OBS's log, with Debug off");
        CheckOnlyVersionLogged(log, "[simoptix_vr_mirror] ", "VR Mirror");
        CheckOnlyVersionLogged(log, "[simoptix_overlays] ", "Overlays");
        Check(log.find("telemetry: ") == std::string::npos, "no telemetry line, with Debug off");

        if (lmu.Built()) {
            CheckNoFullTelemetry(c, "with Debug off");
        }
    }

    // Runs the Pimax source with Debug off and a G-meter with Debug on, with the fake runtime's game and the
    // fake LMU. It checks that the telemetry reader connects to the fake LMU, and that no full telemetry is
    // written, because only a VR Mirror source with Debug on asks for it.
    void MeterDebug(const ObsCopy& obs, const fs::path& repo, const fs::path& out) {
        printf("meter_debug\n");
        const Case c = MakeCase(out, "meter_debug");
        const FakeLmu lmu(repo);

        if (!lmu.Built()) {
            Skip("the full telemetry: lmu_fake.exe isn't built (no LMU headers)");
            return;
        }

        ObsRun run;
        run.sources = {"simoptix_pimax_mirror", "simoptix_gmeter_overlay"};
        run.debugOff = {"simoptix_pimax_mirror"};
        run.localAppData = c.appData;
        run.environment = FakePvrEnvironment(FakePvrScenario(c, 0));
        run.holdUntilLogged = kLmuConnected;
        run.holdMs = 3000;
        std::string log;

        if (!RunObsCase(obs, c, run, &log)) {
            return;
        }

        Check(log.find(kLmuConnected) != std::string::npos, "the telemetry reader connected to the fake LMU");
        CheckNoFullTelemetry(c, "with only the G-meter's Debug on");
    }

    // Runs the Coach Overlay with the fake LMU's laps (its corner scripts from 14 s before lap 1), until the
    // overlay has logged 3 zone passes: by then lap 2 has started, and the reader has saved the corner
    // reference that lap 1 found. It checks that the reader logged a new reference for the fake's car and
    // track, and that its file is written beside an older reference of another car and track, which stays.
    void CoachReference(const ObsCopy& obs, const fs::path& repo, const fs::path& out) {
        printf("coach_reference\n");
        const Case c = MakeCase(out, "coach_reference");
        const fs::path references = c.simoptix / "references";
        std::error_code ec;
        fs::create_directories(references, ec);
        Touch(references / L"corner_reference_other car at other track.bin");
        Touch(references / L"corner_reference_notes.txt");
        const FakeLmu lmu(repo, L"90 --corners --start 113");

        if (!lmu.Built()) {
            Skip("the corner reference: lmu_fake.exe isn't built (no LMU headers)");
            return;
        }

        ObsRun run;
        run.sources = {"simoptix_coach_overlay"};
        run.localAppData = c.appData;
        run.holdUntilLogged = kZonePass;
        run.holdUntilTimes = 3;
        run.holdUntilMs = 75000;
        run.holdMs = 2000;
        std::string log;

        if (!RunObsCase(obs, c, run, &log)) {
            return;
        }

        Check(
            log.find("telemetry: corner reference for lmu_fake car at lmu_fake: new") != std::string::npos,
            "the reader logged a new corner reference for the fake's car and track"
        );
        Check(
            fs::file_size(references / L"corner_reference_lmu_fake car at lmu_fake.bin", ec) > 0 && !ec,
            "the corner reference of the fake's car and track is written"
        );
        CheckOthersStay(
            references,
            {L"corner_reference_other car at other track.bin", L"corner_reference_notes.txt"}
        );
    }

    // Returns the lines of the newest layer log that the test didn't create beforehand.
    std::vector<std::string> NewestLayerLog(const Case& c) {
        const std::vector<std::wstring> logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log");

        if (logs.empty() || logs.back().compare(0, 28, L"openxr_frame_source_20260101") == 0) {
            return {};
        }

        return Lines(c.simoptix / logs.back());
    }

    // Runs the fake OpenXR game, with the layer's own log in this case's %LOCALAPPDATA%, and OBS with `run`'s
    // sources meanwhile. The fake game starts before OBS and runs until OBS has closed. Returns false if OBS
    // didn't run, and records the reason as a failed check.
    bool
    RunOpenXrCase(const ObsCopy& obs, const fs::path& repo, const Case& c, ObsRun run, std::string* log) {
        const fs::path scenario = c.dir / "fake_openxr.cfg";
        const std::wstring stopEvent = L"Local\\SimOptix.LocalFilesE2E.Stop."
                                       + std::to_wstring(GetCurrentProcessId()) + L"."
                                       + c.dir.filename().wstring();
        // A quarter of the default image's sides: the test checks files, not speed, and on a machine
        // with no graphics card the full-size image left the layer's copies pending (at about 4 fps).
        const std::string text = "log=" + (c.dir / "fake_openxr.log").string() + "\nstop_event="
                                 + Narrow(stopEvent) + "\nwidth=1271\nheight=1042\nlayer_log=1\nlog_burst="
                                 + std::to_string(kBurstLines) + "\n";
        Touch(scenario, text.c_str());
        FakeGameProcess game;

        if (!LaunchFakeGame(
                c.dir,
                repo / "vr_mirror" / "e2e" / "bin" / "fake_openxr.exe",
                scenario,
                stopEvent,
                &game,
                {L"LOCALAPPDATA=" + c.appData.wstring()}
            )) {
            Check(false, "the fake game (fake_openxr.exe) started");
            StopFakeGame(game);
            return false;
        }

        run.localAppData = c.appData;
        run.environment = FakePvrEnvironment(FakePvrScenario(c, 1e6));
        const bool ran = RunObsCase(obs, c, run, log);
        StopFakeGame(game);
        return ran;
    }

    // Checks in the fake OpenXR game's log that VR Mirror copied the layer's frames and that the layer timed
    // the frames for the performance overlay, which shows that both sources read the layer even when
    // neither of them logged anything.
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

        Check(copied > 0, "VR Mirror read the layer's frames (" + std::to_string(copied) + " copied)");
        Check(timed > 0, "the performance overlay read their times (" + std::to_string(timed) + " timed)");
    }

    // Checks the layer's log after VR Mirror (reading eye `eye`, with Debug `mirrorDebug`) and the
    // performance overlay (with Debug `overlayDebug`) read the layer. With both Debug settings off, there is
    // no log. Otherwise there is one log, with the line that each reader with Debug on logs when it connects.
    // The layer discards its lines while only readers with Debug off are connected, and the order in which
    // the readers connect varies, so the load line is certain to be the first line only when both have Debug
    // on.
    void CheckLayerLog(const Case& c, int eye, bool mirrorDebug, bool overlayDebug) {
        const size_t logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log").size();

        if (!mirrorDebug && !overlayDebug) {
            Check(logs == 0, "no layer log, with both readers' Debug off (" + std::to_string(logs) + ")");
            return;
        }

        const std::vector<std::string> lines = NewestLayerLog(c);
        Check(logs == 1 && !lines.empty(), "one layer log (" + std::to_string(logs) + ")");

        if (mirrorDebug && overlayDebug) {
            Check(
                !lines.empty() && lines[0].find("loaded into process") != std::string::npos,
                "...starting with the load line"
            );
        }

        if (mirrorDebug) {
            const std::string reads = std::string("frame source: VR Mirror reads the ")
                                      + openxr_share::EyeName(eye) + " eye";
            Check(HasLine(lines, reads.c_str()), "...with \"" + reads + "\"");

            // The fake game logs kBurstLines lines from each of its 4 burst threads at once, when VR
            // Mirror connects with Debug on (FakeOpenXrLayer::StartLog).
            int burst = 0;
            for (const std::string& line : lines) {
                burst += line.find("log burst: thread ") != std::string::npos ? 1 : 0;
            }

            Check(
                burst == 4 * kBurstLines,
                "...with every line that four threads logged at once (" + std::to_string(burst) + " of "
                    + std::to_string(4 * kBurstLines) + ")"
            );
            Check(!HasLine(lines, "skipped so far"), "...and no line skipped");
        }

        if (overlayDebug) {
            Check(
                HasLine(lines, "frame timing: SimOptix reads the game's frame times"),
                "...with the performance overlay reading their times"
            );
        }
    }

    // Checks that OBS's log has the performance overlay's lines when `debug` is true, and only its version
    // line when `debug` is false.
    void CheckPerformanceLogged(const std::string& log, bool debug) {
        if (!debug) {
            CheckOnlyVersionLogged(log, "[simoptix_overlays] ", "Overlays");
            return;
        }

        Check(
            log.find("[simoptix_overlays] Performance Overlay: drawn at ") != std::string::npos
                && log.find("[simoptix_overlays] performance: reading the game's frame times")
                       != std::string::npos,
            "OBS's log has the performance overlay's lines, with Debug on"
        );
    }

    // Runs the OpenXR source on eye `eye` (0 left, 1 right) and a performance overlay with the fake OpenXR
    // game, with VR Mirror's Debug set to `mirrorDebug` and the overlay's to `overlayDebug`. It checks that
    // each plugin logs according to its own Debug setting, and that the layer writes its log while either
    // source has Debug on. When VR Mirror has Debug on, the settings, the eye read and the eye's geometry are
    // logged, the layer's log says that VR Mirror reads that eye, and one new trace (_ticks and _openxr) has
    // rows, as in pimax_game. Of the new trace and 10 older traces, the newest 10 are left. When VR Mirror
    // has Debug off, no trace is written.
    void OpenXrCase(
        const ObsCopy& obs,
        const fs::path& repo,
        const fs::path& out,
        const char* name,
        int eye,
        bool mirrorDebug,
        bool overlayDebug
    ) {
        printf("%s\n", name);
        const Case c = MakeCase(out, name);

        if (mirrorDebug) {
            SeedTraces(c, kKept);
        }

        ObsRun run;
        run.sources = {"simoptix_openxr_mirror", "simoptix_performance_overlay"};
        run.openXrEye = eye;
        run.debug = mirrorDebug || overlayDebug;

        if (!mirrorDebug) {
            run.debugOff.push_back("simoptix_openxr_mirror");
        }

        if (!overlayDebug) {
            run.debugOff.push_back("simoptix_performance_overlay");
        }

        if (mirrorDebug) {
            run.holdUntilLogged = kTraceLogged;
        } else {
            run.holdMs = 8000;  // long enough for both sources to read the layer
        }

        std::string log;

        if (!RunOpenXrCase(obs, repo, c, run, &log)) {
            return;
        }

        if (mirrorDebug) {
            const std::string read = std::string("reading its ") + openxr_share::EyeName(eye) + " eye";
            CheckSetupLogged(log, "OpenXR layer", true);
            Check(log.find(read) != std::string::npos, "...and the eye it reads (\"" + read + "\")");
            CheckNewTrace(c, log, L"_openxr.csv");
            CheckTracesKept(c, kKept);
        } else {
            Check(TimedFiles(c.traces, L"trace", L".csv").empty(), "no frame trace, with Debug off");
            CheckOnlyVersionLogged(log, "[simoptix_vr_mirror] ", "VR Mirror");
        }

        CheckPerformanceLogged(log, overlayDebug);
        CheckSourcesRead(c);
        CheckLayerLog(c, eye, mirrorDebug, overlayDebug);
    }

    // Runs the fake game with the layer in it, with `appData` as its %LOCALAPPDATA% and the game's `option`
    // (L"--handshake", L"--wrong-name" or L"" for none).
    bool RunLayerGame(const fs::path& repo, const fs::path& appData, const wchar_t* option) {
        const fs::path exe = repo / "vr_mirror" / "e2e" / "bin" / "fake_layer_game" / "Le Mans Ultimate.exe";
        const fs::path layer = repo / "vr_mirror" / "frame_sources" / "openxr" / "bin"
                               / "XR_APILAYER_SIMOPTIX_frame_source.dll";
        std::wstring environment = EnvironmentWith({L"LOCALAPPDATA=" + appData.wstring()});
        std::wstring command = L"\"" + exe.wstring() + L"\" \"" + layer.wstring() + L"\" " + option;
        STARTUPINFOW startup = {sizeof(startup)};
        PROCESS_INFORMATION process = {};

        const BOOL started = CreateProcessW(
            exe.c_str(),
            command.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_UNICODE_ENVIRONMENT,
            environment.data(),
            exe.parent_path().c_str(),
            &startup,
            &process
        );

        if (!started) {
            return false;
        }

        const UniqueHandle processHandle(process.hProcess);
        const UniqueHandle threadHandle(process.hThread);
        DWORD code = 1;

        if (WaitForSingleObject(processHandle.Get(), 10000) != WAIT_OBJECT_0) {
            TerminateProcess(processHandle.Get(), 1);
        } else {
            GetExitCodeProcess(processHandle.Get(), &code);
        }

        return code == 0;
    }

    void Layer(const fs::path& repo, const fs::path& out) {
        printf("layer\n");
        const Case c = MakeCase(out, "layer");
        const std::vector<const wchar_t*> fixedNames = {
            L"openxr_frame_source.log",
            L"openxr_frame_source.prev.log",
            L"openxr_frame_source_loads.log",
        };

        for (int i = 0; i < kOlder; i++) {
            Touch(c.simoptix / (SeedStem(L"openxr_frame_source", i) + L".log"));
        }

        for (const wchar_t* name : fixedNames) {
            Touch(c.simoptix / name);
        }

        // No VR Mirror source reads the frames, so no reader has Debug on, and the layer keeps its lines
        // buffered.
        Check(RunLayerGame(repo, c.appData, L"--handshake"), "the layer loaded and accepted the handshake");
        size_t logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log").size();
        Check(
            logs == kOlder,
            "no new log and none deleted, with no VR Mirror's Debug (" + std::to_string(logs) + " logs)"
        );

        Sleep(kNewSecondMs);
        Check(RunLayerGame(repo, c.appData, L""), "the layer loaded (no handshake)");
        logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log").size();
        Check(logs == kOlder, "...nor with no handshake (" + std::to_string(logs) + " logs)");

        // The layer writes a failure even when no reader has Debug on, and creates the log file for it.
        Sleep(kNewSecondMs);
        Check(
            RunLayerGame(repo, c.appData, L"--wrong-name"),
            "the layer refused a handshake for another layer"
        );
        const std::vector<std::string> lines = NewestLayerLog(c);
        Check(
            !lines.empty()
                && lines[0].find("handshake refused: the layer name doesn't match") != std::string::npos,
            "a new log, starting with the refusal"
        );
        Check(!HasLine(lines, "loaded into process"), "...and without the lines Debug holds back");
        logs = TimedFiles(c.simoptix, L"openxr_frame_source", L".log").size();
        Check(logs == kKept, std::to_string(kKept) + " logs left (" + std::to_string(logs) + ")");
        Check(
            !Exists(c.simoptix / (SeedStem(L"openxr_frame_source", kOlder - kKept) + L".log"))
                && Exists(c.simoptix / (SeedStem(L"openxr_frame_source", kOlder - kKept + 1) + L".log")),
            "the oldest are the ones gone"
        );
        CheckOthersStay(c.simoptix, fixedNames);
    }

    // Older logs of this second and the next ones: the layer's new log takes a name of its own beside them.
    void SameSecond(const fs::path& repo, const fs::path& out) {
        printf("same_second\n");
        const Case c = MakeCase(out, "same_second");
        std::vector<std::wstring> seeded;

        for (int i = 0; i < kSameSeconds; i++) {
            seeded.push_back(StemFromNow(L"openxr_frame_source", i) + L".log");
            Touch(c.simoptix / seeded.back());
        }

        Check(
            RunLayerGame(repo, c.appData, L"--wrong-name"),
            "the layer refused a handshake for another layer"
        );

        bool older = true;

        for (const std::wstring& file : seeded) {
            const std::vector<std::string> lines = Lines(c.simoptix / file);
            older = older && lines.size() == 1 && lines[0] == "older";
        }

        Check(older, "the older logs of the same seconds are as they were");

        std::vector<std::wstring> made;

        for (const std::wstring& file : TimedFiles(c.simoptix, L"openxr_frame_source", L".log")) {
            if (!Contains(seeded, file)) {
                made.push_back(file);
            }
        }

        Check(made.size() == 1, "one new log (" + std::to_string(made.size()) + ")");

        if (made.size() != 1) {
            return;
        }

        const std::wstring second = made[0].substr(0, wcslen(L"openxr_frame_source_20260101_000000"));
        Check(
            Contains(seeded, second + L".log") && made[0] == second + L"-2.log",
            "...named after an older log's second, with the number 2 (" + Narrow(made[0]) + ")"
        );

        const std::vector<std::string> lines = Lines(c.simoptix / made[0]);
        Check(
            !lines.empty()
                && lines[0].find("handshake refused: the layer name doesn't match") != std::string::npos,
            "...starting with the refusal"
        );
    }

}

int wmain() {
    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave OBS or the fake game running\n");
    }

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const fs::path repo = fs::path(self).parent_path().parent_path().parent_path().parent_path();
    const fs::path out = repo / "vr_mirror" / "e2e" / "out" / "local_files";

    if (IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) {
        printf("close OBS and LMU first\n");
        return 2;
    }

    std::error_code ec;
    fs::remove_all(out, ec);
    fs::create_directories(out, ec);

    ObsCopy obs;
    std::string error;

    const fs::path fakeRuntime = repo / "vr_mirror" / "e2e" / "bin" / "libPVRClient64.dll";

    if (!PrepareObs(repo, out, {fakeRuntime}, &obs, &error)) {
        printf("%s\n", error.c_str());
        return 2;
    }

    NoGame(obs, out);
    PimaxGame(obs, repo, out);
    NoDebug(obs, repo, out);
    MeterDebug(obs, repo, out);
    CoachReference(obs, repo, out);
    OpenXrCase(obs, repo, out, "openxr_game", 1, true, true);
    OpenXrCase(obs, repo, out, "openxr_no_debug", 0, false, false);
    OpenXrCase(obs, repo, out, "openxr_overlay_debug", 0, false, true);
    OpenXrCase(obs, repo, out, "openxr_mirror_debug", 0, true, false);
    Layer(repo, out);
    SameSecond(repo, out);

    printf(
        "%s (%d failed). The runs' files: %ls\n",
        g_failures ? "FAILED" : "passed",
        g_failures,
        out.c_str()
    );
    return g_failures ? 1 : 0;
}
