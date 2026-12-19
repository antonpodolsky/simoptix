// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_fixture.h"

#include <windows.h>

#include <cstdio>

#include "openxr_check_game.h"
#include "openxr_check_log.h"
#include "openxr_check_options.h"
#include "shared/performance/performance_reader.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"
#include "vr_mirror/frame_sources/openxr/openxr_d3d11.h"

namespace {

    // The folder of this program. Empty when Windows doesn't return the program's path.
    std::wstring ExeDir() {
        wchar_t self[MAX_PATH];
        const DWORD length = GetModuleFileNameW(nullptr, self, MAX_PATH);

        if (length == 0 || length == MAX_PATH) {
            return L"";
        }

        const std::wstring path = self;

        return path.substr(0, path.find_last_of(L'\\'));
    }

    // Loads the first OpenXR loader found: each of `candidates`, then the usual places.
    HMODULE LoadLoader(std::vector<std::wstring> candidates) {
        candidates.push_back(
            L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\SteamVR\\bin\\win64\\"
            L"openxr_loader.dll"
        );

        candidates.push_back(
            L"C:\\Program Files\\Pimax\\PVRHome\\Engine\\Binaries\\ThirdParty\\OpenXR\\win64\\"
            L"openxr_loader.dll"
        );

        for (const std::wstring& candidate : candidates) {
            const HMODULE loader = LoadLibraryExW(candidate.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);

            if (loader) {
                printf("loader: %ls\n", candidate.c_str());
                return loader;
            }
        }

        return nullptr;
    }

    // Waits up to `seconds` for the session to reach `want`; false on timeout or loss.
    bool WaitForState(XrInstance instance, PFN_xrPollEvent poll, XrSessionState want, double seconds) {
        const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000);

        while (GetTickCount64() < end) {
            XrEventDataBuffer event = {XR_TYPE_EVENT_DATA_BUFFER};

            while (poll(instance, &event) == XR_SUCCESS) {
                if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                    const auto* changed = reinterpret_cast<const XrEventDataSessionStateChanged*>(&event);
                    printf("  session state %d\n", static_cast<int>(changed->state));

                    if (changed->state == want) {
                        return true;
                    }

                    if (changed->state == XR_SESSION_STATE_LOSS_PENDING
                        || changed->state == XR_SESSION_STATE_EXITING) {
                        return false;
                    }
                }

                event = {XR_TYPE_EVENT_DATA_BUFFER};
            }

            Sleep(10);
        }

        return false;
    }

    // Sets the loader's variables for the layer to check: the installed copy, or the freshly built one.
    // False when Windows refused one of them.
    bool ChooseLayer(bool installed) {
        if (!SetEnvironmentVariableW(L"XR_LOADER_DEBUG", L"warn")) {
            return false;
        }

        if (installed) {
            printf("layer from: the registry (the installed copy)\n");
            return true;
        }

        // The freshly built layer, for this program only. An installed copy is kept out, so this checks
        // the build next to it.
        const std::wstring layerDir = ExeDir() + L"\\..";
        printf("layer from: %ls\n", layerDir.c_str());

        if (!SetEnvironmentVariableW(L"XR_API_LAYER_PATH", layerDir.c_str())) {
            return false;
        }

        if (!SetEnvironmentVariableW(L"XR_ENABLE_API_LAYERS", L"XR_APILAYER_SIMOPTIX_frame_source")) {
            return false;
        }

        return SetEnvironmentVariableW(L"DISABLE_XR_APILAYER_SIMOPTIX_frame_source", L"1") != FALSE;
    }

    void LocateViews(const GameRun& run, const XrFrameState& frameState, XrView located[2]) {
        XrViewLocateInfo locateInfo = {XR_TYPE_VIEW_LOCATE_INFO};
        locateInfo.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        locateInfo.displayTime = frameState.predictedDisplayTime;
        locateInfo.space = run.space;

        XrViewState viewState = {XR_TYPE_VIEW_STATE};
        uint32_t viewCount = 0;
        const XrResult
            locateResult = run.locateViews(run.session, &locateInfo, &viewState, 2, &viewCount, located);

        // Without tracking (headset on the desk) the poses are all zeros, which xrEndFrame refuses
        // (XR_ERROR_POSE_INVALID): send a neutral pose instead.
        const XrViewStateFlags valid = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;

        if (XR_FAILED(locateResult) || (viewState.viewStateFlags & valid) != valid) {
            for (int k = 0; k < 2; k++) {
                XrView& view = located[k];
                view.pose = {{0, 0, 0, 1}, {0, 0, 0}};

                if (view.fov.angleRight <= view.fov.angleLeft) {
                    view.fov = {-0.8f, 0.8f, 0.8f, -0.8f};
                }
            }
        }
    }

    void DrawEyes(
        const GameRun& run,
        int i,
        const XrView located[2],
        XrCompositionLayerProjectionView projectionViews[2]
    ) {
        for (uint32_t eye = 0; eye < 2; eye++) {
            uint32_t index = 0;

            // The swapchain calls aren't checked: an image that isn't drawn fails the comparison.
            (void)run.acquire(run.chains[eye], nullptr, &index);
            XrSwapchainImageWaitInfo waitInfo = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            waitInfo.timeout = XR_INFINITE_DURATION;
            (void)run.waitImage(run.chains[eye], &waitInfo);

            if (index < run.targets[eye].size() && run.targets[eye][index]) {
                float colour[4];
                CheckColour(i, static_cast<int>(eye), colour);
                run.context->ClearRenderTargetView(run.targets[eye][index].Get(), colour);
            }

            (void)run.release(run.chains[eye], nullptr);
            projectionViews[eye].pose = located[eye].pose;
            projectionViews[eye].fov = located[eye].fov;
            projectionViews[eye].subImage.swapchain = run.chains[eye];

            projectionViews[eye].subImage.imageRect.extent.width = static_cast<int32_t>(
                run.views[eye].recommendedImageRectWidth
            );

            projectionViews[eye].subImage.imageRect.extent.height = static_cast<int32_t>(
                run.views[eye].recommendedImageRectHeight
            );
        }
    }

    bool RunFrame(const GameRun& run, int i, OpenXrCheckCopies& copies) {
        XrFrameState frameState = {XR_TYPE_FRAME_STATE};

        if (!run.CheckCall(run.waitFrame(run.session, nullptr, &frameState), "xrWaitFrame")) {
            return false;
        }

        if (!run.CheckCall(run.beginFrame(run.session, nullptr), "xrBeginFrame")) {
            return false;
        }

        XrView located[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
        LocateViews(run, frameState, located);

        XrCompositionLayerProjectionView projectionViews[2] = {
            {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
            {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}
        };

        DrawEyes(run, i, located, projectionViews);
        run.scene.Draw(run.context.Get());

        XrCompositionLayerProjection layer = {XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space = run.space;
        layer.viewCount = 2;
        layer.views = projectionViews;

        const XrCompositionLayerBaseHeader* const layers[] = {
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer)
        };

        XrFrameEndInfo endInfo = {XR_TYPE_FRAME_END_INFO};
        endInfo.displayTime = frameState.predictedDisplayTime;
        endInfo.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        endInfo.layerCount = frameState.shouldRender ? 1 : 0;
        endInfo.layers = layers;

        if (frameState.shouldRender) {
            const XrPosef poses[2] = {projectionViews[0].pose, projectionViews[1].pose};
            const XrFovf fovs[2] = {projectionViews[0].fov, projectionViews[1].fov};
            copies.Submitted(i, frameState.predictedDisplayTime, poses, fovs);
        }

        return run.CheckCall(run.endFrame(run.session, &endInfo), "xrEndFrame");
    }

    void PrintPerformance(const PerformanceReading& reading) {
        printf(
            "  performance: %s, %d fps of %.1f, CPU %s %.2f ms (headroom %d%%), GPU %s %.2f ms (headroom "
            "%d%%)\n",
            reading.known ? "read" : "no reading",
            reading.fps,
            reading.targetFps,
            reading.cpuKnown ? "known" : "unknown",
            reading.cpuMs,
            reading.cpuHeadroom,
            reading.gpuKnown ? "known" : "unknown",
            reading.gpuMs,
            reading.gpuHeadroom
        );
    }

    RunOutcome RunFrames(const GameRun& run, int frameCount, OpenXrCheckCopies& copies, GameResult* result) {
        PerformanceReader performance;

        if (!WaitForState(run.instance, run.pollEvent, XR_SESSION_STATE_READY, 5.0)) {
            return RunOutcome::kNotReady;
        }

        XrSessionBeginInfo beginInfo = {XR_TYPE_SESSION_BEGIN_INFO};
        beginInfo.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

        if (!run.CheckCall(run.beginSession(run.session, &beginInfo), "xrBeginSession")) {
            return RunOutcome::kFailed;
        }

        for (int i = 0; i < frameCount; i++) {
            if (!RunFrame(run, i, copies)) {
                break;
            }

            result->framesEnded++;
            copies.Poll();
            performance.Read();
        }

        result->performance = performance.Read();
        PrintPerformance(result->performance);
        printf("  frames ended: %d of %d\n", result->framesEnded, frameCount);

        for (int i = 0; i < 20; i++) {  // the last copies' markers are only checked at later frames
            Sleep(10);
            copies.Poll();
        }

        result->copies = copies.Results();
        PrintResults(result->copies);

        // Neither is checked: xrEndSession fails when the session didn't stop.
        (void)run.requestExit(run.session);
        (void)WaitForState(run.instance, run.pollEvent, XR_SESSION_STATE_STOPPING, 3.0);
        (void)run.CheckCall(run.endSession(run.session), "xrEndSession");

        return RunOutcome::kRan;
    }

    // Starts the reader, on a device of its own, with the runtime's own time conversion (the layer asks for
    // the extension, as for the game).
    void StartReader(const GameRun& run, OpenXrCheckCopies& copies) {
        const bool srgb = run.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        const bool rgba = srgb || run.format == DXGI_FORMAT_R8G8B8A8_UNORM;

        if (!copies.Start(run.requirements.adapterLuid, rgba, srgb)) {
            run.errors->push_back("the reader's device was not made");
        }

        PFN_xrVoidFunction convert = nullptr;

        if (XR_SUCCEEDED(run.getProc(run.instance, "xrConvertWin32PerformanceCounterToTimeKHR", &convert))) {
            copies.SetClock(run.instance, reinterpret_cast<PFN_XrCounterToTime>(convert));
        }
    }

    // Runs the game, with the loader's `getProc`, for `frameCount` frames, and destroys what it made.
    RunOutcome RunGame(PFN_xrGetInstanceProcAddr getProc, int frameCount, GameResult* result) {
        OpenXrCheckCopies copies;  // declared first: a reader stays while the game destroys its session
        GameRun run;
        run.getProc = getProc;
        run.errors = &result->errors;
        const RunOutcome started = StartGame(run, &result->notReady);

        if (started != RunOutcome::kRan) {
            return started;
        }

        if (!CreateGameSession(run)) {
            return RunOutcome::kFailed;
        }

        StartReader(run, copies);
        const RunOutcome outcome = RunFrames(run, frameCount, copies, result);

        if (outcome == RunOutcome::kNotReady) {
            result->notReady = "the session didn't become ready in 5 s (headset asleep, or Pimax Play "
                               "closed?): no frames";
        }

        return outcome;
    }

}

void OpenXrCheckTest::SetUp() {
    std::string error;
    ASSERT_TRUE(TakeOpenXrTestLock(&error)) << error;

    ASSERT_TRUE(ChooseLayer(CheckOptions().installed))
        << "SetEnvironmentVariable failed (" << GetLastError() << ")";

    const HMODULE loader = LoadLoader(CheckOptions().loaders);

    if (!loader) {
        GTEST_SKIP() << "no OpenXR loader found; pass --loader <path>";
    }

    getProc_ = reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(loader, "xrGetInstanceProcAddr"));
    ASSERT_TRUE(getProc_) << "the loader has no xrGetInstanceProcAddr";
}

GameResult OpenXrCheckTest::PlayFrames(int frameCount) const {
    GameResult result;
    const std::wstring logBefore = NewestLayerLog();

    if (RunGame(getProc_, frameCount, &result) != RunOutcome::kRan) {
        return result;
    }

    Sleep(500);  // the layer's log writer, a thread of this process, writes the last lines
    const std::wstring log = NewestLayerLog();
    printf("the layer's log: %ls\n", log.empty() ? L"(none found)" : log.c_str());

    if (log != logBefore) {
        result.log = LogLines(log);
    }

    return result;
}
