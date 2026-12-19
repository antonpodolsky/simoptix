// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// coach_e2e: the Coach Overlay end to end, in the real, built Overlays plugin, through its real telemetry
// path. OBS (shared\e2e\private_obs.h) shows the Coach Overlay with Debug on. Once the telemetry reader
// waits for a game, the fake LMU (lmu_fake.exe --corners) publishes the corner scripts on LMU's interface
// (shared\telemetry\games\lmu\fake\corner_scripts.cpp, which has what the car does in each): one made-up
// corner for each verdict, a rear that breaks away, two lifts that do not count as a corner, two lifts that
// are one corner, and a chicane at full throttle. Then 3 laps of a track with 3 corners, for the corner
// reference: in lap 2 the second corner is slower, in lap 3 faster.
// The overlay writes each corner to OBS's log once its verdict is final. The test checks each line against
// kExpected, below: the corner's number, the finding and the action, and that the lifts that do not count
// as a corner have no number. The overlay also writes each zone pass (CheckPasses, below). Its Voice has a
// voice: only lap 2's slower pass gets a voice line, and the speech program speaks it (CheckVoice). After the
// run, the test reads the reference file that the reader saved in OBS's private %LOCALAPPDATA%: 3 zones, each
// with a best pass. A second run of OBS, without the fake LMU, checks the sample that a voice speaks when the
// user selects it (voice_picks.h).
//
// The fake LMU is built only with LMU's headers. Needs OBS installed, OBS and LMU closed, and the tests' copy
// of the voice model, which speech_e2e downloads (speech_model.h). Takes about five minutes (the first run
// longer: it copies OBS).
//
// With --scripts it makes the same checks without OBS or the fake LMU, in less than a second: it runs the
// scripts through the corner analysis as the fake LMU publishes them and the reader converts them, and
// writes each closed corner, each zone pass and each voice line as the overlay does. For writing a script:
// the run in OBS is too slow for each try. It also checks that the voice's lexicons have each word that a
// voice line can have (CheckWords).
//
// Usage: coach_e2e.exe [--scripts], from anywhere. It works in overlays\e2e\out\coach\.
#include <windows.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "overlays/coach/coach_view.h"
#include "overlays/coach/coach_voice.h"
#include "overlays/e2e/speech_model.h"
#include "shared/e2e/child_processes.h"
#include "shared/e2e/private_obs.h"
#include "shared/telemetry/analyses/car_analyses.h"
#include "shared/telemetry/games/lmu/fake/corner_scripts.h"
#include "shared/telemetry/games/lmu/lmu_convert.h"
#include "shared/telemetry/reference_file.h"
#include "shared/unique_handle.h"
#include "voice_picks.h"

namespace {

    // What the overlay must log for each corner script, in the scripts' order. corner_scripts.cpp has what
    // the car does in each script, under the same name.
    struct Expected {
        const char* script;
        bool counts;  // the script is a corner, which gets the next number
        // The finding as logged, without its share, and the action ("" for none).
        const char* finding;
        const char* action;
        float minTime;  // the corner's time, seconds, at least (0: any)
    };

    constexpr Expected kExpected[] = {
        {"at the limit", true, "At the limit", "", 0},
        {"spare grip under braking", true, "Spare grip under braking", "Brake harder and shorter", 0},
        {"spare grip on entry", true, "Spare grip on entry", "Turn in earlier, carry more speed", 0},
        {"a short lift", false, "", "", 0},
        {"understeer on entry", true, "Understeer on entry", "Less lock: the front is scrubbing", 0},
        {"spare grip on exit", true, "Spare grip on exit", "Full throttle sooner", 0},
        {"understeer on exit, braking", true, "Understeer on exit", "Brake off before the slowest point", 0},
        {"understeer on exit", true, "Understeer on exit", "Rotate the car, then full throttle", 0},
        {"low G", false, "", "", 0},
        {"front slide on entry", true, "Front slide on entry", "Turn in slower, with less lock", 0},
        {"front slide on exit", true, "Front slide on exit", "Less lock before the throttle", 0},
        {"rear slide under braking", true, "Rear slide under braking", "Release the brake more slowly", 0},
        {"rear slide on exit", true, "Rear slide on exit", "Less throttle, later", 0},
        {"rear breaks away on exit", true, "Rear slide on exit", "Less throttle, later", 0},
        {"off road on exit", true, "Off road on exit", "Less entry speed, or a later apex", 0},
        {"two lifts, one corner", true, "At the limit", "", 4.5f},
        {"chicane at full throttle", true, "At the limit", "", 5.5f},
        {"lap 1: first corner", true, "At the limit", "", 0},
        {"lap 1: second corner", true, "At the limit", "", 0},
        {"lap 1: third corner", true, "At the limit", "", 0},
        {"lap 2: first corner", true, "At the limit", "", 0},
        {"lap 2: second corner, slower", true, "At the limit", "", 0},
        {"lap 2: third corner", true, "At the limit", "", 0},
        {"lap 3: first corner", true, "At the limit", "", 0},
        {"lap 3: second corner, faster", true, "At the limit", "", 0},
        {"lap 3: third corner", true, "At the limit", "", 0},
    };

    // The laps' zones: one for each corner. Each lap passes through each zone once.
    constexpr unsigned kZones = 3, kLaps = 3;
    // The second corner's pass in lap 2 (3 m/s slower at its slowest point) loses at least this, s, and the
    // one in lap 3 (3 m/s faster) gains at least this.
    constexpr double kMinLost = 0.05;

    constexpr const char* kWaiting = "telemetry: waiting for a game";
    constexpr const char* kCorner = "Coach Overlay: corner ";
    constexpr const char* kPass = "Coach Overlay: zone ";
    constexpr const char* kVoice = "Coach Overlay: voice: ";
    constexpr const char* kSpeechReady = "Coach Overlay: speech: ready";
    constexpr const char* kSpoken = "Coach Overlay: speech: spoken";
    constexpr const char* kSpeechFailed = "Coach Overlay: speech failed";

    // The fake LMU runs this much longer than its scripts, and OBS holds this much longer for the last
    // corner (the reader looks for a game once a second, and the corner closes 1.5 s after full throttle).
    constexpr double kAfterS = 15;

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

    // The fake LMU, started by Start and ended by its destruction.
    class FakeLmu {
    public:
        explicit FakeLmu(fs::path exe) : exe_(std::move(exe)) {}

        FakeLmu(const FakeLmu&) = delete;
        FakeLmu& operator=(const FakeLmu&) = delete;

        ~FakeLmu() {
            if (process_) {
                TerminateProcess(process_.Get(), 0);
                WaitForSingleObject(process_.Get(), 5000);
            }
        }

        // Publishes the corner scripts for `seconds`, its output into `output`. False if it didn't start, or
        // ended at once (LMU's interface is already there).
        bool Start(double seconds, const fs::path& output) {
            std::wstring command = L"\"" + exe_.wstring() + L"\" "
                                   + std::to_wstring(static_cast<int>(seconds)) + L" --corners";
            SECURITY_ATTRIBUTES inherit = {sizeof(inherit), nullptr, TRUE};
            const UniqueHandle file(CreateFileW(
                output.c_str(),
                GENERIC_WRITE,
                FILE_SHARE_READ,
                &inherit,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr
            ));
            STARTUPINFOW startup = {sizeof(startup)};
            startup.dwFlags = STARTF_USESTDHANDLES;
            startup.hStdOutput = startup.hStdError = file.Get();
            PROCESS_INFORMATION process = {};

            if (!CreateProcessW(
                    exe_.c_str(),
                    command.data(),
                    nullptr,
                    nullptr,
                    TRUE,
                    CREATE_NO_WINDOW,
                    nullptr,
                    exe_.parent_path().c_str(),
                    &startup,
                    &process
                )) {
                return false;
            }

            process_.Reset(process.hProcess);
            CloseHandle(process.hThread);
            return WaitForSingleObject(process_.Get(), 500) == WAIT_TIMEOUT;
        }

    private:
        fs::path exe_;
        UniqueHandle process_;
    };

    // One line that the overlay logged: its corner's number, time and verdict.
    struct Logged {
        unsigned corner = 0;
        double time = 0;
        std::string verdict;
        std::string line;
    };

    // The lines in `log` from `text` on, in their order.
    std::vector<std::string> ReadLines(const std::string& log, const char* text) {
        std::vector<std::string> out;

        for (size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            const size_t end = log.find('\n', at);
            std::string line = log.substr(at, end == std::string::npos ? std::string::npos : end - at);
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) {
                line.pop_back();
            }
            out.push_back(line);
        }

        return out;
    }

    // The overlay's corner lines in `log`, in their order.
    std::vector<Logged> ReadCorners(const std::string& log) {
        std::vector<Logged> out;

        for (const std::string& line : ReadLines(log, kCorner)) {
            Logged l;
            l.line = line;

            // "Coach Overlay: corner 3: 4.15 s, under 0.69 s, over 0.00 s: Spare grip on entry, 17 %: ..."
            const char* p = l.line.c_str() + strlen(kCorner);
            char* next = nullptr;
            l.corner = static_cast<unsigned>(strtoul(p, &next, 10));
            if (next && next[0] == ':' && next[1] == ' ') {
                l.time = strtod(next + 2, &next);
            }
            const size_t over = l.line.find("over ");
            const size_t verdict = over == std::string::npos ? over : l.line.find(": ", over);
            if (verdict != std::string::npos) {
                l.verdict = l.line.substr(verdict + 2);
            }
            out.push_back(l);
        }

        return out;
    }

    // Whether `verdict`, as logged, is the expected one: its finding and stage, a share, and its action.
    bool Matches(const std::string& verdict, const Expected& e) {
        const std::string want = e.finding;

        if (*e.action == 0) {
            return verdict == want;
        }

        const std::string action = std::string(": ") + e.action;
        return verdict.compare(0, want.size() + 2, want + ", ") == 0 && verdict.size() > action.size()
               && verdict.compare(verdict.size() - action.size(), action.size(), action) == 0;
    }

    // The corners that the overlay must log, in their order.
    std::vector<const Expected*> ExpectedCorners() {
        std::vector<const Expected*> corners;
        for (const Expected& e : kExpected) {
            if (e.counts) {
                corners.push_back(&e);
            }
        }
        return corners;
    }

    // Whether kExpected has a row for each script, in the scripts' order.
    bool CheckTable() {
        bool same = std::size(kExpected) == CornerScriptCount();
        for (size_t i = 0; same && i < CornerScriptCount(); i++) {
            same = strcmp(kExpected[i].script, CornerScriptName(i)) == 0;
        }
        Check(same, "kExpected has a row for each corner script, in their order");
        return same;
    }

    // Checks the corner lines in `log` against kExpected.
    void CheckCorners(const std::string& log) {
        const std::vector<const Expected*> corners = ExpectedCorners();
        const std::vector<Logged> logged = ReadCorners(log);
        Check(
            logged.size() == corners.size(),
            "the overlay logged " + std::to_string(logged.size()) + " corners, of "
                + std::to_string(corners.size()) + " (the lifts that do not count as a corner have no number)"
        );

        for (size_t k = 0; k < corners.size(); k++) {
            const Expected& e = *corners[k];
            const unsigned number = static_cast<unsigned>(k + 1);
            const Logged* l = nullptr;

            for (const Logged& x : logged) {
                if (x.corner == number) {
                    l = l ? l : &x;
                }
            }

            if (!l) {
                Check(false, std::string(e.script) + ": no corner " + std::to_string(number) + " in the log");
                continue;
            }

            bool ok = Matches(l->verdict, e);
            std::string what = std::string(e.script) + ": " + l->line;

            if (e.minTime > 0) {
                ok = ok && l->time >= e.minTime;
                char text[64];
                snprintf(text, sizeof(text), " (time at least %.1f s)", e.minTime);
                what += text;
            }

            Check(ok, what);
        }
    }

    // One zone pass that the overlay logged.
    struct LoggedPass {
        unsigned zone = 0;
        bool compared = false, best = false;
        double lost = 0, slowerApex = 0;  // s, and km/h
        std::string line;
    };

    // Checks the zone pass lines in `log`: each zone passed once a lap. The first lap has no best pass to
    // compare with. In lap 2 the second zone loses time, with a lower slowest speed, and in lap 3 it gains
    // time and is the best pass.
    void CheckPasses(const std::string& log) {
        std::vector<LoggedPass> passes;

        for (const std::string& line : ReadLines(log, kPass)) {
            // "Coach Overlay: zone 7: 21.06 s, +0.15 s (entry ...), ..., slowest speed +3.1 km/h lower, ..."
            LoggedPass p;
            p.line = line;
            p.zone = static_cast<unsigned>(strtoul(line.c_str() + strlen(kPass), nullptr, 10));
            p.compared = line.find("the first pass") == std::string::npos;
            p.best = line.find("the best pass") != std::string::npos;
            const size_t lost = line.find(" s, ");
            const size_t apex = line.find("slowest speed ");
            if (p.compared && lost != std::string::npos && apex != std::string::npos) {
                p.lost = strtod(line.c_str() + lost + 4, nullptr);
                p.slowerApex = strtod(line.c_str() + apex + strlen("slowest speed "), nullptr);
            }
            passes.push_back(p);
        }

        Check(
            passes.size() == kZones * kLaps,
            "the overlay logged " + std::to_string(passes.size()) + " zone passes, of "
                + std::to_string(kZones * kLaps) + " (" + std::to_string(kZones) + " zones, "
                + std::to_string(kLaps) + " laps)"
        );

        for (size_t i = 0; i < passes.size() && i < kZones * kLaps; i++) {
            const LoggedPass& p = passes[i];
            const unsigned lap = static_cast<unsigned>(i / kZones + 1),
                           zone = static_cast<unsigned>(i % kZones + 1);
            bool ok = p.zone == zone && p.compared == (lap > 1);
            std::string what = "lap " + std::to_string(lap) + ", zone " + std::to_string(zone);

            if (lap == 2 && zone == 2) {
                ok = ok && p.lost >= kMinLost && p.slowerApex >= 5 && !p.best;
                what += ", slower";
            } else if (lap == 3 && zone == 2) {
                ok = ok && p.lost <= -kMinLost && p.slowerApex <= -5 && p.best;
                what += ", faster and the best pass";
            }

            Check(ok, what + ": " + p.line);
        }
    }

    // Checks the voice lines in `log`. The overlay writes each one after the line of its zone pass. Only the
    // slower pass, the second zone in lap 2, gets one, with a lower slowest speed as its cause. `inObs`: the
    // speech program was also ready, spoke the line to its end, and logged no failure.
    void CheckVoice(const std::string& log, bool inObs) {
        const unsigned slower = kZones + 2;  // the slower pass's number in the log, from 1
        unsigned passes = 0, lines = 0;

        for (size_t start = 0; start < log.size();) {
            size_t end = log.find('\n', start);
            end = end == std::string::npos ? log.size() : end;
            std::string line = log.substr(start, end - start);
            start = end + 1;
            while (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            const size_t voice = line.find(kVoice);
            if (line.find(kPass) != std::string::npos) {
                passes++;
            } else if (voice != std::string::npos) {
                const std::string text = line.substr(voice);
                lines++;
                Check(
                    passes == slower && text.find("kilometres an hour lower") != std::string::npos
                        && text.find("not spoken") == std::string::npos,
                    "a voice line after zone pass " + std::to_string(passes) + ", for pass "
                        + std::to_string(slower) + " (lap 2, zone 2), with its slowest speed: " + text
                );
            }
        }

        Check(lines == 1, "voice lines that the overlay wrote: " + std::to_string(lines) + ", of 1");

        if (inObs) {
            Check(log.find(kSpeechReady) != std::string::npos, "the speech program was ready");
            Check(ReadLines(log, kSpoken).size() == 1, "the speech program spoke the line to its end");
            Check(log.find(kSpeechFailed) == std::string::npos, "no failure of the speech");
        }
    }

    // Adds the words of a lexicon to `words`: the first word of each of its lines, in lower case. False if
    // the file can't be read.
    bool ReadLexicon(const fs::path& path, std::set<std::string>* words) {
        std::ifstream file(path, std::ios::binary);
        std::string line;

        while (std::getline(file, line)) {
            words->insert(line.substr(0, line.find(' ')));
        }

        return file.eof();
    }

    // Adds the words of a voice line to `words`, as sherpa-onnx looks for them: in lower case, without the
    // punctuation.
    void AddWords(const char* line, std::set<std::string>* words) {
        std::string word;

        for (const char* c = line;; c++) {
            if (std::isalnum(static_cast<unsigned char>(*c)) || *c == '\'') {
                word += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
                continue;
            }

            if (!word.empty()) {
                words->insert(word);
                word.clear();
            }

            if (*c == 0) {
                return;
            }
        }
    }

    // Checks that each accent's lexicons (the model's, and the coach's own beside the speech program) have
    // each word that a voice line can have: every reason with every number, and every action. The speech
    // program leaves a word out that is in no lexicon.
    void CheckWords(const fs::path& repo) {
        std::set<std::string> spoken;
        size_t longest = 0;

        for (int number = 1; number <= 1000; number++) {
            const float value = static_cast<float>(number);
            ZonePass passes[4] = {};

            for (ZonePass& pass : passes) {
                pass.compared = true;
                pass.lost = value / 10;
            }

            passes[0].lostEntry = passes[2].lostEntry = value / 10;
            passes[1].lostExit = passes[3].lostExit = value / 10;
            passes[0].brakeEarlier = value;
            passes[1].throttleLater = value;
            passes[2].slowerApex = passes[3].slowerApex = value / 3.6f;

            for (const ZonePass& pass : passes) {
                for (int action = 0; action <= static_cast<int>(CornerAction::kLessEntrySpeed); action++) {
                    CornerData corner = {};
                    corner.action = static_cast<CornerAction>(action);
                    char line[kVoiceLineSize];

                    if (VoiceLine(pass, &corner, line, sizeof(line))) {
                        longest = std::max(longest, strlen(line));
                        AddWords(line, &spoken);
                    }
                }
            }
        }

        Check(
            longest > 0 && longest + 1 < kVoiceLineSize,
            "the longest voice line has " + std::to_string(longest) + " characters, of "
                + std::to_string(kVoiceLineSize - 2) + " at most"
        );

        for (const std::string accent : {"us", "gb"}) {
            std::set<std::string> known;
            const bool read = ReadLexicon(SpeechModelCopy(repo) / ("lexicon-" + accent + "-en.txt"), &known)
                              && ReadLexicon(
                                  repo / "overlays" / "speech" / ("coach_lexicon_" + accent + ".txt"),
                                  &known
                              );

            if (!read) {
                Check(false, "the " + accent + " lexicon was read (run speech_e2e first: it downloads it)");
                continue;
            }

            std::string missing;

            for (const std::string& word : spoken) {
                missing += known.count(word) ? "" : " " + word;
            }

            Check(
                missing.empty(),
                "the " + accent + " lexicons have the voice lines' " + std::to_string(spoken.size())
                    + " words" + (missing.empty() ? "" : ", except:" + missing)
            );
        }
    }

    // Reads the reference that the reader saved for the scripts' car and track, in `localAppData`: 3 zones,
    // each with a best pass.
    void CheckReferenceFile(const fs::path& localAppData) {
        SetEnvironmentVariableW(L"LOCALAPPDATA", localAppData.c_str());
        const auto track = std::make_unique<CornerReference::Track>();  // about 160 kB: not on the stack
        const bool read = LoadReference(kScriptCar, kScriptTrack, track.get());
        unsigned best = 0;

        for (uint32_t i = 0; i < track->zoneCount; i++) {
            best += track->zones[i].hasBest ? 1 : 0;
        }

        Check(
            read && track->zoneCount == kZones && best == kZones,
            std::string("the reference file of ") + kScriptCar + " at " + kScriptTrack + ": "
                + (read ? std::to_string(track->zoneCount) + " zones, " + std::to_string(best)
                              + " with a best pass"
                        : "not read")
        );
    }

    // The scripts through the corner analysis, without OBS: each sample as the fake LMU publishes it
    // (lmu_fake.cpp, PublishStep) and the reader converts it (lmu_convert.h), 100 a second, with the lap
    // distance 5 times a second. Returns the closed corners', the zone passes' and the voice lines as the
    // overlay logs them (coach_source.cpp, LogCorner, LogPass and SpeakPass).
    std::string RunScripts() {
        constexpr double kG = 9.80665, kPi = 3.14159265358979323846;
        // On past the line after the last lap, where no zone pass may come (CheckPasses).
        const double end = kScriptLeadS + CornerScriptStart(CornerScriptCount()) + kAfterS;
        const auto analyses = std::make_unique<CarAnalyses>();  // about 1 MB: not on the stack
        unsigned logged = 0, lastPass = 0;
        double lapDistance = 0;
        std::string log;

        for (int i = 0; i * 0.01 < end; i++) {
            const double t = i * 0.01;
            const ScriptSample s = CornerScriptsAt(t);
            CarSample car = {};
            car.t = t;
            car.session = 1;
            car.accel = CarVectorFromLmu(s.car.lateralG * kG, 0, s.car.longitudinalG * kG);
            car.velocity = CarVectorFromLmu(0, 0, -s.car.speed);
            car.throttle = static_cast<float>(s.car.throttle);
            car.brake = static_cast<float>(s.car.brake);
            car.steering = static_cast<float>(s.car.steering);
            car.lap = s.lap;
            car.lapStart = s.lapStart;
            if (i % 20 == 0) {
                lapDistance = s.lapDistance;
            }
            car.lapDistance = static_cast<float>(lapDistance);
            car.trackLength = static_cast<float>(s.trackLength);

            for (int w = 0; w < 4; w++) {
                const double slip = (w < 2 ? s.car.frontSlip : s.car.rearSlip) * kPi / 180;
                car.wheels[w] = CarWheelFromLmu(
                    -s.car.speed,
                    -s.car.speed * std::tan(slip),
                    s.offRoad ? 2 : 0
                );
            }

            const CornerData c = analyses->Step(car, kTelemetryCorner).corner;
            if (c.closed && c.corner != logged) {
                logged = c.corner;
                char verdict[96], line[192];
                VerdictText(c, verdict, sizeof(verdict));
                snprintf(
                    line,
                    sizeof(line),
                    "%s%u: %.2f s, under %.2f s, over %.2f s: %s\n",
                    kCorner,
                    c.corner,
                    c.time,
                    c.under,
                    c.over,
                    verdict
                );
                log += line;
            }

            if (c.pass.count != lastPass) {
                lastPass = c.pass.count;
                char text[192], voice[kVoiceLineSize];
                PassText(c.pass, text, sizeof(text));
                log += std::string("Coach Overlay: ") + text + "\n";
                if (VoiceLine(c.pass, c.ended ? &c : nullptr, voice, sizeof(voice))) {
                    log += std::string(kVoice) + voice + "\n";
                }
            }
        }

        return log;
    }

}

int wmain(int argc, wchar_t** argv) {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    const fs::path repo = fs::path(self).parent_path().parent_path().parent_path().parent_path();

    if (argc > 1 && wcscmp(argv[1], L"--scripts") == 0) {
        printf("the corner scripts through the corner analysis, without OBS\n");
        if (CheckTable()) {
            const std::string log = RunScripts();
            CheckCorners(log);
            CheckPasses(log);
            CheckVoice(log, false);
            CheckWords(repo);
        }
        printf("%s (%d failed)\n", g_failures ? "FAILED" : "passed", g_failures);
        return g_failures ? 1 : 0;
    }

    if (!EndChildrenWithThisProcess()) {
        printf("warning: a run stopped midway may leave OBS or a fake running\n");
    }

    const fs::path out = repo / "overlays" / "e2e" / "out" / "coach";
    const fs::path fakeExe = repo / "shared" / "telemetry" / "games" / "lmu" / "fake" / "lmu_fake.exe";

    std::error_code ec;

    if (!CheckTable()) {
        return 1;
    }

    if (!fs::exists(fakeExe, ec)) {
        printf("lmu_fake.exe isn't built (it needs LMU's headers): no test\n");
        return 2;
    }

    if (IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) {
        printf("close OBS and LMU first\n");
        return 2;
    }

    fs::remove_all(out, ec);
    fs::create_directories(out, ec);

    ObsCopy obs;
    std::string error;

    if (!PrepareObs(repo, out, {}, &obs, &error)) {
        printf("%s\n", error.c_str());
        return 2;
    }

    const std::vector<const Expected*> corners = ExpectedCorners();
    const double scriptsS = kScriptLeadS + CornerScriptStart(CornerScriptCount());
    printf(
        "the Coach Overlay, %zu scripts, %zu of them corners (%.0f s)\n",
        CornerScriptCount(),
        corners.size(),
        scriptsS
    );

    FakeLmu fake(fakeExe);
    bool fakeStarted = false;

    ObsRun run;
    run.sources = {"simoptix_coach_overlay"};
    run.coachVoice = "af_heart";  // it speaks one line, on the default audio device
    run.localAppData = out / "appdata";

    if (!LinkSpeechModel(SpeechModelCopy(repo), run.localAppData)) {
        printf("no voice model: run speech_e2e first, which downloads it\n");
        return 2;
    }

    // The scripts start once the reader waits for a game, so that no corner goes by before.
    run.cues.push_back({kWaiting, [&] {
                            fakeStarted = fake.Start(scriptsS + kAfterS, out / "lmu_fake.out");
                        }});
    // The last zone pass ends at the line after the last corner.
    run.holdUntilLogged = kPass;
    run.holdUntilTimes = kZones * kLaps;
    run.holdUntilMs = static_cast<DWORD>((scriptsS + kAfterS) * 1000);
    // Then long enough for the first zone of the lap after the last, whose pass must not come
    // (CheckPasses).
    run.holdMs = 10000;

    std::string log;
    const bool ran = RunObs(obs, run, &log, &error);
    std::ofstream(out / "obs.log", std::ios::binary) << log;

    Check(ran, ran ? "OBS ran and closed" : "OBS ran: " + error);
    Check(fakeStarted, "the fake LMU started once the reader waited for a game");

    CheckCorners(log);
    CheckPasses(log);
    CheckVoice(log, true);
    CheckReferenceFile(run.localAppData);

    const fs::path script = repo / "overlays" / "e2e" / "coach_e2e" / "pick_voices.lua";
    g_failures += CheckVoicePicks(obs, script, run.localAppData, out / "obs_voice_picks.log");

    printf(
        "%s (%d failed). The run's files: %ls\n",
        g_failures ? "FAILED" : "passed",
        g_failures,
        out.c_str()
    );
    return g_failures ? 1 : 0;
}
