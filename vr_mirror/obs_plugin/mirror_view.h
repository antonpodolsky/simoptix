// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// MirrorView: one VR Mirror source in OBS: it draws the stabilized headset view itself, on OBS's
// own frame clock, from the frames of the frame source it is given (FrameSource).
//
// Why: a mirror app shows frames in a window on the headset's clock and OBS grabs that window on
// its own clock. The two run at almost the same rate, so for minutes at a time OBS's grabs sit
// right on the window's updates and timing noise decides which frame it gets: measured with frame
// stamps, OBS grabbed the same frame twice ~1450 times and missed ~1060 in 90 s. Here OBS asks
// for a frame at each of its ticks and gets the game frame for that tick's timestamp, warped to
// the head pose of that moment: no race, smooth camera motion, and no extra window to capture.
//
// How: a copy thread on its own D3D11 device copies each new frame's image into a ring of shared
// textures as soon as it can (FrameRing, frame_ring.h), and marks a slot ready once the GPU has finished
// the copy. OBS's render callback opens those textures on OBS's device and draws the warp in an OBS
// effect (warp_effect.h). The same core (the frame source, the frame pipeline) as the mirror app,
// unchanged.
//
// It runs only while shown anywhere (program, preview, a projector): otherwise no frame source running and
// no threads. Knows nothing about OBS's settings or properties (plugin.cpp reads them). Threads: the
// constructor, the destructor, SetSettings, SetDemo and SetRecordLap on OBS's UI thread; Show,
// Hide and RestartGameSource on any; Tick and Render on OBS's graphics thread; Width, Height, the demo's and
// lap's states and EmptyStateViewers on any.
//
// The demo: the view plays the newest recorded lap (DemoSource) in place of the game, through the same
// pipeline. Switching stops one frame source and starts the other, as hiding and showing the source does.
// Record a lap: while the game's frames come, the lap recorder (LapRecorder) records the next full lap.
// When there is no image to show, the view shows an empty state (EmptyState): how to record or play a lap.
#pragma once

#include <obs-module.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "auto_sync/auto_sync.h"
#include "common/clock_sync.h"
#include "common/footprint.h"
#include "common/settings.h"
#include "empty_state.h"
#include "frame_ring.h"
#include "lap_recorder/lap_recorder.h"
#include "pipeline/pipeline.h"
#include "session_worker.h"
#include "shared/trace_writer.h"
#include "video_memory.h"

class MirrorView {
public:
    // `game`: the game's frames (the Pimax session or the OpenXR layer's reader). `headsetSteps`: what the
    // empty state asks for when that source can't read the headset (EmptyStateTextInput::headsetSteps).
    // `gameStep`: what it asks for to start the game (EmptyStateTextInput::gameStep).
    MirrorView(
        std::unique_ptr<FrameSource> game,
        std::vector<std::wstring> headsetSteps,
        std::wstring gameStep,
        const MirrorSettings& settings,
        bool debug
    );
    ~MirrorView();

    // Sets core's settings, and Debug, which turns on the frame-number stamp, the frame trace, the game's
    // full telemetry (FollowFullTelemetry) and the source's log lines.
    void SetSettings(const MirrorSettings& settings, bool debug);
    // The view's Debug setting, which is the log gate flag of every thread that works for the view
    // (ScopedLogGate, shared\log.h). AnyDebug returns whether any VR Mirror source has Debug on. Audio sync
    // uses it, because it works for every source at once.
    const std::atomic<bool>* DebugFlag() const { return &debug_; }
    static bool AnyDebug();

    // Plays the newest recorded lap in place of the game (not saved: off when OBS starts).
    void SetDemo(bool on) { demoWanted_ = on; }
    bool DemoOn() const { return demoWanted_; }
    // Records the next full lap the game's frames show, while the source is shown and its properties are
    // open; off again once it is saved, or when the last properties window closes before it is saving.
    void SetRecordLap(bool on);
    bool RecordingLap() const { return lapWanted_; }
    // Looks for the recorded lap again (after it was deleted), for the empty state. Any thread: it lists the
    // laps' folder, so not per frame.
    void FindLap();
    LapRecorder::State LapState() const { return recorder_.Get(); }
    // A lap is recorded, as FindLap last saw it.
    bool LapRecorded() const { return lapRecorded_; }
    // How many places show the empty state while the view waits for the game: counted up and down by them,
    // from any thread, and kept by them as long as they need it. With none, a view waiting for the game draws
    // nothing.
    std::shared_ptr<std::atomic<int>> EmptyStateViewers() const { return emptyViewers_; }
    // The properties dialog opened: the game source reads the headset again, if no game frames come. Any
    // thread.
    void DialogOpened() { dialogOpened_ = true; }
    // A setting that the game source reads as it starts changed (OpenXR Mirror's Headset Eye): the game
    // source starts again if it runs, and its next start reads it otherwise. Any thread.
    void RestartGameSource() { gameRestart_ = true; }
    // The headset is found: the size of the game's eye image is known, as the source's runtime reported it
    // or as the game's frames showed it. Kept once found. Any thread.
    bool HeadsetFound() const { return headsetFound_; }

    // OBS's show and hide: the frame source starts and stops with them, and the full telemetry follows them.
    void Show() { wanted_ = shown_ = true; }
    void Hide() { wanted_ = shown_ = false; }
    // Always the OBS canvas's base size, so it fills it at 1:1.
    uint32_t Width() const { return width_; }
    uint32_t Height() const { return height_; }

    // OBS's video tick and render callbacks.
    void Tick();
    void Render();

private:
    void FollowVideoSettings();
    bool FollowSource(SessionWorker::State state);
    void FollowLap();
    void FollowTelemetryDebug();
    void FollowFullTelemetry();
    bool WaitsForGame() const;
    EmptyText EmptyTextNow();
    void StopSession(const char* why);
    void KeepMemoryFacts(const FramePicker& picker);
    void KeepReportedFacts();
    void FollowDialogOpened();
    void FollowGameRestart();
    void ToggleTrace(bool on);
    void LogEye();
    PipelineConfig ConfigOf() const;
    void FeedDrawnPose();
    void RestartDelay();
    double StartCopyDelay();
    void StartStop();
    void Prepare(uint64_t tickNs);
    void ApplySettingChanges(const PipelineConfig& config);
    void ApplyFixedDelay(FramePicker& picker);
    void SizeRing();
    void OpenSlotTexture(const FrameRing::SlotInfo& slot);
    void SetImageNeed();
    void StartFootprint();
    void TraceFootprint(double seconds);
    void TraceStats(uint64_t tickNs);
    void DrawStamp();
    void DestroyTextures();

    std::unique_ptr<FrameSource> gameSource_, demoSource_;
    // The frames and poses: the game's or the demo's (the graphics thread switches it while stopped).
    FrameSource* frameSource_ = nullptr;
    FrameRing ring_;
    // OBS's show/hide set `wanted_`; the graphics thread asks the session worker to start and stop
    // (StartStop), never waiting for it.
    SessionWorker session_{nullptr, &ring_};
    // The Debug setting, set on the UI thread and read as the log gate flag on every thread of the view.
    // Declared before the members whose threads use it, so it is constructed first and destroyed last.
    std::atomic<bool> debug_{false};
    // Measures how the game's sound lines up with the view, while the game's frames run. Destroyed before the
    // ring, the frame source it reads and the Debug setting its thread uses as the log gate flag.
    AutoSync autoSync_{gameSource_.get(), &ring_, &debug_};
    std::atomic<bool> wanted_{false};
    // Shown in OBS: only OBS's show and hide set it. `wanted_` also changes as the frame source fails to
    // start or reads the headset.
    std::atomic<bool> shown_{false};
    std::atomic<bool> demoWanted_{false}, lapWanted_{false};
    std::atomic<bool> telemetryHeld_{false};   // acquired for the lap recorder (Telemetry::Acquire)
    std::atomic<bool> telemetryDebug_{false};  // the value last passed to Telemetry::SetDebug
    // Acquired for the game's full telemetry (FollowFullTelemetry): the graphics thread, then the destructor.
    std::atomic<bool> fullTelemetryHeld_{false};
    LapRecorder recorder_;
    std::atomic<bool> lapRecorded_{false};          // a lap is recorded (FindLap)
    EmptyState emptyState_;                         // graphics thread
    const std::vector<std::wstring> headsetSteps_;  // the constructor's
    const std::wstring gameStep_;                   // the constructor's
    std::shared_ptr<std::atomic<int>> emptyViewers_ = std::make_shared<std::atomic<int>>(0);
    std::atomic<bool> dialogOpened_{false};  // DialogOpened
    std::atomic<bool> gameRestart_{false};   // RestartGameSource
    std::atomic<bool> headsetFound_{false};  // HeadsetFound: set on the graphics thread with facts_
    bool headsetUnread_ = false;  // graphics thread: the game source couldn't read the headset (or start)
    bool lapStarted_ = false;     // graphics thread: the recorder was started for this run of the source
    bool started_ = false;        // graphics thread: the session runs and its per-start state is set up
    uint64_t framesAtStart_ = 0;  // graphics thread: FrameSource::FramesArrived() when it started

    MirrorSettings settings_;
    std::string loggedSettings_;  // UI thread: the settings as last logged (SetSettings)
    // The OBS canvas's base size: written each tick on the graphics thread (FollowVideoSettings), read
    // by OBS from any thread (Width, Height).
    std::atomic<uint32_t> width_{2560}, height_{1440};
    double obsFramePeriod_ = 0;  // graphics thread: OBS's video frame period (s; 0: unknown), likewise
    bool stamp_ = false;
    bool trace_ = false;  // debug: write a frame trace (see ToggleTrace)
    // What the empty state's facts need, written by the graphics thread as the game source starts
    // (KeepReportedFacts) and at each tick (KeepMemoryFacts). Kept when the source stops.
    std::mutex factsMutex_;
    MemoryFacts facts_;

    // Graphics thread only.
    // stages 2-6 (vr_mirror\core\pipeline), built for the settings (RestartDelay, Prepare)
    Pipeline pipeline_;
    ClockSync clock_;
    gs_effect_t* effect_ = nullptr;
    gs_texture_t* textures_[FrameRing::kMaxSlots] = {};
    uint32_t textureGen_[FrameRing::kMaxSlots] = {};
    uint64_t lastTickNs_ = 0;  // the tick the warp below belongs to (several views may render one tick)
    WarpParams warp_ = {};
    int warpSlot_ = -1;
    int delaySmoothing_ = -1;      // the SmoothingKind the frame picker and ring are set for
    double delayTickPeriod_ = -1;  // ...and OBS's frame period
    bool loggedStabilize_ = true;  // Stabilizes(settings) as last logged (a change is logged once)
    const DrawnPose* fedDrawnPose_ = nullptr;  // the pipeline's drawn pose the ring was handed last
    double outDelay_ = 0;                      // the frame picker's output delay as last logged (s)
    FrameRing::SlotInfo snapshot_[FrameRing::kMaxSlots];  // this tick's ring (Prepare)
    StoredFrame stored_[FrameRing::kMaxSlots];            // ...as the frame picker sees it
    uint32_t ticks_ = 0;
    TraceWriter tickTrace_;  // the per-tick part of the frame trace, while it is on (the pipeline's observer
                             // writes it: TickTraceSink)
    struct TickTraceSink : TraceSink {
        TraceWriter* writer = nullptr;
        void Line(const char* line) override { writer->Printf("%s\n", line); }
    } tickTraceSink_;
    // Writes the frame source's 10 s stats lines into the same trace, as `#stats,` lines (TakeStats).
    struct TraceStatsLines : StatsLineSink {
        TraceWriter* writer = nullptr;
        void Line(const char* line) override { writer->Printf("#stats,%s\n", line); }
    } traceStats_;

    int statTicks_ = 0, statRepeats_ = 0, statJumps_ = 0, statNoFrame_ = 0, statHeld_ = 0;
    double statStart_ = 0;     // source time the current 10 s stretch of stats began (0: not yet)
    uint64_t statFrames_ = 0;  // FrameSource::FramesArrived() then
    // Footprint (TraceFootprint): the threads' cycle counts and the timestamp counter at the start of
    // the stretch, and the graphics thread's time in Prepare per tick (seconds).
    uint64_t footClock_ = 0, footPoll_ = 0, footCopy_ = 0;
    DurationSamples prepareTimes_;
};
