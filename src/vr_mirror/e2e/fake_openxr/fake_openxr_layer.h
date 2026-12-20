// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// FakeOpenXrLayer: the OpenXR layer's own frame code
// (src\vr_mirror\frame_sources\openxr\openxr_layer_frames.*) and frame timing (openxr_layer_timing.*) driven
// as the game's OpenXR calls drive them in LMU: one D3D11 session with the runtime's time conversion, one
// swapchain of three images for the left eye (LMU's size and format), and per frame the image acquired, drawn
// into, released, and the frame ended with its display time and both eyes. The layer picks the image a frame
// shows, copies it and publishes the frame, exactly as in the game. While the performance overlay reads, the
// layer also times the frames that WaitFrame and BeginFrame start.
//
// The runtime's side is faked: images are handed out in turn, and what happens while xrEndFrame is in
// the runtime is the caller's (a runtime that holds the call, a game thread that goes on meanwhile).
// Knows nothing about the fake game's timing, motion or image.
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <functional>

#include "vr_mirror/frame_sources/openxr/openxr_frame_timing.h"
#include "vr_mirror/frame_sources/openxr/openxr_publisher.h"
#include "vr_mirror/frame_sources/openxr/openxr_share.h"

class FakeOpenXrLayer {
public:
    static constexpr int kImages = 3;  // the runtime's swapchain images (Pimax's runtime makes three)

    // What the game passes to xrEndFrame for its one projection layer.
    struct FrameEnd {
        int64_t displayTime = 0;  // XrTime (ns)
        openxr_share::Pose eye[2];
        openxr_share::Fov fov[2];
    };

    ~FakeOpenXrLayer() { Stop(); }

    // Starts the layer's own log in %LOCALAPPDATA%\simoptix, as the layer starts it in a game
    // (openxr_layer_entry.cpp). The layer writes its log while a reader of the frames or of the frame times
    // has Debug on (openxr_layer_log.h). If `burstLines` is above 0, kBurstThreads threads each log that
    // many lines at the same moment, the first time that VR Mirror connects with Debug on. The local files
    // test checks that the layer writes every one of them. Call it once, before Start.
    static constexpr int kBurstThreads = 4;
    static void StartLog(int burstLines);

    // The swapchains that a game makes beside the one of its left eye, for menus or hands for example.
    struct OtherSwapchains {
        int perSession = 0;       // made before the left eye's
        int earlierSessions = 0;  // sessions that end, with their swapchains, before the one that Start
                                  // leaves
    };

    // Sets what Start makes. Call it before Start.
    void SetOtherSwapchains(const OtherSwapchains& other) { other_ = other; }

    // The game's session begins: the layer starts publishing. `clock` converts a performance-counter
    // value to XrTime, as the runtime's xrConvertWin32PerformanceCounterToTimeKHR does.
    bool Start(
        ID3D11Device* device,
        int width,
        int height,
        int64_t displayPeriodNs,
        bool (*clock)(int64_t counter, int64_t* time)
    );

    // The session ends: the layer stops and lets go of the shared memory.
    void Stop();

    // xrWaitFrame, with `inRuntime` the wait in the runtime; then xrBeginFrame, on the thread that ends the
    // frames.
    void WaitFrame(const std::function<void()>& inRuntime);
    void BeginFrame();

    // xrAcquireSwapchainImage: the next image in turn, as a render target to draw into.
    ID3D11RenderTargetView* Acquire();
    // xrReleaseSwapchainImage: the oldest image acquired goes back to the runtime.
    void Release();
    // xrEndFrame; `inRuntime` runs while the call is in the runtime, before it returns to the layer.
    void EndFrame(const FrameEnd& frame, const std::function<void()>& inRuntime);

    // The layer's numbers since the last call.
    OpenXrPublisherStats TakeStats();
    // Returns the frame timing's counts since the last call: the frames timed for the performance overlay.
    OpenXrFrameTimingStats TakeTimingStats();

private:
    void MakeOtherSwapchains();

    Microsoft::WRL::ComPtr<ID3D11Texture2D> images_[kImages];
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> targets_[kImages];
    int width_ = 0, height_ = 0;
    int64_t displayPeriodNs_ = 0;
    OtherSwapchains other_;
    uintptr_t otherSwapchain_ = 0x100;  // the next one's handle: no two have the same
    int nextImage_ = 0;                 // the image the next acquire hands out
    bool started_ = false;
};
