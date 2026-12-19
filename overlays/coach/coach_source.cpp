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
// With Voice on, it speaks a line for each zone pass that lost time (coach_voice.h) through Windows' speech
// (sapi_speaker.h). With Debug on, it writes to OBS's log each corner once its verdict is final, each zone
// pass, and each line that it speaks (coach_reports.h says which are new). Always drawn at the size it is
// shown on the canvas (overlay_box.h). In OBS it is 208 x 133, its size on a 1080-pixel canvas: two thirds
// of the design's 312 x 200 box, which it scales into that size. A new one starts at the right, below the
// performance overlay, with its bezel's right edge in line with the G-meter's rim.

#include <graphics/vec2.h>
#include <obs-module.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

#include "coach_reports.h"
#include "coach_theme.h"
#include "coach_view.h"
#include "coach_voice.h"
#include "meter_draw.h"
#include "overlay_box.h"
#include "sapi_speaker.h"
#include "shared/guarded.h"
#include "shared/log.h"
#include "shared/source_icon.h"
#include "shared/telemetry/demo_telemetry.h"
#include "shared/telemetry/qpc_clock.h"
#include "shared/telemetry/telemetry.h"
#include "shared/telemetry/telemetry_data.h"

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

    struct CoachOverlay {
        obs_source_t* source = nullptr;  // set before OBS's first callback with the overlay
        // OBS shows the overlay. OBS's Show and Hide set it, and the graphics thread reads it.
        std::atomic<bool> wanted{false};
        std::atomic<int> choice{static_cast<int>(CoachThemeChoice::kChrono)};  // set by the UI thread
        // The demo lap instead of the game. The UI thread sets it, by the properties button. Not saved.
        std::atomic<bool> demo{false};
        // The overlay's Debug setting, which the UI thread sets. The overlay's callbacks use it as their log
        // gate flag (ScopedLogGate, shared\log.h). While the overlay uses the telemetry, the telemetry
        // reader logs too if this is true.
        std::atomic<bool> debug{false};
        // The Voice setting, which the UI thread sets. With it on, the speaker runs, and the overlay speaks a
        // line for each zone pass (coach_voice.h).
        std::atomic<bool> voice{false};
        SapiSpeaker speaker;  // started and stopped by the UI thread, given lines by the graphics thread

        // Graphics thread.
        OverlayBox box{kLayoutWidth, kLayoutHeight, "Coach Overlay"};
        bool started = false;    // the overlay holds the telemetry (Telemetry::Acquire)
        bool heldDebug = false;  // the value that it last passed to Telemetry::SetDebug
        bool demoRunning = false;
        DemoTelemetry demoTelemetry;
        std::vector<CarData> samples = std::vector<CarData>(Telemetry::kRing);  // a buffer for each read
        double lastSample = 0;                                                  // the newest sample read
        CornerData corner{};                                                    // the newest corner data
        CoachReports gameReports, demoReports;  // what it logs, speaks and shows of each telemetry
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
        const float scale = canvasH / 1080.0f;
        vec2 pos;
        vec2_set(&pos, canvasW - (kRimFromRight + kBezelRight) * scale, (kTopFromTop - kBezelTop) * scale);

        return pos;
    }

    // Screen pixels per design pixel, at the height it is drawn at: its 133 px in OBS hold 133 / kSize
    // design pixels.
    float DesignScale(int drawHeight) {
        return drawHeight * kSize / kLayoutHeight;
    }

    // Returns the reports of the telemetry that the overlay reads now: the demo lap's or the game's.
    CoachReports* ReportsOf(CoachOverlay* o) {
        return o->demoRunning ? &o->demoReports : &o->gameReports;
    }

    // With Voice on, speaks the line for a zone pass that has just ended (coach_voice.h), and writes it to
    // the log. `corner`: the corner data with the pass's ended corner, or null.
    void SpeakPass(CoachOverlay* o, const ZonePass& pass, const CornerData* corner) {
        char line[kVoiceLineSize];

        if (!o->voice || !VoiceLine(pass, corner, line, sizeof(line))) {
            return;
        }

        const bool said = o->speaker.Say(line);
        CoreLog("Coach Overlay: voice: %s%s", line, said ? "" : " (not spoken)");
    }

    // Writes a closed corner to the log, as CornerText has it.
    void LogCorner(const CornerData& corner) {
        char text[kCoachTextSize];
        CornerText(corner, text, sizeof(text));
        CoreLog("Coach Overlay: %s", text);
    }

    // Writes a zone pass to the log, as PassText has it.
    void LogPass(const ZonePass& pass) {
        char text[kCoachTextSize];
        PassText(pass, text, sizeof(text));
        CoreLog("Coach Overlay: %s", text);
    }

    // Starts or stops the demo, at the moment `now`: the overlay starts again, with only telemetry from `now`
    // on. The game's corners go on after the demo, so they keep their reports.
    void SwitchDemo(CoachOverlay* o, bool demo, double now) {
        o->demoRunning = demo;
        o->demoTelemetry.Start(now);
        o->demoReports = {};
        ReportsOf(o)->StartAt(now);
        o->lastSample = now;
        o->corner = {};
        o->history = CoachHistory();
        CoreLog("Coach Overlay: demo %s", demo ? "started" : "stopped");
    }

    // Keeps a sample's corner data and its rated moment, and logs and speaks what is new in it.
    void TakeSample(CoachOverlay* o, const CarData& data) {
        const CornerData& corner = data.corner;
        const CoachReport report = ReportsOf(o)->Read(data.sample.t, data.sample.session, corner);
        o->corner = corner;

        if (corner.hasMoment) {
            o->history.Add(corner);
        }

        if (report.passEnded) {
            LogPass(corner.pass);
            SpeakPass(o, corner.pass, report.passHasCorner ? &corner : nullptr);
        }

        if (report.cornerClosed) {
            LogCorner(corner);
        }
    }

    // Takes the samples since the last read, up to the moment `now`: the demo lap's or the game's.
    void ReadCorner(CoachOverlay* o, double now) {
        CarData* samples = o->samples.data();
        const size_t max = o->samples.size();

        const size_t count = o->demoRunning
                                 ? o->demoTelemetry.Since(o->lastSample, now, kCoachNeeds, samples, max)
                                 : Telemetry::Since(o->lastSample, now, samples, max);

        for (size_t i = 0; i < count; i++) {
            o->lastSample = samples[i].sample.t;

            // A sample from before the reader computed the corner (the overlay has just appeared) has none.
            if (samples[i].computed & kTelemetryCorner) {
                TakeSample(o, samples[i]);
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

    void GetDefaults(obs_data_t* settings) {
        Guarded("defaults", [&] { obs_data_set_default_string(settings, "theme", "chrono"); });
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

    // Returns the overlay's properties. `o`: the overlay, or null when OBS asks for a new source's.
    obs_properties_t* MakeProperties(CoachOverlay* o) {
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
        obs_properties_add_button2(p, "demo", o && o->demo ? "Stop demo" : "Start demo", ToggleDemo, o);
        obs_properties_add_bool(p, "voice", "Voice");
        obs_properties_add_bool(p, "debug", "Debug");

        return p;
    }

    obs_properties_t* GetProperties(void* data) {
        return Guarded("properties", [&] { return MakeProperties(static_cast<CoachOverlay*>(data)); });
    }

    // UI thread: reads the Voice setting, and starts or stops the speaker with it.
    void SetVoice(CoachOverlay* o, obs_data_t* settings) {
        const bool voice = obs_data_get_bool(settings, "voice");
        o->voice = voice;

        if (voice) {
            o->speaker.Start(&o->debug);
        } else {
            o->speaker.Stop();
        }
    }

    // Reads the theme, the Voice setting and the Debug setting on the UI thread.
    void Update(void* data, obs_data_t* settings) {
        Guarded("update", [&] {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            o->choice = static_cast<int>(ThemeOf(settings));
            o->debug = obs_data_get_bool(settings, "debug");
            SetVoice(o, settings);
        });
    }

    void* Create(obs_data_t* settings, obs_source_t* source) {
        return Guarded("create", [&]() -> void* {
            auto o = std::make_unique<CoachOverlay>();
            o->source = source;
            o->choice = static_cast<int>(ThemeOf(settings));
            o->debug = obs_data_get_bool(settings, "debug");
            SetVoice(o.get(), settings);
            o->shapes.reserve(1 << 14);

            return o.release();  // OBS keeps the pointer as a void* until it passes it back to Destroy
        });
    }

    void Destroy(void* data) {
        Guarded("destroy", [&] {
            // The one place that frees a CoachOverlay.
            std::unique_ptr<CoachOverlay> o(static_cast<CoachOverlay*>(data));
            const ScopedLogGate gate(&o->debug);  // destroyed before `o` frees the overlay
            o->speaker.Stop();                    // its thread reads `o->debug` as its log gate flag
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

    // Places the overlay, reads the telemetry while OBS shows it, and prepares what it draws.
    void Tick(CoachOverlay* o) {
        const double clock = QpcNow();
        o->box.Tick(clock);
        o->box.Place(o->source, clock, DefaultPosition);

        if (!o->wanted) {
            ReleaseTelemetry(o);
            return;
        }

        const bool appeared = !o->started;
        HoldTelemetry(o);

        const bool demo = o->demo;                             // one read: the UI thread can change it
        const double now = demo ? clock : Telemetry::Shown();  // the demo lap has no view to follow

        if (demo != o->demoRunning) {
            SwitchDemo(o, demo, now);
        } else if (appeared) {
            ReportsOf(o)->StartAt(now);
        }

        ReadCorner(o, now);
        o->view = ViewOf(o->corner, ReportsOf(o)->VerdictPass(), o->history, now);

        if (o->box.DrawHeight() > 0) {
            const CoachThemeChoice choice = static_cast<CoachThemeChoice>(o->choice.load());
            o->theme.Tick(choice, DesignScale(o->box.DrawHeight()), clock);
        }
    }

    // The tick and the render set the overlay's Debug setting as their thread's log gate flag
    // (shared\log.h), because OBS calls the callbacks of every source on the same threads.
    void VideoTick(void* data, float) {
        Guarded("tick", [&] {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            const ScopedLogGate gate(&o->debug);
            Tick(o);
        });
    }

    // Draws what Tick prepared, at the size that the overlay is shown on the canvas.
    void Render(CoachOverlay* o) {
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
    }

    void VideoRender(void* data, gs_effect_t*) {
        Guarded("render", [&] {
            CoachOverlay* o = static_cast<CoachOverlay*>(data);
            const ScopedLogGate gate(&o->debug);
            Render(o);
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
