// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// FrameRing: each new game frame's image, copied from the frame source (FrameSource: the Pimax
// game-eye mirror, or the OpenXR layer's copy) into a ring of shared textures on our own D3D11 device,
// for the VR Mirror sources (MirrorView, mirror_view.h).
//
// A copy thread copies each new frame as soon as it can (the mirror is a single buffer the game
// overwrites about a frame later; the OpenXR layer's three textures take turns). When the frame
// picker asks for the frames shown only, and the source keeps a frame's image until the next frame
// has arrived, it copies at once only a frame the picker's forecast says a tick shows even with the
// next one on time; it holds the others, asks the forecast once the next one comes, and copies one
// only if a tick will show it (or after two display periods without a next one). It marks
// a slot ready once the GPU has finished the copy (an event query read with DONOTFLUSH: it never waits
// on the GPU), and feeds each frame's images to the pipeline's drawn pose (DrawnPoseFeed), which the
// graphics thread then asks for the pose each frame was drawn with. While auto sync measures
// (SetGreyCopies), it also makes a small grey copy of each frame it copies, and keeps the newest.
// OBS's graphics thread reads the slots with Snapshot and opens their shared textures on OBS's device.
// Shrinking (SetSlotCount) keeps the most recently copied entries, compacted to the new size, because the
// ring overwrites by index and the newest entry's index can be anywhere once it has wrapped (ShrinkTo).
//
// Knows nothing about OBS (no libobs calls, no settings, no drawing), nor which frame source runs.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "adapters/d3d/drawn_pose_feed.h"
#include "adapters/d3d/frame_copy.h"
#include "adapters/d3d/frame_source.h"
#include "adapters/d3d/thumbnail.h"
#include "auto_sync/grey_frame.h"
#include "pipeline/3_frame_picker/frame_picker.h"
#include "shared/unique_handle.h"

class FrameRing {
public:
    // Slots in use: as many as the output delay needs (SetSlotCount: set before Start, and again
    // once the delay is measured), up to kMaxSlots: Look-ahead holds about half a second of frames. Each
    // slot is a copy of the game eye: 21 MB at Render Quality 1.0, 33 MB at 1.25 from the Pimax mirror;
    // from the OpenXR layer as large as the output needs (FrameSource::SetImageNeed).
    static constexpr int kMaxSlots = 128;
    struct SlotInfo {
        GameFrame frame;   // the game frame as it arrived (the drawn pose returns its head pose)
        double ready = 0;  // source time the copy was seen complete
        HANDLE shared = nullptr;
        uint32_t generation = 0;  // changes when the textures are re-created (size change)
        bool valid = false;
    };

    ~FrameRing();

    // The drawn pose the copy thread feeds (the pipeline's, Pipeline::SharedDrawnPose), kept
    // across Stop and Start. Any thread, any time: the copy thread takes it over at its next pass and
    // starts it with no history.
    void SetDrawnPose(std::shared_ptr<DrawnPose> drawnPose) {
        std::lock_guard<std::mutex> lock(mutex_);
        nextDrawnPose_ = std::move(drawnPose);
        hasNext_ = true;
    }

    // The frame picker's forecast (MakeForecast), with the picker's record as it is now. The copy
    // thread takes both over at its next pass, the forecast with no frames, and asks it about each
    // frame. Any thread, any time; kept across Stop and Start. Null: every frame is copied.
    void SetForecast(std::unique_ptr<ShowForecast> forecast, const TickRecord& record);
    // Graphics thread, after each tick: the picker's newest record, for the forecast. Skipped while
    // the copy thread is reading the last one (the next tick's comes soon).
    void SetTickRecord(const TickRecord& record);
    // Frames not copied since the last call: the forecast said no tick will show them.
    int TakeSkippedCopies() { return skipped_.exchange(0); }
    // How many times the game's frames have started again after kStartGapS or more without one (a restart of
    // the game or of its VR session), while the ring ran. Any thread.
    uint64_t FrameStarts() const { return frameStarts_.load(); }

    // Creates the copy device on the game's adapter and starts the copy thread.
    bool Start(FrameSource* source);
    // Stops the copy thread and frees the textures; Start can be called again.
    void Stop();

    // Copies all kMaxSlots entries into `out` (nothing allocated); those beyond the slots in use are
    // never valid.
    void Snapshot(SlotInfo out[kMaxSlots]);
    // Signalled (auto-reset) when copies are finished, for one waiter (the recorded lap's recorder). Kept
    // across Stop and Start.
    HANDLE CopiedEvent() const { return copiedEvent_.Get(); }
    // Graphics thread: use `count` slots (4 to kMaxSlots) from the next copy on (more: made as they are
    // first used); the copy thread frees the textures of the others. The caller should close its own
    // handles to them too, or their memory stays allocated.
    void SetSlotCount(int count) { wantSlots_ = std::clamp(count, 4, kMaxSlots); }
    int SlotCount() const { return wantSlots_; }

    // The time the drawn pose took on the copy thread looking at frames with patches, since the
    // last call.
    CallStats TakeLookTime() {
        std::lock_guard<std::mutex> lock(mutex_);
        const CallStats t = statLookTime_;
        statLookTime_ = {};
        return t;
    }

    // Any thread: start or stop making a grey copy of each frame copied (auto_sync\auto_sync.h).
    void SetGreyCopies(bool on) { greysOn_ = on; }
    // Any thread: the grey copies of the frames that arrived between `from` and `to` (de-jittered
    // arrival, source time), oldest first, into `out`, with their times on that clock. The newest
    // kGreyKept are kept.
    void CopyGreys(double from, double to, std::vector<GreyFrame>* out);

    // Copy-thread passes since the last call, and the timestamp-counter cycles the copy thread has
    // run so far (thread_cpu.h; 0 while stopped). Call from the thread that calls Start and Stop.
    int TakeWakeups() { return wakeups_.exchange(0); }
    uint64_t ThreadCycles();

private:
    void Run();
    void Arrived(const GameFrame& f);
    void CopyHeldIfLate();
    DWORD WaitMs(bool busy);
    bool TakeTickRecord();
    void CopyAndFeed(const GameFrame& f);
    int Copy(const GameFrame& f);
    void ShrinkTo(int want);
    void Look();
    void TakeNewDrawnPose();
    bool CheckCopies();
    void MakeGrey(int slot, const GameFrame& f);
    void ReadGreys();

    FrameSource* source_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<ID3D11Query> done_[kMaxSlots];
    FrameCopy slots_[kMaxSlots];  // copy thread: the slots' textures (shared), and their views for thumbnails
    DrawnPoseFeed feed_;          // copy thread
    bool inFlight_[kMaxSlots] = {};
    GameFrame inFlightFrame_[kMaxSlots];
    bool copied_ = false;
    UINT loggedWidth_ = 0, loggedHeight_ = 0;  // the slot size last logged
    int next_ = 0;
    uint32_t generation_ = 0;
    UniqueHandle wake_;
    UniqueHandle copiedEvent_{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    CallStats statLookTime_;                 // the drawn pose's time, for the 10 s stats (mutex_)
    std::atomic<int> wakeups_{0};            // copy-thread passes, for the 10 s stats
    std::atomic<int> wantSlots_{kMaxSlots};  // SetSlotCount
    int slotCount_ = kMaxSlots;              // copy thread: slots in use
    std::mutex mutex_;
    std::shared_ptr<DrawnPose> nextDrawnPose_;  // SetDrawnPose's, until the copy thread takes it
    bool hasNext_ = false;
    SlotInfo info_[kMaxSlots];

    std::unique_ptr<ShowForecast> forecast_;  // copy thread
    TickRecord record_;                       // copy thread: the newest record taken
    GameFrame previous_;                      // copy thread: the frame that arrived last
    bool hasPrevious_ = false;                // copy thread
    bool held_ = false;                       // copy thread: previous_ is held, not copied yet
    std::atomic<int> skipped_{0};             // TakeSkippedCopies
    std::atomic<uint64_t> frameStarts_{0};    // FrameStarts (the copy thread counts)
    std::mutex recordMutex_;
    std::unique_ptr<ShowForecast> nextForecast_;  // SetForecast's, until the copy thread takes it
    bool hasNextForecast_ = false;                // recordMutex_
    TickRecord nextRecord_;                       // the newest record set (recordMutex_)

    static constexpr int kGreyKept = 64, kGreysPending = 8;
    struct GreyPending {
        int64_t ticket = -1;
        double time = 0;
        Quat pose;
    };
    std::atomic<bool> greysOn_{false};
    Thumbnailer greys_;                        // copy thread
    GreyPending greysPending_[kGreysPending];  // copy thread: copies waiting for the GPU, oldest first
    int greysPendingCount_ = 0;                // copy thread
    std::mutex greyMutex_;
    GreyFrame greysKept_[kGreyKept];  // greyMutex_: the newest grey copies, a ring
    int greyNext_ = 0;                // greyMutex_

    std::thread thread_;
    std::atomic<bool> running_{false};
};
