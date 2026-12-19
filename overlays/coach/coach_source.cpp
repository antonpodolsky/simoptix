// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// SimOptix: Coach Overlay: an OBS source that shows, for each corner, the time the car was under and over
// its grip, and after the corner what happened and what to do (coach_view.h). It computes nothing from the
// telemetry: the corner, its moments and its verdict are the telemetry's corner data
// (shared\telemetry\telemetry_data.h, CornerData), which the reader computes for every user. The demo
// lap's corners come from the same analysis (demo_telemetry.h). It keeps the rated moments of the last
// 2 minutes for its trace. Only holds telemetry while the source is shown.
//
// Its properties hold the theme, Chrono or OLED (coach_theme.h), the demo lap's button, Voice and Debug.
// With a voice chosen, it speaks a line for each zone pass (coach_voice.h) through the speech program
// (speech_client.h). When the user selects a voice, it speaks a sample line with it. With Debug on, it
// writes each corner to OBS's log once its verdict is final: its times and its verdict, and each line that
// it speaks. Always drawn at the size it is shown on the canvas (overlay_box.h). In OBS it is 208 x 133, its
// size on a 1080-pixel canvas: two thirds of the design's 312 x 200 box, which it scales into that size. A
// new one starts at the right, below the performance overlay, with its bezel's right edge in line with the
// G-meter's rim.
//
// OBS calls Create, the properties' callbacks and Destroy on its UI thread, or on a thread of its own, and
// Update on its graphics thread, before the source's tick.

#include <graphics/vec2.h>
#include <obs-module.h>

#include <atomic>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "coach_theme.h"
#include "coach_view.h"
#include "coach_voice.h"
#include "meter_draw.h"
#include "overlay_box.h"
#include "shared/guarded.h"
#include "shared/log.h"
#include "shared/source_icon.h"
#include "shared/telemetry/demo_telemetry.h"
#include "shared/telemetry/qpc_clock.h"
#include "shared/telemetry/telemetry.h"
#include "shared/telemetry/telemetry_data.h"
#include "speech_client.h"

namespace {

    // The data that the overlay reads: the corner.
    constexpr TelemetryNeeds kCoachNeeds = kTelemetryCorner;

    // Its size on a 1080-pixel canvas: two thirds of the design's box (whose design pixels are canvas pixels
    // there), 208 x 133.33, its height rounded down to OBS's whole pixels.
    constexpr float kSize = 2.0f / 3;
    constexpr uint32_t kLayoutWidth = 208, kLayoutHeight = 133;

    // Its place on a 1080-pixel canvas: the bezel (at (40, 40) in the design's box, 232 wide) 47 px from the
    // right edge, as the performance overlay's, and 10 px below the performance overlay's bezel (68 high at
    // 2/3, 42 from the top). Pixels.
    constexpr float kBezelRight = 272 * kSize, kBezelTop = 40 * kSize;
    constexpr float kRimFromRight = 47, kTopFromTop = 42 + 68 * kSize + 10;

    // The Voice setting's values: no voice, or one of the speech program's (overlays\speech\kokoro_voices.h).
    // "" is an older scene's Voice, which was a checkbox.
    constexpr const char* kVoiceOff = "off";

    struct OfferedVoice {
        const char* name;
        const char* label;
    };

    constexpr OfferedVoice kOfferedVoices[] = {
        {"af_heart", "Heart (American, female)"},
        {"af_bella", "Bella (American, female)"},
        {"am_michael", "Michael (American, male)"},
        {"am_fenrir", "Fenrir (American, male)"},
        {"bf_emma", "Emma (British, female)"},
        {"bm_george", "George (British, male)"},
        {"bm_fable", "Fable (British, male)"},
    };

    struct CoachOverlay {
        obs_source_t* source = nullptr;
        std::atomic<bool> wanted{false};
        std::atomic<int> choice{static_cast<int>(CoachThemeChoice::kChrono)};  // set from the settings
        // the demo lap instead of the game: set by the properties button, not saved
        std::atomic<bool> demo{false};
        // The overlay's Debug setting. The overlay's callbacks use it as their log gate flag
        // (ScopedLogGate, shared\log.h). While the overlay uses the telemetry, the telemetry reader logs too
        // if this is true.
        std::atomic<bool> debug{false};
        // Whether the Voice setting has a voice. With one, the speech program runs, and the overlay speaks a
        // line for each zone pass (coach_voice.h).
        std::atomic<bool> voice{false};
        std::wstring speechProgram;   // its path, or "" if the plugin's data folder has none
        std::mutex pickedMutex;       // held briefly, for the one below
        std::string pickedVoice;      // the voice that the user has just selected (PickVoice), or ""
        SpeechClient speech{&debug};  // its thread reads `debug`, so it is declared after it
        OverlayBox box{kLayoutWidth, kLayoutHeight, "Coach Overlay"};

        // Graphics thread.
        bool started = false;    // the overlay holds the telemetry (Telemetry::Acquire)
        bool heldDebug = false;  // the value that it last passed to Telemetry::SetDebug
        bool demoRunning = false;
        DemoTelemetry demoTelemetry;
        std::vector<CarData> samples = std::vector<CarData>(Telemetry::kRing);  // a buffer for each read
        double lastSample = 0;                                                  // the newest sample read
        CornerData corner{};                                                    // the newest corner data
        bool passKnown = false;  // the overlay has read a sample's zone pass: a new count is a new pass
        unsigned lastPass = 0;   // the zone pass that the overlay read last (ZonePass::count)
        // The zone pass that ended after the newest corner ended, if `passed`: its time goes in the verdict.
        bool passed = false;
        ZonePass pass{};
        unsigned loggedSession = 0, loggedCorner = 0;  // the last corner written to the log
        CoachHistory history;
        CoachView view;
        CoachTheme theme;
        MeterBatch batch;           // everything drawn this frame, uploaded once
        std::vector<float> shapes;  // drawing buffer, kept across frames
    };

    CoachThemeChoice ThemeOf(obs_data_t* settings) {
        return strcmp(obs_data_get_string(settings, "theme"), "oled") == 0 ? CoachThemeChoice::kOled
                                                                           : CoachThemeChoice::kChrono;
    }

    vec2 DefaultPosition(uint32_t canvasW, uint32_t canvasH) {
        const float k = canvasH / 1080.0f;
        vec2 pos;
        vec2_set(&pos, canvasW - (kRimFromRight + kBezelRight) * k, (kTopFromTop - kBezelTop) * k);
        return pos;
    }

    // Screen pixels per design pixel, at the height it is drawn at: its 133 px in OBS hold 133 / kSize
    // design pixels.
    float DesignScale(int drawHeight) {
        return drawHeight * kSize / kLayoutHeight;
    }

    // With a voice, speaks the line for a zone pass that has just ended (coach_voice.h), and writes it to
    // the log. `corner`: the corner data with the pass's ended corner, or null.
    void SpeakPass(CoachOverlay* o, const ZonePass& pass, const CornerData* corner) {
        char line[kVoiceLineSize];

        if (!o->voice || !VoiceLine(pass, corner, line, sizeof(line))) {
            return;
        }

        const bool said = o->speech.Say(line);
        CoreLog("Coach Overlay: voice: %s%s", line, said ? "" : " (not spoken)");
    }

    // Writes a closed corner (its verdict final) to the log: its number, times and verdict.
    void LogCorner(const CornerData& c) {
        char verdict[96];
        VerdictText(c, verdict, sizeof(verdict));
        CoreLog(
            "Coach Overlay: corner %u: %.2f s, under %.2f s, over %.2f s: %s",
            c.corner,
            c.time,
            c.under,
            c.over,
            verdict
        );
    }

    // Writes a zone pass to the log, as PassText has it.
    void LogPass(const ZonePass& p) {
        char text[192];
        PassText(p, text, sizeof(text));
        CoreLog("Coach Overlay: %s", text);
    }

    // Reads the samples since the last read: keeps each rated moment and the newest corner data.
    void ReadCorner(CoachOverlay* o, double now) {
        const bool demo = o->demo;

        // The demo starting or stopping starts afresh, with only telemetry newer than the switch.
        if (demo != o->demoRunning) {
            o->demoRunning = demo;
            o->lastSample = now;
            o->demoTelemetry.Start(now);
            o->corner = {};
            o->loggedCorner = 0;
            o->passKnown = false;
            o->passed = false;
            o->history = CoachHistory();
            CoreLog("Coach Overlay: demo %s", demo ? "started" : "stopped");
        }

        CarData* samples = o->samples.data();
        const size_t max = o->samples.size();
        const size_t count = demo ? o->demoTelemetry.Since(o->lastSample, now, kCoachNeeds, samples, max)
                                  : Telemetry::Since(o->lastSample, now, samples, max);

        for (size_t i = 0; i < count; i++) {
            const CarData& data = samples[i];
            o->lastSample = data.sample.t;

            // A sample from before the reader computed the corner (the overlay has just appeared) has none.
            if (!(data.computed & kTelemetryCorner)) {
                continue;
            }

            // A new corner hides the last one's pass. A pass that ends after the corner's end goes with it.
            if (data.corner.corner != o->corner.corner) {
                o->passed = false;
            }
            o->corner = data.corner;
            if (!o->passKnown) {
                // A pass from before the overlay read the telemetry isn't new.
                o->passKnown = true;
                o->lastPass = data.corner.pass.count;
            } else if (data.corner.pass.count != o->lastPass) {
                o->lastPass = data.corner.pass.count;
                if (data.corner.pass.count > 0) {
                    LogPass(data.corner.pass);
                    o->passed = data.corner.ended;
                    o->pass = data.corner.pass;
                    SpeakPass(o, data.corner.pass, data.corner.ended ? &data.corner : nullptr);
                }
            }
            if (data.corner.hasMoment) {
                o->history.Add(data.corner);
            }
            const bool logged = data.sample.session == o->loggedSession
                                && data.corner.corner == o->loggedCorner;
            if (data.corner.closed && !logged) {
                o->loggedSession = data.sample.session;
                o->loggedCorner = data.corner.corner;
                LogCorner(data.corner);
            }
        }
    }

    // Releases the telemetry if the overlay has acquired it, after calling Telemetry::SetDebug(false) if
    // the overlay counted as a user with Debug on.
    void ReleaseTelemetry(CoachOverlay* o) {
        if (o->heldDebug) {
            Telemetry::SetDebug(false);
            o->heldDebug = false;
        }

        if (o->started) {
            Telemetry::Release(kCoachNeeds);
            o->started = false;
        }
    }

    // Acquires the telemetry while the overlay is shown, and passes its Debug setting to
    // Telemetry::SetDebug whenever it changes, before Acquire, so that the reader thread that Acquire
    // starts knows on its first pass whether to log.
    void HoldTelemetry(CoachOverlay* o) {
        const bool debug = o->debug;

        if (debug != o->heldDebug) {
            Telemetry::SetDebug(debug);
            o->heldDebug = debug;
        }

        if (!o->started) {
            Telemetry::Acquire(kCoachNeeds);
            o->started = true;
        }
    }

    const char* GetName(void*) {
        return "SimOptix: Coach Overlay";
    }

    const char* GetDarkIcon(void*) {
        return Guarded("dark icon", [] { return FindSourceIcon("coach_dark.svg"); });
    }

    const char* GetLightIcon(void*) {
        return Guarded("light icon", [] { return FindSourceIcon("coach_light.svg"); });
    }

    void GetDefaults(obs_data_t* s) {
        Guarded("defaults", [&] {
            obs_data_set_default_string(s, "theme", "chrono");
            obs_data_set_default_string(s, "voice", kVoiceOff);
        });
    }

    // UI thread: starts or stops the demo lap, and sets the button's text to what it does next.
    bool ToggleDemo(obs_properties_t*, obs_property_t* button, void* data) {
        return Guarded("demo button", [&]() -> bool {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            const bool demo = !o->demo;
            o->demo = demo;
            obs_property_set_description(button, demo ? "Stop demo" : "Start demo");
            return true;  // the button's text changed
        });
    }

    // The voice that one set of properties shows (its param). UI thread.
    struct ShownVoice {
        bool known = false;
        std::string voice;
    };

    // UI thread: notes that the user has selected another voice in the properties, so that SetVoice speaks
    // the sample. OBS calls this when the list changes. It also calls it when it makes the properties, also
    // after an Undo while their window is open: that first call only says which voice they show. When OBS
    // loads a scene, and after Cancel, it calls only Create or Update.
    bool PickVoice(void* data, obs_properties_t* properties, obs_property_t*, obs_data_t* settings) {
        return Guarded("voice list", [&]() -> bool {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            ShownVoice* shown = static_cast<ShownVoice*>(obs_properties_get_param(properties));
            const std::string voice = obs_data_get_string(settings, "voice");
            const bool picked = shown->known && voice != shown->voice;
            shown->known = true;
            shown->voice = voice;

            if (!picked) {
                return false;
            }

            {
                const std::lock_guard<std::mutex> lock(o->pickedMutex);
                o->pickedVoice = voice;
            }

            // OBS asked for an update before it called this, and the graphics thread can have run it already.
            obs_source_update(o->source, nullptr);
            return false;  // the properties stay as they are
        });
    }

    obs_properties_t* GetProperties(void* data) {
        return Guarded("properties", [&] {
            obs_properties_t* p = obs_properties_create();
            obs_property_t* theme = obs_properties_add_list(
                p,
                "theme",
                "Theme",
                OBS_COMBO_TYPE_LIST,
                OBS_COMBO_FORMAT_STRING
            );

            obs_property_list_add_string(theme, "Chrono", "chrono");
            obs_property_list_add_string(theme, "OLED", "oled");
            obs_properties_add_button2(
                p,
                "demo",
                data && static_cast<CoachOverlay*>(data)->demo ? "Stop demo" : "Start demo",
                ToggleDemo,
                data
            );
            obs_property_t* voice = obs_properties_add_list(
                p,
                "voice",
                "Voice",
                OBS_COMBO_TYPE_LIST,
                OBS_COMBO_FORMAT_STRING
            );

            obs_property_list_add_string(voice, "Off", kVoiceOff);

            for (const OfferedVoice& offered : kOfferedVoices) {
                obs_property_list_add_string(voice, offered.label, offered.name);
            }

            obs_property_set_long_description(
                voice,
                "Speaks after each corner. You hear a sample when you select a voice. The first use of a "
                "voice "
                "downloads the voice model (366 MB)."
            );

            if (data) {
                obs_properties_set_param(p, new ShownVoice, [](void* shown) {
                    delete static_cast<ShownVoice*>(shown);
                });
                obs_property_set_modified_callback2(voice, PickVoice, data);
            }

            obs_properties_add_bool(p, "debug", "Debug");
            return p;
        });
    }

    // The speech program in the plugin's data folder, or an empty path.
    std::wstring FindSpeechProgram() {
        char* found = obs_module_file("speech/simoptix_speech.exe");

        if (!found) {
            return {};
        }

        // OBS's paths are UTF-8, and relative in a portable OBS.
        std::error_code ec;
        const std::wstring path = std::filesystem::absolute(std::filesystem::u8path(found), ec).wstring();
        bfree(found);
        return path;
    }

    // Reads the Voice setting, and starts or stops the speech program with it. Speaks the sample if the user
    // has just selected the voice.
    void SetVoice(CoachOverlay* o, obs_data_t* settings) {
        std::string picked;

        {
            const std::lock_guard<std::mutex> lock(o->pickedMutex);
            picked.swap(o->pickedVoice);
        }

        const std::string voice = obs_data_get_string(settings, "voice");
        const bool on = !voice.empty() && voice != kVoiceOff;
        o->voice = on;

        if (!on) {
            o->speech.Stop();
            return;
        }

        if (o->speechProgram.empty()) {
            CoreLogError(
                "Coach Overlay: speech failed: no speech\\simoptix_speech.exe in the plugin's data folder"
            );
            return;
        }

        char sample[kVoiceLineSize] = "";

        if (picked == voice) {
            SampleVoiceLine(sample, sizeof(sample));
            CoreLog("Coach Overlay: voice sample: %s", sample);
        }

        o->speech.Start(o->speechProgram, voice, sample);
    }

    // Reads the theme, the Debug setting and the Voice setting.
    void ReadSettings(CoachOverlay* o, obs_data_t* settings) {
        o->choice = static_cast<int>(ThemeOf(settings));
        o->debug = obs_data_get_bool(settings, "debug");
        const ScopedLogGate gate(&o->debug);
        SetVoice(o, settings);
    }

    void Update(void* data, obs_data_t* settings) {
        Guarded("update", [&] { ReadSettings(static_cast<CoachOverlay*>(data), settings); });
    }

    void* Create(obs_data_t* settings, obs_source_t* source) {
        return Guarded("create", [&]() -> void* {
            auto o = std::make_unique<CoachOverlay>();
            o->source = source;
            o->speechProgram = FindSpeechProgram();
            ReadSettings(o.get(), settings);
            o->shapes.reserve(1 << 14);
            return o.release();  // OBS keeps the pointer as a void* until it passes it back to Destroy
        });
    }

    void Destroy(void* data) {
        Guarded("destroy", [&] {
            // the one place that frees a CoachOverlay
            std::unique_ptr<CoachOverlay> o(static_cast<CoachOverlay*>(data));
            const ScopedLogGate gate(&o->debug);  // destroyed before `o` frees the overlay
            o->speech.Stop();                     // its destructor waits for the program's end
            ReleaseTelemetry(o.get());
            obs_enter_graphics();
            o->theme.Destroy();
            o->batch.Destroy();
            obs_leave_graphics();
        });
    }

    uint32_t GetWidth(void*) {
        return kLayoutWidth;
    }
    uint32_t GetHeight(void*) {
        return kLayoutHeight;
    }
    void Show(void* data) {
        static_cast<CoachOverlay*>(data)->wanted = true;
    }
    void Hide(void* data) {
        static_cast<CoachOverlay*>(data)->wanted = false;
    }

    // Each callback sets the overlay's Debug setting as its thread's log gate flag (shared\log.h), because
    // OBS calls the callbacks of every source on the same threads.
    void VideoTick(void* data, float) {
        Guarded("tick", [&] {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            const ScopedLogGate gate(&o->debug);
            const double clock = QpcNow();
            o->box.Tick(clock);
            o->box.Place(o->source, clock, DefaultPosition);

            if (!o->wanted) {
                ReleaseTelemetry(o);
                return;
            }

            HoldTelemetry(o);

            // The demo lap has no view to follow.
            const double now = o->demo ? clock : Telemetry::Shown();
            ReadCorner(o, now);
            o->view = ViewOf(o->corner, o->passed ? &o->pass : nullptr, o->history, now);

            if (o->box.DrawHeight() > 0) {
                const CoachThemeChoice choice = static_cast<CoachThemeChoice>(o->choice.load());
                o->theme.Tick(choice, DesignScale(o->box.DrawHeight()), clock);
            }
        });
    }

    void VideoRender(void* data, gs_effect_t*) {
        Guarded("render", [&] {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            const ScopedLogGate gate(&o->debug);

            if (!o->box.Fit()) {
                return;
            }

            const CoachThemeChoice choice = static_cast<CoachThemeChoice>(o->choice.load());
            gs_blend_state_push();
            gs_enable_blending(true);
            gs_blend_function(GS_BLEND_SRCALPHA, GS_BLEND_INVSRCALPHA);
            o->theme.Draw(o->view, choice, DesignScale(o->box.DrawHeight()), o->batch, o->shapes);
            gs_blend_state_pop();
            gs_matrix_pop();
        });
    }

}

void RegisterCoachSource() {
    obs_source_info info = {};
    info.id = "simoptix_coach_overlay";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;

    info.icon_type = OBS_ICON_TYPE_CUSTOM;
    info.get_dark_icon = GetDarkIcon;
    info.get_light_icon = GetLightIcon;

    info.get_name = GetName;
    info.create = Create;
    info.destroy = Destroy;
    info.get_defaults = GetDefaults;
    info.get_properties = GetProperties;
    info.update = Update;
    info.get_width = GetWidth;
    info.get_height = GetHeight;
    info.show = Show;
    info.hide = Hide;
    info.video_tick = VideoTick;
    info.video_render = VideoRender;

    obs_register_source(&info);
}
