// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "mirror_view.h"

#include <windows.h>
#include <graphics/vec4.h>
#include <util/platform.h>

#include <algorithm>
#include <cstring>

#include "empty_state_text.h"
#include "pipeline/pipeline_builder.h"
#include "recording_notes.h"
#include "shared/local_files.h"
#include "shared/log.h"
#include "shared/program_delay.h"
#include "shared/telemetry/telemetry.h"
#include "shared/thread_cpu.h"
#include "vr_mirror/frame_sources/demo/demo_source.h"
#include "vr_mirror/frame_sources/demo/recorded_lap.h"
#include "warp_effect.h"

namespace {

    // The telemetry that the lap recorder reads: the session, for the player's lap.
    constexpr TelemetryNeeds kLapNeeds = kTelemetrySession;

    double Seconds(uint64_t ns) {
        return double(ns) * 1e-9;
    }

    // A line of the stages' shared report (StatsReport), in OBS's log.
    void LogLine(const char* line) {
        CoreLog("%s", line);
    }

    std::atomic<int> g_debugViews{0};  // VR Mirror sources with Debug on (MirrorView::AnyDebug)

    // A StatsReport that discards every line and value. The pipeline's observer already writes the stages'
    // lines into the frame trace, so the host passes this to Pipeline::Report only to reset their counts.
    struct DiscardedStats : StatsReport {
        void Line(const char*) override {}
        void Value(const char*, double, int) override {}
    };

    void SetVec4(gs_effect_t* e, const char* name, const float* f) {
        vec4 v;
        vec4_set(&v, f[0], f[1], f[2], f[3]);
        gs_effect_set_vec4(gs_effect_get_param_by_name(e, name), &v);
    }

}

MirrorView::MirrorView(
    std::unique_ptr<FrameSource> game,
    std::vector<std::wstring> headsetSteps,
    std::wstring gameStep,
    const MirrorSettings& settings,
    bool debug
)
    : gameSource_(std::move(game)),
      demoSource_(std::make_unique<DemoSource>()),
      frameSource_(gameSource_.get()),
      headsetSteps_(std::move(headsetSteps)),
      gameStep_(std::move(gameStep)) {
    const ScopedLogGate gate(&debug_);  // the view's Debug setting gates the constructor's lines too
    SetSettings(settings, debug);       // first, because it sets debug_, which gates the lines below
    FollowVideoSettings();
    session_.SetSource(frameSource_);

    // Before any Start.
    for (FrameSource* source : {gameSource_.get(), demoSource_.get()}) {
        source->SetArrivalTiming(
            MakeArrivalTiming(ConfigFor(settings_, OutputClock::kTicks, source->Report()).arrivalTiming)
        );
    }

    obs_enter_graphics();
    char* errors = nullptr;
    effect_ = gs_effect_create(WarpEffectText().c_str(), "simoptix_vr_mirror_warp", &errors);
    if (!effect_) {
        CoreLogError("effect failed: %s", errors ? errors : "?");
    }
    bfree(errors);
    obs_leave_graphics();
    FindLap();
}

MirrorView::~MirrorView() {
    const ScopedLogGate gate(&debug_);  // the destructor's lines follow the view's Debug setting

    if (debug_) {
        g_debugViews--;
    }

    RecordingNotes::Forget(this);
    tickTrace_.Close();
    recorder_.Stop();  // it reads the frame source: before the source stops
    session_.StopNow();

    if (telemetryHeld_.exchange(false)) {
        FollowTelemetryDebug();
        Telemetry::Release(kLapNeeds);
    }

    if (fullTelemetryHeld_.exchange(false)) {
        Telemetry::SetDebug(false);
        Telemetry::Release(kTelemetryFullFile);
    }

    obs_enter_graphics();
    if (effect_) {
        gs_effect_destroy(effect_);
    }
    effect_ = nullptr;
    DestroyTextures();
    emptyState_.Destroy();
    obs_leave_graphics();
}

// With Debug on, logs the settings when Debug is turned on and whenever a setting changes after that. OBS
// calls this for every change in the properties, Debug's included. The settings also go into the frame
// trace, if it is open, and into the file beside a recording. With Debug off, nothing is logged.
void MirrorView::SetSettings(const MirrorSettings& settings, bool debug) {
    settings_ = settings;
    stamp_ = debug;
    trace_ = debug;

    // Set debug_ first, so that the lines this call logs already follow the new Debug setting. The gate
    // reads debug_ at each line.
    if (debug != debug_.exchange(debug)) {
        g_debugViews += debug ? 1 : -1;
        RecordingNotes::SetDebug(this, frameSource_->Name(), debug);
        FollowTelemetryDebug();
        autoSync_.FollowDebug();
    }

    if (!debug) {
        loggedSettings_.clear();  // so that the settings are logged again when Debug is turned on
        return;
    }

    char text[200];
    DescribeSettings(settings, text, sizeof(text));

    if (loggedSettings_ == text) {
        return;
    }

    loggedSettings_ = text;
    CoreLog("settings (%s): %s", frameSource_->Name(), text);
    tickTrace_.Printf("#settings,%s\n", text);
    RecordingNotes::Note(this, frameSource_->Name(), "settings", text);
}

bool MirrorView::AnyDebug() {
    return g_debugViews > 0;
}

// Logs the game's eye, and writes it into the frame trace and the file beside a recording, when the trace
// opens. That happens with Debug on once the game's frames arrive, once per start and once each time
// Debug is turned on. The eye doesn't change while the game runs. Graphics thread.
void MirrorView::LogEye() {
    char text[160];
    DescribeEye(frameSource_->Eye(), text, sizeof(text));
    CoreLog("eye (%s): %s", frameSource_->Name(), text);
    tickTrace_.Printf("#eye,%s\n", text);
    RecordingNotes::Note(this, frameSource_->Name(), "eye", text);
}

// Whether a lap is recorded, for the empty state: it lists the laps' folder, so not per frame.
void MirrorView::FindLap() {
    std::wstring stem;
    lapRecorded_ = NewestRecordedLap(&stem);
}

// Whether the view waits for the game's frames, with the demo not asked for: none since the source started,
// or none for 2 s (Idle). A tick that only lacks a frame of its own, mid-game, isn't waiting.
bool MirrorView::WaitsForGame() const {
    if (demoWanted_) {
        return false;
    }

    return frameSource_ != gameSource_.get() || !started_ || gameSource_->FramesArrived() == framesAtStart_
           || gameSource_->Idle();
}

// The empty state's text, from the view's state now (empty_state_text.h). Graphics thread.
EmptyText MirrorView::EmptyTextNow() {
    EmptyStateTextInput in;
    in.headsetSteps = &headsetSteps_;
    in.gameStep = &gameStep_;
    in.lapWanted = lapWanted_;
    in.lapRecorded = lapRecorded_;
    in.lapFailed = recorder_.Get() == LapRecorder::State::kFailed;
    in.setup.headsetUnread = headsetUnread_;
    in.setup.settings = settings_;
    in.setup.obs.canvasWidth = width_;
    in.setup.obs.canvasHeight = height_;
    in.setup.obs.framePeriod = obsFramePeriod_;

    {
        std::lock_guard<std::mutex> lock(factsMutex_);
        in.setup.facts = facts_;
    }

    return EmptyStateText(in, *gameSource_);
}

void MirrorView::SetRecordLap(bool on) {
    lapWanted_ = on;

    // Released on the graphics thread once the recorder has stopped (FollowLap).
    if (on && !telemetryHeld_.exchange(true)) {
        FollowTelemetryDebug();
        Telemetry::Acquire(kLapNeeds);
    }
}

// OBS's graphics context entered.
void MirrorView::DestroyTextures() {
    for (gs_texture_t*& t : textures_) {
        if (t) {
            gs_texture_destroy(t);
        }
        t = nullptr;
    }
}

// Takes the canvas size and the frame rate from OBS's video settings (a plain copy, no lock): a
// change there applies at the next tick.
void MirrorView::FollowVideoSettings() {
    obs_video_info ovi = {};
    if (!obs_get_video_info(&ovi) || !ovi.base_width || !ovi.base_height) {
        return;
    }
    if (ovi.base_width != width_ || ovi.base_height != height_) {
        CoreLog("size %ux%u (the canvas)", ovi.base_width, ovi.base_height);
    }

    width_ = ovi.base_width;
    height_ = ovi.base_height;
    obsFramePeriod_ = ovi.fps_num && ovi.fps_den ? static_cast<double>(ovi.fps_den) / ovi.fps_num : 0;
}

// Debug frame trace, for matching a recording (with the frame-number stamp) to the poses the
// warp used: trace_<time>_ticks.csv here (one row per drawn tick) and the frame source's own beside it,
// if it has one (Pimax: trace_<time>_pimax.csv, head poses, slot predictions, frame arrivals), in
// %LOCALAPPDATA%\simoptix\traces. LocalFiles names it and keeps the newest traces.
// The trace opens at the game's first frame while Debug is on, once the pipeline has its observer, so the
// observer writes the column header as the first line. The settings and the eye follow the header. The
// trace closes when Debug is turned off or the source stops. Graphics thread.
void MirrorView::ToggleTrace(bool on) {
    if (on == tickTrace_.IsOpen()) {
        return;
    }

    if (on && pipeline_.Config().observer != ObserverKind::kStampTrace) {
        return;  // Debug was just turned on, and the observer is added at the next Prepare
    }
    if (!on) {
        pipeline_.SetTraceSink(nullptr);  // its last row first
        tickTrace_.Close();
        frameSource_->StopTrace();
        CoreLog("frame trace closed");
        return;
    }

    wchar_t prefix[MAX_PATH], path[MAX_PATH];

    if (!NewLocalFilePath(LocalFileKind::kFrameTrace, prefix, MAX_PATH)) {
        trace_ = false;
        CoreLogError("no folder for the frame trace");
        return;
    }

    swprintf(path, MAX_PATH, L"%s_ticks.csv", prefix);

    // The pipeline's observer writes its header and rows (StampTraceObserver).
    if (!tickTrace_.Open(path, "")) {
        trace_ = false;  // don't retry every tick
        CoreLogError("could not write the frame trace");
        return;
    }

    tickTraceSink_.writer = traceStats_.writer = &tickTrace_;
    pipeline_.SetTraceSink(&tickTraceSink_);  // the pipeline's observer writes the column header
    const bool own = frameSource_->StartTrace(prefix);

    char settings[200];
    DescribeSettings(settings_, settings, sizeof(settings));
    tickTrace_.Printf("#settings,%s\n", settings);
    LogEye();

    // On this thread, timed: it lists one folder and deletes a trace or two.
    const uint64_t t0 = os_gettime_ns();
    const int deleted = PruneLocalFiles(LocalFileKind::kFrameTrace, 0);
    const double pruneMs = (os_gettime_ns() - t0) / 1e6;

    char utf8[MAX_PATH * 3];
    WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof(utf8), nullptr, nullptr);
    CoreLog(
        "frame trace: %s%s; %d older trace(s) deleted in %.2f ms",
        utf8,
        own ? " (and the frame source's own beside it)" : "",
        deleted,
        pruneMs
    );
    RecordingNotes::Note(this, frameSource_->Name(), "frame trace", utf8);
}

// The pipeline for the settings and what the frame source reports, with the frame-number stamp and the
// frame trace while Debug is on.
PipelineConfig MirrorView::ConfigOf() const {
    PipelineConfig c = ConfigFor(settings_, OutputClock::kTicks, frameSource_->Report());
    c.observer = trace_ || stamp_ ? ObserverKind::kStampTrace : ObserverKind::kNone;
    return c;
}

// Hands the pipeline's drawn pose to the ring's copy thread, which feeds it the frames' images,
// when it is a new one (its config value changed). Graphics thread.
void MirrorView::FeedDrawnPose() {
    const std::shared_ptr<DrawnPose>& p = pipeline_.SharedDrawnPose();
    if (p.get() == fedDrawnPose_) {
        return;
    }
    fedDrawnPose_ = p.get();
    ring_.SetDrawnPose(p);
    CoreLog("drawn pose: %s", NameOf(pipeline_.Config().drawnPose));
}

// Starts measuring the output delay again (the source started, or the smoothing changed): a fresh
// pipeline, its frame picker restarted, the ring sized for the warm-up. Graphics thread.
void MirrorView::RestartDelay() {
    const PipelineConfig config = ConfigOf();
    delaySmoothing_ = int(config.smoothing);
    delayTickPeriod_ = obsFramePeriod_;
    BuildPipeline(config, &pipeline_);
    FeedDrawnPose();
    FramePicker& picker = *pipeline_.Picker();
    picker.SetStartCopyDelay(StartCopyDelay());
    picker.Restart(
        SmoothingDelayS(config.smoothing),
        frameSource_->Period(),
        obsFramePeriod_,
        FrameRing::kMaxSlots,
        frameSource_->CanCopyAfterNextFrame()
    );
    outDelay_ = picker.OutDelay();
    SizeRing();
    // Only a source whose images last until the next frame can skip a copy (Pimax's can't).
    ring_.SetForecast(
        frameSource_->CanCopyAfterNextFrame() ? picker.MakeForecast() : nullptr,
        picker.Record()
    );
    SetImageNeed();
}

// The copy delay the frame picker starts with: the game's as last measured since OBS started, or what the
// source knows of its own (the recorded lap's), so the delay barely changes when the picker fixes it. 0: the
// picker's own guess. Graphics thread.
double MirrorView::StartCopyDelay() {
    if (frameSource_ == gameSource_.get()) {
        std::lock_guard<std::mutex> lock(factsMutex_);

        if (facts_.measured) {
            return facts_.copyDelay;
        }
    }

    return frameSource_->StartCopyDelayS();
}

// The ring as large as the frame picker needs (it changes when the delay is fixed, or when the display's
// period is learnt during the warm-up), and while a lap is asked for at least the lap recorder's
// (LapRecorder::kRingFrames): the recorder takes the lap's frames from the ring once a crossing is known, so
// it copies nothing before the lap. Closes OBS's handles to the slots the ring frees. Graphics thread.
void MirrorView::SizeRing() {
    const int picked = pipeline_.Picker()->SlotsInUse();
    const int slots = lapWanted_ ? std::max(picked, LapRecorder::kRingFrames) : picked;

    if (slots == ring_.SlotCount()) {
        return;
    }

    ring_.SetSlotCount(slots);

    for (int i = slots; i < FrameRing::kMaxSlots; i++) {
        if (textures_[i]) {
            gs_texture_destroy(textures_[i]);
        }

        textures_[i] = nullptr;
    }
}

// Starts and stops the frame source as the source is shown and hidden. The session worker does
// the work on its own thread; the graphics thread only asks, sets up its own per-start state once
// the session runs, and frees its textures when hidden. Graphics thread, every tick.
void MirrorView::StartStop() {
    // First: a stop they ask for must be in the state read below, or this tick would take the session
    // stopping for one that has started, and miss the report of the start that follows.
    FollowDialogOpened();
    FollowGameRestart();

    const SessionWorker::State state = session_.Get();
    if (state == SessionWorker::kStopped && session_.TakeFailure()) {
        if (frameSource_ == demoSource_.get()) {
            demoWanted_ = false;  // no lap to play: back to the game
        } else {
            wanted_ = false;  // retry when shown again, or when the dialog opens (FollowDialogOpened)
            headsetUnread_ = true;
        }
    }

    const bool sourceWanted = FollowSource(state);
    const bool run = wanted_ && sourceWanted;

    if (run && state == SessionWorker::kStopped) {
        RestartDelay();  // the ring sized for the warm-up before the first frame: it is made at this size
        session_.Start();
    } else if (run && state == SessionWorker::kRunning && !started_) {
        started_ = true;
        framesAtStart_ = frameSource_->FramesArrived();
        clock_.Reset();
        RestartDelay();  // measure the output delay again
        warpSlot_ = -1;
        statStart_ = 0;  // starts a new 10 s period of stats (TraceStats)
        statTicks_ = statRepeats_ = statJumps_ = statNoFrame_ = statHeld_ = 0;
        KeepReportedFacts();

        if (frameSource_ == gameSource_.get()) {
            autoSync_.Start();
        }

        CoreLog("started (source shown): %s", frameSource_->Name());
    } else if (!run && state == SessionWorker::kRunning) {
        StopSession(wanted_ ? "switching between the game and the demo" : "source hidden");
    }
}

// Switches to the frame source asked for (the game's or the demo's) while none runs. Returns whether the
// one set is the one asked for. Graphics thread.
bool MirrorView::FollowSource(SessionWorker::State state) {
    FrameSource* wanted = demoWanted_ ? demoSource_.get() : gameSource_.get();

    if (wanted != frameSource_ && state == SessionWorker::kStopped) {
        frameSource_ = wanted;
        session_.SetSource(frameSource_);
        CoreLog("frames from: %s", frameSource_->Name());
    }

    return wanted == frameSource_;
}

void MirrorView::StopSession(const char* why) {
    const uint64_t t0 = os_gettime_ns();

    // The lap recorder reads the frame source: it stops first (a lap not yet complete is given up).
    recorder_.Stop();
    lapStarted_ = false;

    if (started_) {
        ToggleTrace(false);
        autoSync_.Stop();
        started_ = false;
        warpSlot_ = -1;
        obs_enter_graphics();
        DestroyTextures();
        obs_leave_graphics();
    }

    session_.Stop();
    SetProgramDelay(0);
    CoreLog("stopping (%s): graphics thread done in %.2f ms", why, (os_gettime_ns() - t0) / 1e6);
}

// Runs the lap recorder while a lap is asked for and the game's frames come; once it has saved the lap or
// failed, the request is done. Graphics thread, every tick.
void MirrorView::FollowLap() {
    // The properties window closed: the lap asked for there is given up, unless it is being saved.
    if (lapWanted_ && *emptyViewers_ == 0 && recorder_.Get() != LapRecorder::State::kSaving) {
        lapWanted_ = false;
        CoreLog("recorded lap: cancelled, the properties window closed");
    }

    const bool want = lapWanted_ && started_ && frameSource_ == gameSource_.get();

    if (want && !lapStarted_) {
        recorder_.Start(&ring_, frameSource_);
        lapStarted_ = true;
    } else if (!want && lapStarted_) {
        recorder_.Stop();
        lapStarted_ = false;
    }

    if (lapStarted_ && !recorder_.Running()) {
        lapStarted_ = false;  // saved or failed: its state says which
        lapWanted_ = false;
        FindLap();
    }

    if (!lapWanted_ && !lapStarted_ && telemetryHeld_.exchange(false)) {
        FollowTelemetryDebug();
        Telemetry::Release(kLapNeeds);
    }
}

// Calls Telemetry::SetDebug with true while the view uses the telemetry for the lap recorder with Debug on,
// and with false otherwise, once for each change. SetRecordLap calls it before Acquire, so that the reader
// thread knows on its first pass whether to log, and it is called before each Release. Any thread.
void MirrorView::FollowTelemetryDebug() {
    const bool hold = telemetryHeld_ && debug_;

    if (telemetryDebug_.exchange(hold) != hold) {
        Telemetry::SetDebug(hold);
    }
}

// Holds the telemetry while the source is shown with Debug on, as a user of the game's full telemetry in a
// file (kTelemetryFullFile). It holds it also while the frame source starts again, or can't start, so one
// file runs on. The reader writes the file while it is connected to the game, in whichever plugin it runs.
// A holder with Debug on also counts as a telemetry user with Debug on, so the reader logs. Graphics
// thread, every tick.
void MirrorView::FollowFullTelemetry() {
    const bool want = shown_ && debug_;

    if (want == fullTelemetryHeld_) {
        return;
    }

    fullTelemetryHeld_ = want;

    if (want) {
        Telemetry::SetDebug(true);
        Telemetry::Acquire(kTelemetryFullFile);

        return;
    }

    Telemetry::SetDebug(false);
    Telemetry::Release(kTelemetryFullFile);
}

// What the game source's runtime reported as it started, until the game is measured: the empty state has
// the headset before the game has run with the source. The game's stay while the headset reads alike:
// they are what it really did. A reading that differs replaces them, because the headset's resolution or
// refresh rate was changed since, and the game would get the new ones. Graphics thread.
void MirrorView::KeepReportedFacts() {
    if (frameSource_ != gameSource_.get()) {
        return;
    }

    const HeadsetReport report = gameSource_->Reported();
    const MemoryFacts facts = ReportedFacts(report);
    headsetUnread_ = report.failed;
    std::lock_guard<std::mutex> lock(factsMutex_);

    if (facts.imageWidth > 0 && (!facts_.measured || !SameHeadset(facts, facts_))) {
        facts_ = facts;
        headsetFound_ = true;
    }
}

// The properties dialog opened (DialogOpened) with no game frames coming: the game source reads the
// headset again, by starting again (OpenXR's headset test), so the facts show what its VR software is set
// to now, also after a change since the last reading. Graphics thread, every tick.
void MirrorView::FollowDialogOpened() {
    if (!dialogOpened_.exchange(false) || frameSource_ != gameSource_.get() || !WaitsForGame()) {
        return;
    }

    gameSource_->RequestHeadsetTest();
    headsetUnread_ = false;

    if (started_) {
        StopSession("reading the headset");
    } else {
        wanted_ = true;  // the dialog shows it
    }
}

// A setting the game source reads as it starts changed (RestartGameSource): a running game source stops,
// and StartStop starts it again with the setting. One that isn't running reads it at its next start. While
// it starts or stops, this waits for the next tick. Graphics thread, every tick.
void MirrorView::FollowGameRestart() {
    if (!gameRestart_) {
        return;
    }

    if (frameSource_ != gameSource_.get() || session_.Get() == SessionWorker::kStopped) {
        gameRestart_ = false;
        return;
    }

    if (started_) {
        gameRestart_ = false;
        StopSession("a setting of the game source changed");
    }
}

// The facts the empty state needs, as of this tick: the copy delay the frame picker fixed, the
// headset's refresh period and the game's eye image; the store is worked out from them. Only the game's:
// the facts are about the game, and the demo's images are its own size. Until all are measured, those
// before stay. Skipped while the UI thread reads them: the next tick's come soon. Graphics thread.
void MirrorView::KeepMemoryFacts(const FramePicker& picker) {
    if (frameSource_ != gameSource_.get()) {
        return;
    }

    MemoryFacts facts;
    facts.copyDelay = picker.CopyDelayS();
    facts.hasEye = true;
    facts.eye = frameSource_->Eye();
    facts.period = frameSource_->Period();

    // The game's own image: its copy with no need of the host's (0, 0).
    facts.measured = facts.copyDelay > 0 && facts.period > 0
                     && frameSource_->CopySize(0, 0, &facts.imageWidth, &facts.imageHeight);

    if (!facts.measured) {
        return;
    }

    headsetFound_ = true;
    std::unique_lock<std::mutex> lock(factsMutex_, std::try_to_lock);

    if (lock.owns_lock()) {
        facts_ = facts;
    }
}

void MirrorView::Tick() {
    FollowVideoSettings();  // also while hidden: OBS lays the source out by its size
    StartStop();
    FollowLap();
    FollowFullTelemetry();
    if (!started_) {
        return;
    }
    ToggleTrace(
        trace_ && frameSource_->FramesArrived() > framesAtStart_
    );  // no trace before the game's frames
    SetImageNeed();
    const uint64_t q0 = os_gettime_ns();
    const double now = frameSource_->Now();
    const uint64_t q1 = os_gettime_ns();
    clock_.Sample(now, Seconds(q0), Seconds(q1));
}

// Picks the game frame for this tick and computes the warp. Once per OBS tick: several views
// (program, preview, projectors) may render the same tick.
void MirrorView::Prepare(uint64_t tickNs) {
    lastTickNs_ = tickNs;
    warpSlot_ = -1;
    if (!started_ || !clock_.Valid()) {
        return;
    }
    const double tick = Seconds(tickNs) + clock_.Offset();  // this tick on the frame source's clock
    ApplySettingChanges(ConfigOf());

    // The ring as the frame picker sees it (fixed arrays: nothing allocated per tick).
    ring_.Snapshot(snapshot_);
    for (int i = 0; i < FrameRing::kMaxSlots; i++) {
        const FrameRing::SlotInfo& s = snapshot_[i];
        stored_[i] = {
            s.valid,
            s.frame.serial,
            s.frame.time,
            s.frame.smoothTime,
            s.frame.slotTime,
            s.ready,
            s.frame.synced
        };
    }

    FramePicker& picker = *pipeline_.Picker();
    const Pick pick = picker.Tick(tick, frameSource_->Period(), stored_, FrameRing::kMaxSlots);
    ring_.SetTickRecord(picker.Record());
    KeepMemoryFacts(picker);

    if (picker.OutDelay() != outDelay_) {
        ApplyFixedDelay(picker);
    }

    SizeRing();
    SetProgramDelay(picker.OutDelay());
    switch (pick.kind) {
        case PickKind::kRepeat:
            statRepeats_++;
            break;
        case PickKind::kJump:
            statJumps_++;
            break;
        case PickKind::kHeld:
            statHeld_++;
            break;  // a copy running late: the last image again
        case PickKind::kNone:
            statNoFrame_++;
            return;
        case PickKind::kNext:
            break;
    }

    const FrameRing::SlotInfo& si = snapshot_[pick.index];
    warpSlot_ = pick.index;

    OpenSlotTexture(si);

    // This tick's own timeline frame: its pose time advances by exactly one OBS frame per tick,
    // and the image is re-projected from its own pose to it.
    const FrameTimes tf = MomentTimes((1ull << 62) | ++ticks_, pick.moment);
    const float aspect = float(width_) / float(std::max<uint32_t>(1, height_));
    const FrameTimes image = TimesOf(si.frame);
    warp_ = pipeline_.Update(
        settings_,
        *frameSource_,
        frameSource_->Eye(),
        {tf, &image, frameSource_->Now(), aspect, tick}
    );

    statTicks_++;
}

void MirrorView::ApplySettingChanges(const PipelineConfig& config) {
    if (int(config.smoothing) != delaySmoothing_) {
        RestartDelay();
        CoreLog("smoothing: %s", config.smoothing == SmoothingKind::kLookahead ? "Look-ahead" : "Instant");
    }

    // OBS's frame rate changed while the source ran (its video settings reset): the frame picker
    // plans its ticks and sizes the ring from it.
    if (obsFramePeriod_ != delayTickPeriod_) {
        RestartDelay();
        CoreLog(
            "OBS at %.2f fps: the output delay is measured again",
            obsFramePeriod_ > 0 ? 1 / obsFramePeriod_ : 0.0
        );
    }

    if (Stabilizes(settings_) != loggedStabilize_) {
        // Off and Instant share the smoothing: it starts afresh, so Instant doesn't glide on from where
        // it was before Off.
        loggedStabilize_ = Stabilizes(settings_);
        pipeline_.Reset();
        CoreLog("stabilization: %s", loggedStabilize_ ? "on" : "off");
    }

    ReconfigurePipeline(config, &pipeline_);  // e.g. the debug switch
    FeedDrawnPose();                          // the copy thread switches at its next pass
}

void MirrorView::ApplyFixedDelay(FramePicker& picker) {
    // The picker fixed its delay (with look-ahead smoothing each frame is shown that much later
    // still: its view needs the head's movement after it), and its own numbers for it.
    outDelay_ = picker.OutDelay();
    const double lookahead = SmoothingDelayS(pipeline_.Config().smoothing);
    CoreLog("output delay %.1f ms (look-ahead %.0f ms)", outDelay_ * 1000, lookahead * 1000);

    LineStatsReport<void (*)(const char*)> log(LogLine);
    picker.Report(log);
}

void MirrorView::OpenSlotTexture(const FrameRing::SlotInfo& slot) {
    // (Re)open the slot's shared texture on OBS's device.
    if (!textures_[warpSlot_] || textureGen_[warpSlot_] != slot.generation) {
        if (textures_[warpSlot_]) {
            gs_texture_destroy(textures_[warpSlot_]);
        }
        textures_[warpSlot_] = gs_texture_open_shared(uint32_t(reinterpret_cast<uintptr_t>(slot.shared)));
        textureGen_[warpSlot_] = slot.generation;
    }
}

// How large the canvas shows the images: a frame source that can scale them (the OpenXR layer's) keeps
// them that size, within the memory allowed for the ring's slots. Graphics thread: before the frame source
// starts, and every tick while it runs (the canvas, the zoom, the slots and the game's field of view can
// change).
void MirrorView::SetImageNeed() {
    const float aspect = float(width_) / float(std::max<uint32_t>(1, height_));
    const float
        native = NativeImageWidth(frameSource_->Eye(), settings_, static_cast<int>(width_.load()), aspect);

    // While a lap is asked for, the source keeps its images at their own size (a need of 0), within the
    // memory allowed: the lap is recorded at the size the ring stores them.
    const float need = lapWanted_ ? 0.0f : native;
    frameSource_->SetImageNeed(need, kImageMemory / ring_.SlotCount());
}

// Starts a stretch of footprint stats: the threads' cycle counts so far, and what was counted
// before is dropped. Graphics thread.
void MirrorView::StartFootprint() {
    footClock_ = CpuClock();
    footPoll_ = frameSource_->ThreadCycles();
    footCopy_ = ring_.ThreadCycles();
    frameSource_->TakeStats(0, nullptr);
    ring_.TakeWakeups();
    prepareTimes_.Reset();
}

// Writes the footprint of the last `seconds` into the frame trace: the CPU use and wake-ups of this source's
// threads, the graphics thread's time in Prepare per tick, and the frame source's own lines, which for the
// Pimax source count every call into the runtime by kind. The telemetry reader logs its own footprint.
// Graphics thread, every 10 s while the trace is open.
void MirrorView::TraceFootprint(double seconds) {
    const uint64_t clockCycles = CpuClock() - footClock_;
    const double poll = CpuPercent(frameSource_->ThreadCycles(), footPoll_, clockCycles);
    const double copy = CpuPercent(ring_.ThreadCycles(), footCopy_, clockCycles);
    const uint64_t sourceWakeups = frameSource_->TakeStats(seconds, &traceStats_);
    const int copyWakeups = ring_.TakeWakeups();
    const int ticks = prepareTimes_.Count();
    const double prepareMax = prepareTimes_.Longest(), prepareP99 = prepareTimes_.Quantile(0.99);
    tickTrace_.Printf(
        "#stats,footprint: %s %.2f%% CPU (of one core), %.0f wake-ups/s; copy thread "
        "%.2f%%, %.0f wake-ups/s; graphics thread in Prepare p99 %.3f ms, max %.3f ms (%d ticks)\n",
        frameSource_->ThreadName(),
        poll,
        sourceWakeups / seconds,
        copy,
        copyWakeups / seconds,
        prepareP99 * 1000,
        prepareMax * 1000,
        ticks
    );
}

// Writes the 10 s stats into the frame trace as `#stats,` lines while the trace is open, which is while
// Debug is on, and while the source runs, even when no game frame arrives. The counts start again every
// 10 s, whether the trace is open or not. Graphics thread, once per tick, after Prepare.
void MirrorView::TraceStats(uint64_t tickNs) {
    if (!started_ || !clock_.Valid()) {
        return;
    }
    const double tick = Seconds(tickNs) + clock_.Offset();  // this tick on the frame source's clock
    if (statStart_ == 0) {
        statStart_ = tick;
        statFrames_ = frameSource_->FramesArrived();
        StartFootprint();
        return;
    }

    if (tick - statStart_ >= 10) {
        // The game's rate over this same stretch (SourceFps covers only the last 3 s: a stretch with a
        // stall in its first seconds would read 90 fps beside hundreds of repeats).
        const uint64_t frames = frameSource_->FramesArrived();

        // Each stage's own numbers, such as the drawn pose stage's frames judged, frames re-timed and
        // corrections. The pipeline's observer writes them into the trace, so they are only reset here. The
        // copy thread's time spent matching image patches is written below.
        {
            DiscardedStats none;
            pipeline_.Report(none);
            auto toTrace = [this](const char* line) { tickTrace_.Printf("#stats,%s\n", line); };
            LineStatsReport<decltype(toTrace)> trace(toTrace);
            DrawnPoseFeed::ReportLookTime(ring_.TakeLookTime(), trace);
        }

        tickTrace_.Printf(
            "#stats,%d ticks in %.0f s: %d showed the same game frame again, %d skipped ahead, "
            "%d held the last image (copy late), %d without a frame; game at %.1f fps, %d frames not "
            "copied (no tick shows them)\n",
            statTicks_,
            tick - statStart_,
            statRepeats_,
            statJumps_,
            statHeld_,
            statNoFrame_,
            double(frames - statFrames_) / (tick - statStart_),
            ring_.TakeSkippedCopies()
        );

        if (tickTrace_.IsOpen()) {
            TraceFootprint(tick - statStart_);
        }

        statTicks_ = statRepeats_ = statJumps_ = statNoFrame_ = statHeld_ = 0;
        statStart_ = tick;
        statFrames_ = frames;
        StartFootprint();
    }
}

void MirrorView::DrawStamp() {
    gs_effect_t* solid = obs_get_base_effect(OBS_EFFECT_SOLID);
    gs_eparam_t* color = gs_effect_get_param_by_name(solid, "color");
    for (int b = 0; b < 16; b++) {
        const bool on = b < 15 ? ((pipeline_.Stamp() >> b) & 1) != 0 : false;
        vec4 c;
        vec4_set(&c, on ? 1.0f : 0.0f, on ? 1.0f : 0.0f, on ? 1.0f : 0.0f, 1.0f);
        gs_effect_set_vec4(color, &c);
        gs_matrix_push();
        gs_matrix_translate3f(float(b * 16), 0.0f, 0.0f);
        while (gs_effect_loop(solid, "Solid")) {
            gs_draw_sprite(nullptr, 0, 16, 16);
        }
        gs_matrix_pop();
    }
}

void MirrorView::Render() {
    const uint64_t tickNs = obs_get_video_frame_time();
    if (tickNs != lastTickNs_) {
        const uint64_t t0 = os_gettime_ns();
        Prepare(tickNs);
        if (started_) {
            prepareTimes_.Add(Seconds(os_gettime_ns() - t0));
        }
        TraceStats(tickNs);
    }

    if (WaitsForGame()) {
        if (*emptyViewers_ > 0) {
            emptyState_.Draw(EmptyTextNow(), width_, height_);
        }

        return;
    }

    if (!effect_ || warpSlot_ < 0 || !textures_[warpSlot_]) {
        return;
    }

    const WarpParams& p = warp_;
    SetVec4(effect_, "m0", p.m[0]);
    SetVec4(effect_, "m1", p.m[1]);
    SetVec4(effect_, "m2", p.m[2]);
    SetVec4(effect_, "outTan", p.outTan);
    SetVec4(effect_, "srcTan", p.srcTan);
    SetVec4(effect_, "rect", p.rect);
    SetVec4(effect_, "options", p.options);

    gs_texture_t* tex = textures_[warpSlot_];
    const float w = float(gs_texture_get_width(tex)), h = float(gs_texture_get_height(tex));
    const float size[4] = {w, h, 1.0f / std::max(1.0f, w), 1.0f / std::max(1.0f, h)};
    SetVec4(effect_, "texSize", size);
    gs_effect_set_texture(gs_effect_get_param_by_name(effect_, "image"), tex);

    while (gs_effect_loop(effect_, "Draw")) {
        gs_draw_sprite(textures_[warpSlot_], 0, width_, height_);
    }
    if (stamp_) {
        DrawStamp();
    }
}
