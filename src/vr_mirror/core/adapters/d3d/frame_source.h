// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// FrameSource: what a VR Mirror host (the OBS plugin, the mirror app) needs of a frame source
// (src\vr_mirror\frame_sources\): the game's frames as they become available, the head poses for the
// pipeline (PoseSource), the eye's geometry, the clock, and a copy of each frame's image into the
// host's own store on the host's device. Implemented by the Pimax client mirror (PimaxSource) and the
// OpenXR layer's reader (OpenXrSource); the hosts don't know which runs.
//
// Interface only: knows nothing about PVR, OpenXR, OBS or windows. Threads: Start and Stop on the host's
// control thread; the frames, poses and clock from any thread; the images on the thread that owns the
// host's device context.
#pragma once

#include <windows.h>
#include <d3d11.h>

#include <cstdint>
#include <memory>
#include <string>

#include "adapters/d3d/frame_copy.h"
#include "common/game_frame.h"
#include "common/pose_source.h"
#include "pipeline/1_arrival_timing/arrival_timing.h"
#include "pipeline/2_drawn_pose/drawn_pose.h"
#include "pipeline/pipeline_config.h"

// The most memory one host's stored images may take (bytes): with a 90 Hz headset Look-ahead holds at
// most 55 frames (its half second, the copy delay up to 45 ms, and 3 more: FixedDelayPicker), 4.66 GB
// at the OpenXR layer's full 5084x4168.
constexpr double kImageMemory = 4.7e9;

// The interface that FrameSource::TakeStats writes its 10 s stats lines to. Each call to Line passes one
// line, without a newline.
class StatsLineSink {
public:
    virtual void Line(const char* line) = 0;

protected:
    ~StatsLineSink() = default;
};

// What a source's runtime reports of the headset with no game running: the image its frames will have,
// and what else it can report then.
struct HeadsetReport {
    uint32_t imageWidth = 0, imageHeight = 0;  // the image of a frame of this source (pixels); 0: nothing
    bool hasEye = false;                       // the eye below is the runtime's
    EyeInfo eye;
    double period = 0;    // the refresh period (s); 0: not reported
    bool failed = false;  // the source tried to read the headset and couldn't (off, or its runtime closed)
};

class FrameSource : public PoseSource {
public:
    virtual ~FrameSource() = default;

    // For the log ("Pimax session", "OpenXR layer").
    virtual const char* Name() const = 0;
    // What it reports of each frame (pipeline_config.h): it decides stages 1 and 2 (ConfigFor).
    virtual FrameReport Report() const = 0;
    // The arrival timing its thread runs on each frame (the builder makes it from ConfigFor): set
    // before Start. Start fails without one.
    virtual void SetArrivalTiming(std::unique_ptr<ArrivalTiming> timing) = 0;
    virtual bool Start(std::string* error) = 0;
    // Safe to call more than once.
    virtual void Stop() = 0;

    // The graphics adapter the game draws on; the host's device must use the same one.
    virtual LUID AdapterLuid() const = 0;
    // The eye the images show: the left eye, or the one the OpenXR source was set to read.
    virtual EyeInfo Eye() const = 0;
    // Whether its images are half the size the game draws (Pimax's client mirror); false: the game's own.
    virtual bool HalvesImages() const { return false; }
    // The copy delay a host's frame picker can start with when the source knows it (s;
    // FramePicker::SetStartCopyDelay); 0 if it doesn't.
    virtual double StartCopyDelayS() const { return 0; }
    // What the runtime reported of the headset when the source last started, game or no game; nothing if
    // it didn't read the headset then (the OpenXR source reads it only in its test), and by default. Any
    // thread, once Start has returned.
    virtual HeadsetReport Reported() const { return {}; }
    // Asks the next Start to show the headset a test of the source's own and read it, if no game is in VR
    // (the OpenXR source: a second of "Collecting headset info"). Others read it as they start anyway. Only
    // the OBS plugin asks, as its properties dialog opens. Any thread.
    virtual void RequestHeadsetTest() {}
    // The source's clock (seconds): the frames', the poses' and the arrival timing's. Cheap.
    virtual double Now() const = 0;

    // The newest frame (GameFrame::buffer < 0: none yet).
    virtual GameFrame LatestFrame() = 0;
    // The oldest frame newer than serial `after` whose image can be copied now; false if none. A
    // host that keeps every frame walks them with this; one that shows the newest takes LatestFrame.
    virtual bool NextFrame(uint64_t after, GameFrame* f) = 0;
    // Signalled (auto-reset) on new frames, for hosts that wait instead of polling.
    virtual HANDLE FrameEvent() const = 0;
    // No game frame for 2 s: the source does next to nothing and hosts should wait on FrameEvent.
    virtual bool Idle() const = 0;
    // The game's frame rate over the last 3 s, and frames arrived so far (never reset).
    virtual double SourceFps() const = 0;
    virtual uint64_t FramesArrived() const = 0;
    // The poses the drawn pose stage's feeding looks up (not counted in any stats).
    virtual const PoseLookup& RecordedPredictions() const = 0;

    // How wide (pixels) a stored image of the eye needs to be for the output to be shown 1:1 in its
    // middle, and the most memory one may take (bytes): a source that can scale its images keeps them
    // that size, or its own when that is near it, never above its own (a width of 0: its own); one that
    // can't ignores it. Any thread, before Start too.
    virtual void SetImageNeed(float width, double maxBytes) = 0;
    // The size (pixels) a copy of the newest frame's image takes with the needs SetImageNeed would get;
    // false until the source has had an image. Any thread.
    virtual bool CopySize(float width, double maxBytes, uint32_t* copyWidth, uint32_t* copyHeight) = 0;
    // The size (pixels) a copy of an image of this source, `imageWidth` x `imageHeight`, takes with the
    // needs SetImageNeed would get, whether or not the source runs. By default the image's own: a source
    // that copies its images whole. Any thread.
    virtual void StoredSize(
        uint32_t imageWidth,
        uint32_t imageHeight,
        float width,
        double maxBytes,
        uint32_t* copyWidth,
        uint32_t* copyHeight
    ) const {
        (void)width, (void)maxBytes;
        *copyWidth = imageWidth;
        *copyHeight = imageHeight;
    }
    // The host's device and context (the thread that owns the context).
    // Opens the source's images on `device` (again, if the source re-created them): call every 2 s.
    virtual void OpenImages(ID3D11Device* device) = 0;
    // Whether a frame's image can still be copied once the next frame has arrived. Then a host can
    // wait for the next frame to learn whether the frame will be shown before copying it. False by
    // default: the image may be gone by then (Pimax's client mirror is one image the game overwrites
    // about a frame later), so copy each frame as it arrives.
    virtual bool CanCopyAfterNextFrame() const { return false; }
    // Copies frame `f`'s image into `into` (made or re-made for it), on `context`; false if it can't
    // (no image, or it is gone). `shared`: `into` is to be opened by another device (FrameCopy).
    virtual bool CopyImage(
        ID3D11Device* device,
        ID3D11DeviceContext* context,
        const GameFrame& f,
        FrameCopy* into,
        bool shared
    ) = 0;

    // Lets go of the source's images the host's GPU has finished reading; call often (never waits).
    virtual void PollImages(ID3D11DeviceContext* context) = 0;
    // The host is about to let go of its device: the source lets go of what it opened on it.
    virtual void ReleaseImages() = 0;

    // The host calls these on its control thread for the footprint and the stats. ThreadCycles returns the
    // timestamp-counter cycles of the source's own thread so far. TakeStats writes the 10 s stats lines to
    // `lines`, or only resets the counts if `lines` is null, and returns its thread's wake-ups since the
    // last call.
    virtual const char* ThreadName() const = 0;
    virtual uint64_t ThreadCycles() = 0;
    virtual uint64_t TakeStats(double seconds, StatsLineSink* lines) = 0;
    // A debug trace of the source's own (poses, frames), to a file named `prefix` plus its own ending
    // (Pimax: `_pimax.csv`); false if it has none.
    virtual bool StartTrace(const wchar_t* /*prefix*/) { return false; }
    virtual void StopTrace() {}
};
