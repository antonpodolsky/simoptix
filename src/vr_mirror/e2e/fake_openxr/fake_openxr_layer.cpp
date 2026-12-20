// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "fake_openxr_layer.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#include "shared/log.h"
#include "vr_mirror/frame_sources/openxr/openxr_layer_frames.h"
#include "vr_mirror/frame_sources/openxr/openxr_layer_log.h"
#include "vr_mirror/frame_sources/openxr/openxr_layer_timing.h"

namespace {

    int g_burstLines = 0;                  // StartLog's `burstLines`
    std::atomic<bool> g_burstDone{false};  // set when the burst has been logged

    // Logs g_burstLines lines from each of kBurstThreads threads. The threads wait for each other first,
    // so that they all log at the same moment, and this function returns when all of them are done.
    void LogBurst() {
        std::atomic<int> ready{0};
        std::vector<std::thread> threads;

        for (int t = 0; t < FakeOpenXrLayer::kBurstThreads; t++) {
            threads.emplace_back([t, &ready] {
                ready++;
                while (ready < FakeOpenXrLayer::kBurstThreads) {
                    YieldProcessor();
                }

                for (int i = 0; i < g_burstLines; i++) {
                    CoreLog("log burst: thread %d, line %d", t, i);
                }
            });
        }

        for (std::thread& thread : threads) {
            thread.join();
        }
    }

    // The fake's clock, handed to the layer as the runtime's time conversion.
    bool (*g_clock)(int64_t counter, int64_t* time) = nullptr;

    XrResult XRAPI_CALL CounterToTime(XrInstance, const LARGE_INTEGER* counter, XrTime* time) {
        int64_t t = 0;

        if (!g_clock || !counter || !time || !g_clock(counter->QuadPart, &t)) {
            return XR_ERROR_RUNTIME_FAILURE;
        }

        *time = t;
        return XR_SUCCESS;
    }

    // Handles the layer only compares: any value but 0 does.
    const XrInstance kInstance = reinterpret_cast<XrInstance>(uintptr_t{0x1});
    const XrSwapchain kSwapchain = reinterpret_cast<XrSwapchain>(uintptr_t{0x5c});

    int64_t Counter() {
        LARGE_INTEGER c;
        QueryPerformanceCounter(&c);
        return c.QuadPart;
    }

    XrPosef PoseOf(const openxr_share::Pose& p) {
        XrPosef pose = {};
        pose.orientation = {p.qx, p.qy, p.qz, p.qw};
        pose.position = {p.px, p.py, p.pz};
        return pose;
    }

    XrFovf FovOf(const openxr_share::Fov& f) {
        return {f.left, f.right, f.up, f.down};
    }

}

void FakeOpenXrLayer::StartLog(int burstLines) {
    NoteDllLoaded();
    StartLayerLog();
    g_burstLines = burstLines;
    FramesSetReaderCallback([](bool connected, bool debug) {
        SetLogReader(kFramesReader, connected, debug);

        if (connected && debug && g_burstLines > 0 && !g_burstDone.exchange(true)) {
            LogBurst();
        }
    });
    TimingSetReaderCallback([](bool connected, bool debug) {
        SetLogReader(kTimingReader, connected, debug);
    });
}

bool FakeOpenXrLayer::Start(
    ID3D11Device* device,
    int width,
    int height,
    int64_t displayPeriodNs,
    bool (*clock)(int64_t counter, int64_t* time)
) {
    Stop();
    width_ = width, height_ = height;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    desc.SampleDesc.Count = 1;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;

    for (int i = 0; i < kImages; i++) {
        if (FAILED(device->CreateTexture2D(&desc, nullptr, &images_[i]))) {
            return false;
        }

        if (FAILED(device->CreateRenderTargetView(images_[i].Get(), nullptr, &targets_[i]))) {
            return false;
        }
    }

    g_clock = clock;
    XrD3d11Binding binding = {XR_TYPE_GRAPHICS_BINDING_D3D11_KHR, nullptr, device};
    XrSessionCreateInfo session = {XR_TYPE_SESSION_CREATE_INFO};
    session.next = &binding;
    StartLogWriter();  // nothing without StartLog

    // As OpenXR allows: the game destroys only the session, and its swapchains go with it.
    for (int i = 0; i < other_.earlierSessions; i++) {
        FramesSessionCreated(kInstance, session, CounterToTime);
        MakeOtherSwapchains();
        FramesSessionDestroyed();
    }

    FramesSessionCreated(kInstance, session, CounterToTime);
    TimingSessionCreated(session);
    MakeOtherSwapchains();

    XrSwapchainCreateInfo swapchain = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
    swapchain.format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    swapchain.width = width, swapchain.height = height;
    swapchain.sampleCount = swapchain.faceCount = swapchain.arraySize = swapchain.mipCount = 1;
    FramesSwapchainCreated(kSwapchain, swapchain);

    XrD3d11SwapchainImage images[kImages];

    for (int i = 0; i < kImages; i++) {
        images[i] = {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR, nullptr, images_[i].Get()};
    }

    FramesSwapchainImages(kSwapchain, kImages, reinterpret_cast<const XrSwapchainImageBaseHeader*>(images));
    FramesDisplayPeriod(displayPeriodNs);
    displayPeriodNs_ = displayPeriodNs;
    nextImage_ = 0;
    started_ = true;

    return true;
}

void FakeOpenXrLayer::Stop() {
    if (!started_) {
        return;
    }

    FramesSwapchainDestroyed(kSwapchain);
    FramesSessionDestroyed();
    TimingSessionDestroyed();
    started_ = false;
}

void FakeOpenXrLayer::WaitFrame(const std::function<void()>& inRuntime) {
    TimingWaitCalled();
    inRuntime();
    TimingWaitReturned(displayPeriodNs_);
}

void FakeOpenXrLayer::BeginFrame() {
    TimingFrameBegun();
}

ID3D11RenderTargetView* FakeOpenXrLayer::Acquire() {
    const int image = nextImage_;
    nextImage_ = (nextImage_ + 1) % kImages;
    FramesImageAcquired(kSwapchain, static_cast<uint32_t>(image));
    return targets_[image].Get();
}

void FakeOpenXrLayer::Release() {
    FramesImageReleased(kSwapchain);
}

void FakeOpenXrLayer::EndFrame(const FrameEnd& frame, const std::function<void()>& inRuntime) {
    XrCompositionLayerProjectionView views[2] = {};

    for (int eye = 0; eye < 2; eye++) {
        views[eye].type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
        views[eye].pose = PoseOf(frame.eye[eye]);
        views[eye].fov = FovOf(frame.fov[eye]);
        views[eye].subImage.swapchain = kSwapchain;
        views[eye].subImage.imageRect = {{0, 0}, {width_, height_}};
    }

    XrCompositionLayerProjection projection = {XR_TYPE_COMPOSITION_LAYER_PROJECTION};
    projection.viewCount = 2;
    projection.views = views;
    const XrCompositionLayerBaseHeader* layers[] = {
        reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection),
    };

    XrFrameEndInfo info = {XR_TYPE_FRAME_END_INFO};
    info.displayTime = frame.displayTime;
    info.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
    info.layerCount = 1;
    info.layers = layers;

    const FrameImage image = FramesEnding(info);
    TimingFrameEnding();
    inRuntime();
    TimingFrameEnded(true);
    FramesEnded(info, image, Counter());
}

OpenXrPublisherStats FakeOpenXrLayer::TakeStats() {
    OpenXrPublisherStats stats;
    FramesTakeStats(&stats);
    return stats;
}

OpenXrFrameTimingStats FakeOpenXrLayer::TakeTimingStats() {
    OpenXrFrameTimingStats stats;
    TimingTakeStats(&stats);  // leaves `stats` at zero while the frame timing isn't running
    return stats;
}

void FakeOpenXrLayer::MakeOtherSwapchains() {
    XrSwapchainCreateInfo info = {XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    info.width = info.height = 256;
    info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;

    for (int i = 0; i < other_.perSession; i++) {
        FramesSwapchainCreated(reinterpret_cast<XrSwapchain>(otherSwapchain_++), info);
    }
}
