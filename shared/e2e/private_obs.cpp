// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "shared/e2e/private_obs.h"

#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <fstream>
#include <map>
#include <sstream>

#include "shared/e2e/obs_names.h"
#include "shared/e2e/test_processes.h"
#include "shared/unique_handle.h"

namespace {

    constexpr const char* kName = "SimOptixE2E";  // the profile and the scene collection
    constexpr DWORD kStartMs = 30000;
    constexpr DWORD kCloseMs = 30000;

    // What OBS shows for each source id, as the plugins name them.
    const char* DisplayName(const std::string& id) {
        if (id == kPimaxMirror) {
            return "SimOptix: Pimax Mirror";
        }

        if (id == kOpenXrMirror) {
            return "SimOptix: OpenXR Mirror";
        }

        if (id == kGMeterOverlay) {
            return "SimOptix: G-Meter Overlay";
        }

        if (id == kPerformanceOverlay) {
            return "SimOptix: Performance Overlay";
        }

        if (id == kCoachOverlay) {
            return "SimOptix: Coach Overlay";
        }

        return id.c_str();
    }

    // Returns whether source `id` has Debug on in `run`.
    bool DebugOf(const ObsRun& run, const std::string& id) {
        return run.debug && std::find(run.debugOff.begin(), run.debugOff.end(), id) == run.debugOff.end();
    }

    std::string Uuid(int i) {
        char uuid[40];
        snprintf(uuid, sizeof(uuid), "00000000-0000-4000-8000-%012d", i);
        return uuid;
    }

    bool Write(const fs::path& path, const std::string& text) {
        std::ofstream file(path, std::ios::binary);
        file << text;
        return file.good();
    }

    fs::path SceneCollectionPath(const fs::path& dir) {
        return dir / "config" / "obs-studio" / "basic" / "scenes" / (std::string(kName) + ".json");
    }

    std::string Read(const fs::path& path) {
        std::ifstream file(path, std::ios::binary);
        std::stringstream text;
        text << file.rdbuf();
        return text.str();
    }

    // A source as the scene collection holds it: its name, its type's id and its settings (JSON).
    struct SceneSource {
        std::string name, type, settings;
        int64_t syncNs = 0;
    };

    // One source in the scene's list of items, and in the collection's list of sources.
    void AddSource(int id, const SceneSource& source, std::string* items, std::string* list) {
        const std::string& name = source.name;
        *items += std::string(id > 1 ? "," : "") + "{\"name\":\"" + name + "\",\"source_uuid\":\"" + Uuid(id)
                  + "\",\"visible\":true,\"locked\":false,\"id\":" + std::to_string(id)
                  + ",\"pos\":{\"x\":0.0,\"y\":0.0},\"scale\":{\"x\":1.0,\"y\":1.0},\"rot\":0.0,\"align\":5}";
        *list += ",{\"name\":\"" + name + "\",\"uuid\":\"" + Uuid(id) + "\",\"id\":\"" + source.type
                 + "\",\"versioned_id\":\"" + source.type + "\",\"enabled\":true,\"sync\":"
                 + std::to_string(source.syncNs) + ",\"settings\":" + source.settings + "}";
    }

    // Returns a scene collection that shows each source of `run` at the canvas's top left, with Debug on or
    // off as `run` says, Instant smoothing (no output delay), race auto-record off, the OpenXR source on
    // the eye `run` says, and the Coach Overlay's Voice as `run` says. It adds Desktop Audio if `run` asks
    // for it.
    std::string SceneCollection(const ObsRun& run) {
        std::string items, list;
        int id = 0;

        for (const std::string& source : run.sources) {
            const std::string eye = source == kOpenXrMirror ? ",\"eye\":" + std::to_string(run.openXrEye)
                                                            : "";

            const std::string voice = source == kCoachOverlay && run.coachVoice ? ",\"voice\":true" : "";

            const SceneSource shown = {
                DisplayName(source),
                source,
                std::string("{\"debug\":") + (DebugOf(run, source) ? "true" : "false")
                    + ",\"stabilization_method\":1,\"auto_record\":false" + eye + voice + "}"
            };

            AddSource(++id, shown, &items, &list);
        }

        if (run.desktopAudio) {
            AddSource(
                ++id,
                {"Desktop Audio",
                 "wasapi_output_capture",
                 "{\"device_id\":\"default\"}",
                 run.desktopAudioSyncNs},
                &items,
                &list
            );
        }

        return std::string("{\"name\":\"") + kName
               + "\",\"current_scene\":\"Scene\",\"current_program_scene\":\"Scene\","
                 "\"scene_order\":[{\"name\":\"Scene\"}],\"sources\":[{\"name\":\"Scene\",\"uuid\":\""
               + Uuid(0) + "\",\"id\":\"scene\",\"versioned_id\":\"scene\",\"enabled\":true,\"settings\":{"
               + "\"id_counter\":" + std::to_string(id) + ",\"custom_size\":false,\"items\":[" + items + "]}}"
               + list + "]}";
    }

    // Returns OBS's recording settings: a short MKV in `recordTo`, if set, with the software encoder, which
    // every machine has.
    std::string RecordingSettings(const fs::path& recordTo) {
        if (recordTo.empty()) {
            return "";
        }

        // Forward slashes, as in the paths that OBS writes, because OBS's settings file reads a backslash
        // as an escape character.
        return "[SimpleOutput]\r\nFilePath=" + recordTo.generic_string()
               + "\r\nRecFormat2=mkv\r\nRecQuality=Stream\r\nStreamEncoder=x264\r\n";
    }

    // Writes OBS's settings for one run: no first-run questions, no question on closing while OBS records, a
    // 1280x720 canvas at 60 fps, the recording settings and the scene.
    bool WriteSettings(const fs::path& dir, const ObsRun& run) {
        const fs::path config = dir / "config" / "obs-studio";
        const fs::path profile = config / "basic" / "profiles" / kName;
        const fs::path scenes = config / "basic" / "scenes";
        std::error_code ec;
        fs::remove_all(dir / "config", ec);
        fs::create_directories(profile, ec);
        fs::create_directories(scenes, ec);

        const std::string name = kName;
        const bool written = Write(
                                 config / "global.ini",
                                 "[General]\r\nLastVersion=537001986\r\n"
                             )  // 32.2.2: no "what's new"
                             && Write(
                                 config / "user.ini",
                                 "[General]\r\nFirstRun=true\r\nConfirmOnExit=false\r\n[Basic]\r\nProfile="
                                     + name + "\r\nProfileDir=" + name + "\r\nSceneCollection=" + name
                                     + "\r\nSceneCollectionFile=" + name + ".json\r\n"
                             )
                             && Write(
                                 profile / "basic.ini",
                                 "[General]\r\nName=" + name
                                     + "\r\n[Video]\r\nBaseCX=1280\r\nBaseCY=720\r\nOutputCX="
                                       "1280\r\nOutputCY=720\r\nFPSType=0\r\n"
                                       "FPSCommon=60\r\n[Output]\r\nMode=Simple\r\n"
                                     + RecordingSettings(run.recordTo)
                             )
                             && Write(SceneCollectionPath(dir), SceneCollection(run));

        return written;
    }

    struct WindowSearch {
        DWORD pid;
        HWND found;
    };

    // OBS's main window: visible, with a title that starts with "OBS".
    HWND MainWindowOf(DWORD pid) {
        WindowSearch search = {pid, nullptr};

        EnumWindows(
            [](HWND hwnd, LPARAM param) -> BOOL {
                WindowSearch* s = reinterpret_cast<WindowSearch*>(param);
                DWORD owner = 0;
                GetWindowThreadProcessId(hwnd, &owner);
                wchar_t title[16] = {};
                GetWindowTextW(hwnd, title, 16);

                if (owner == s->pid && IsWindowVisible(hwnd) && wcsncmp(title, L"OBS", 3) == 0) {
                    s->found = hwnd;
                    return FALSE;
                }

                return TRUE;
            },
            reinterpret_cast<LPARAM>(&search)
        );

        return search.found;
    }

    size_t Count(const std::string& text, const char* what) {
        size_t n = 0;

        for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
            n++;
        }

        return n;
    }

    // The newest log in the portable OBS's logs folder, as text.
    std::string NewestLog(const fs::path& dir) {
        const fs::path logs = dir / "config" / "obs-studio" / "logs";
        std::error_code ec;
        fs::path newest;

        for (const fs::directory_entry& entry : fs::directory_iterator(logs, ec)) {
            if (newest.empty() || entry.path().filename() > newest.filename()) {
                newest = entry.path();
            }
        }

        return newest.empty() ? std::string() : Read(newest);
    }

    bool CopyFileTo(const fs::path& from, const fs::path& to, std::string* error) {
        std::error_code ec;
        fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);

        if (ec) {
            *error = "could not copy " + from.string() + ": " + ec.message() + " (build it first)";
            return false;
        }

        return true;
    }

}

std::wstring EnvironmentWith(const std::vector<std::wstring>& set) {
    std::map<std::wstring, std::wstring> variables;  // by upper-case name, as Windows compares them

    auto add = [&](const std::wstring& entry) {
        const size_t equals = entry.find(L'=', 1);  // names like "=C:" start with '='
        std::wstring key = entry.substr(0, equals);
        std::transform(key.begin(), key.end(), key.begin(), towupper);
        variables[key] = entry;
    };

    wchar_t* const block = GetEnvironmentStringsW();

    for (const wchar_t* e = block; *e; e += wcslen(e) + 1) {
        add(e);
    }

    FreeEnvironmentStringsW(block);

    for (const std::wstring& entry : set) {
        add(entry);
    }

    std::wstring environment;

    for (const auto& variable : variables) {
        environment += variable.second + L'\0';
    }

    return environment + L'\0';
}

fs::path RepoFolder() {
    wchar_t self[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, self, MAX_PATH);

    if (length == 0 || length == MAX_PATH) {
        return {};
    }

    return fs::path(self).parent_path().parent_path().parent_path().parent_path();
}

bool IsReadyForObs(std::string* error) {
    if (RepoFolder().empty()) {
        *error = "Windows did not return this program's path";
        return false;
    }

    if (IsRunning(L"obs64.exe") || IsRunning(L"Le Mans Ultimate.exe")) {
        *error = "close OBS and LMU first";
        return false;
    }

    return true;
}

bool MakeEmptyFolder(const fs::path& folder, std::string* error) {
    std::error_code ec;
    fs::remove_all(folder, ec);

    if (!ec) {
        fs::create_directories(folder, ec);
    }

    if (ec) {
        *error = "could not empty " + folder.string() + ": " + ec.message();
        return false;
    }

    return true;
}

bool PrepareObs(
    const fs::path& repo,
    const fs::path& out,
    const std::vector<fs::path>& besideObs,
    ObsCopy* obs,
    std::string* error
) {
    wchar_t installed[MAX_PATH] = L"C:\\Program Files\\obs-studio";
    GetEnvironmentVariableW(L"OBS_DIR", installed, MAX_PATH);  // keeps the default if unset
    obs->dir = repo / "shared" / "e2e" / "out" / "obs_portable";
    obs->plugins = out / "plugins";
    obs->pluginData = out / "plugin_data";
    std::error_code ec;

    if (!fs::exists(obs->dir / "bin" / "64bit" / "obs64.exe", ec)) {
        if (!fs::exists(fs::path(installed) / "bin" / "64bit" / "obs64.exe", ec)) {
            *error = "no OBS in " + fs::path(installed).string() + " (OBS_DIR names another)";
            return false;
        }

        // Copied whole under another name first, so a copy cut short is never taken for a finished one.
        printf("copying OBS from %ls to %ls (once)\n", installed, obs->dir.c_str());
        const fs::path partial = obs->dir.wstring() + L".partial";
        fs::remove_all(partial, ec);
        fs::create_directories(obs->dir.parent_path(), ec);  // a new checkout has no out folder yet
        fs::copy(installed, partial, fs::copy_options::recursive, ec);

        if (ec) {
            *error = "could not copy OBS: " + ec.message();
            return false;
        }

        fs::rename(partial, obs->dir, ec);

        if (ec) {
            *error = "could not rename the OBS copy: " + ec.message();
            return false;
        }
    }

    fs::create_directories(obs->plugins, ec);

    // Copies each plugin's data folder, which holds its sources' icons, as an install has it.
    for (const char* plugin : {"simoptix_vr_mirror", "simoptix_overlays"}) {
        const fs::path from = repo / (plugin == std::string("simoptix_vr_mirror") ? "vr_mirror" : "overlays")
                              / "obs_plugin" / "data";
        fs::remove_all(obs->pluginData / plugin, ec);
        fs::create_directories(obs->pluginData / plugin, ec);
        fs::copy(from, obs->pluginData / plugin, fs::copy_options::recursive, ec);

        if (ec) {
            *error = "could not copy " + from.string() + ": " + ec.message();
            return false;
        }
    }

    for (const fs::path& file : besideObs) {
        if (!CopyFileTo(file, obs->dir / "bin" / "64bit" / file.filename(), error)) {
            return false;
        }
    }

    return CopyFileTo(
               repo / "vr_mirror" / "obs_plugin" / "bin" / "simoptix_vr_mirror.dll",
               obs->plugins / "simoptix_vr_mirror.dll",
               error
           )
           && CopyFileTo(
               repo / "overlays" / "obs_plugin" / "bin" / "simoptix_overlays.dll",
               obs->plugins / "simoptix_overlays.dll",
               error
           );
}

bool RunObs(const ObsCopy& obs, const ObsRun& run, std::string* log, std::string* error) {
    if (!WriteSettings(obs.dir, run)) {
        *error = "could not write OBS's settings";
        return false;
    }

    const fs::path bin = obs.dir / "bin" / "64bit";
    const fs::path exe = bin / "obs64.exe";

    std::vector<std::wstring> set = {
        L"LOCALAPPDATA=" + run.localAppData.wstring(),
        L"OBS_PLUGINS_PATH=" + obs.plugins.wstring(),
        L"OBS_PLUGINS_DATA_PATH=" + obs.pluginData.wstring(),
    };

    set.insert(set.end(), run.environment.begin(), run.environment.end());
    std::wstring environment = EnvironmentWith(set);

    std::wstring
        command = L"\"" + exe.wstring()
                  + L"\" --portable --disable-shutdown-check --disable-updater --disable-missing-files-check";

    if (!run.recordTo.empty()) {
        command += L" --startrecording";
    }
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
        bin.c_str(),
        &startup,
        &process
    );

    if (!started) {
        *error = "OBS didn't start: " + std::to_string(GetLastError());
        return false;
    }

    const UniqueHandle processHandle(process.hProcess);
    const UniqueHandle threadHandle(process.hThread);

    // Each VR Mirror source with Debug on logs "started (source shown)" once its frame source runs (an
    // overlay has no such line). With Debug off, the source logs nothing, so the test can only wait for
    // OBS's window to appear.
    size_t mirrors = 0;

    for (const std::string& id : run.sources) {
        const bool mirror = id == kPimaxMirror || id == kOpenXrMirror;
        mirrors += mirror && DebugOf(run, id) ? 1 : 0;
    }

    bool sourcesStarted = false;

    for (DWORD waited = 0; waited < kStartMs && !sourcesStarted; waited += 250) {
        Sleep(250);
        sourcesStarted = MainWindowOf(process.dwProcessId) != nullptr
                         && Count(NewestLog(obs.dir), "started (source shown)") >= mirrors;
    }

    if (sourcesStarted && !run.holdUntilLogged.empty()) {
        std::vector<bool> cued(run.cues.size(), false);

        for (DWORD waited = 0; waited < run.holdUntilMs; waited += 250) {
            const std::string newest = NewestLog(obs.dir);

            for (size_t i = 0; i < run.cues.size(); i++) {
                if (!cued[i] && Count(newest, run.cues[i].text.c_str()) > 0) {
                    cued[i] = true;
                    run.cues[i].then();
                }
            }

            if (Count(newest, run.holdUntilLogged.c_str()) >= run.holdUntilTimes) {
                break;
            }

            Sleep(250);
        }
    }

    if (sourcesStarted) {
        Sleep(run.holdMs);
    }

    const HWND window = MainWindowOf(process.dwProcessId);

    if (window) {
        PostMessageW(window, WM_CLOSE, 0, 0);
    }

    const bool closed = window && WaitForSingleObject(processHandle.Get(), kCloseMs) == WAIT_OBJECT_0;

    if (!closed) {
        TerminateProcess(processHandle.Get(), 1);
        WaitForSingleObject(processHandle.Get(), kCloseMs);
    }

    *log = NewestLog(obs.dir);

    if (!sourcesStarted) {
        *error = "the sources didn't start within 30 s";
        return false;
    }

    if (!closed) {
        *error = "OBS didn't close within 30 s, and was ended";
        return false;
    }

    return true;
}

void KeepObsLog(const fs::path& dir, const std::string& log) {
    (void)Write(dir / "obs.log", log);  // no test reads the file
}

std::string SavedSceneCollection(const ObsCopy& obs) {
    return Read(SceneCollectionPath(obs.dir));
}
