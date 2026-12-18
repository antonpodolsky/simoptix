// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// openxr_check: runs the OpenXR layer the way the game will, before it goes anywhere near the game.
// It loads a real OpenXR loader (SteamVR's, or the one given), turns the freshly built layer on for
// itself only (environment variables, no registry), and acts like Le Mans Ultimate: the same application
// name and extensions, a D3D11 session, one swapchain per eye in the game's format and usage, and five
// seconds of frames, each eye cleared to a colour that encodes the frame's number and the eye. Meanwhile
// it reads what the layer publishes, as two VR Mirror sources showing the two eyes do, on a device of its
// own (openxr_check_copies.h): every frame's record must hold what was submitted, nearly every frame's
// image of each eye must be copied, and every copy read back must show its own frame and eye; the layer's
// clock reading must match the runtime's conversion. It also reads the frame times the layer writes for
// the performance overlay, as the overlay does (shared\performance\performance_reader.h): after the first
// seconds of frames, the frame rate, the target and both the CPU and the GPU time must be known. The layer
// only wakes up in a program called "Le Mans Ultimate.exe", which is why the build gives this program that
// name. It is not the game and touches no game file. Then it reads the layer's log of the run, whose path it
// prints at the end, the newest %LOCALAPPDATA%\simoptix\openxr_frame_source_<time>.log: it must hold the
// runtime, the time conversion, the session, both swapchains, the frame layout, the frame source's lines
// and no error. It is one GoogleTest test, skipped when there is no OpenXR loader, no runtime or no headset.
// If the headset isn't ready (asleep, Pimax Play closed), the session never starts its frames: the test
// still makes and destroys everything else, and then is skipped.
//
// Usage: "Le Mans Ultimate.exe" [GoogleTest's options] [--loader <path to openxr_loader.dll>]
// [--frames <count>] [--installed]
// (--frames 1100 runs past the layer's first 10 s frame-rate and frame source lines. --installed checks
// the installed copy instead, found through the registry as the game finds it: install.bat first.)
#include <windows.h>
#include <d3d11.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <vector>

#include "openxr_check_copies.h"
#include "openxr_check_game.h"
#include "openxr_check_log.h"
#include "openxr_d3d11.h"
#include "shared/performance/performance_reader.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"

namespace {

    constexpr int kDefaultFrames = 450;  // five seconds at 90 Hz (the layer makes its textures in the first)
    // Frames before the performance reading must be known: the layer starts timing at the reader's first
    // sign, and a reading comes once a second (three seconds at 90 Hz).
    constexpr int kPerformanceFrames = 270;

    // The program's own options (wmain).
    struct Options {
        std::vector<std::wstring> loaders;  // --loader, tried before the usual places
        int frames = kDefaultFrames;
        bool installed = false;
    };

    Options g_options;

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
        ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000);

        while (GetTickCount64() < end) {
            XrEventDataBuffer e = {XR_TYPE_EVENT_DATA_BUFFER};

            while (poll(instance, &e) == XR_SUCCESS) {
                if (e.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                    auto* s = reinterpret_cast<XrEventDataSessionStateChanged*>(&e);
                    printf("  session state %d\n", static_cast<int>(s->state));

                    if (s->state == want) {
                        return true;
                    }

                    if (s->state == XR_SESSION_STATE_LOSS_PENDING || s->state == XR_SESSION_STATE_EXITING) {
                        return false;
                    }
                }

                e = {XR_TYPE_EVENT_DATA_BUFFER};
            }

            Sleep(10);
        }

        return false;
    }

    // Sets the loader's variables for the layer to check: the installed copy, or the freshly built one.
    // False when Windows refused one of them.
    bool ChooseLayer(bool installed) {
        bool set = SetEnvironmentVariableW(L"XR_LOADER_DEBUG", L"warn");

        if (installed) {
            printf("layer from: the registry (the installed copy)\n");
        } else {
            // The freshly built layer, for this program only. An installed copy is kept out, so this checks
            // the build next to it.
            const std::wstring layerDir = ExeDir() + L"\\..";

            set = set && SetEnvironmentVariableW(L"XR_API_LAYER_PATH", layerDir.c_str())
                  && SetEnvironmentVariableW(L"XR_ENABLE_API_LAYERS", L"XR_APILAYER_SIMOPTIX_frame_source")
                  && SetEnvironmentVariableW(L"DISABLE_XR_APILAYER_SIMOPTIX_frame_source", L"1");

            printf("layer from: %ls\n", layerDir.c_str());
        }

        return set;
    }

    void LocateViews(const GameRun& run, const XrFrameState& fs, XrView located[2]) {
        XrViewLocateInfo li = {XR_TYPE_VIEW_LOCATE_INFO};
        li.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        li.displayTime = fs.predictedDisplayTime;
        li.space = run.space;

        XrViewState vs = {XR_TYPE_VIEW_STATE};
        uint32_t n = 0;
        XrResult lr = run.locateViews(run.session, &li, &vs, 2, &n, located);

        // Without tracking (headset on the desk) the poses are all zeros, which xrEndFrame refuses
        // (XR_ERROR_POSE_INVALID): send a neutral pose instead.
        const XrViewStateFlags valid = XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT;

        if (XR_FAILED(lr) || (vs.viewStateFlags & valid) != valid) {
            for (int k = 0; k < 2; k++) {
                XrView& v = located[k];
                v.pose = {{0, 0, 0, 1}, {0, 0, 0}};

                if (v.fov.angleRight <= v.fov.angleLeft) {
                    v.fov = {-0.8f, 0.8f, 0.8f, -0.8f};
                }
            }
        }
    }

    void
    DrawEyes(const GameRun& run, int i, const XrView located[2], XrCompositionLayerProjectionView pv[2]) {
        for (uint32_t eye = 0; eye < 2; eye++) {
            uint32_t index = 0;
            run.acquire(run.chains[eye], nullptr, &index);
            XrSwapchainImageWaitInfo wi = {XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
            wi.timeout = XR_INFINITE_DURATION;
            run.waitImage(run.chains[eye], &wi);

            if (index < run.targets[eye].size() && run.targets[eye][index]) {
                float colour[4];
                CheckColour(i, static_cast<int>(eye), colour);
                run.context->ClearRenderTargetView(run.targets[eye][index].Get(), colour);
            }

            run.release(run.chains[eye], nullptr);
            pv[eye].pose = located[eye].pose;
            pv[eye].fov = located[eye].fov;
            pv[eye].subImage.swapchain = run.chains[eye];

            pv[eye].subImage.imageRect.extent.width = static_cast<int32_t>(
                run.views[eye].recommendedImageRectWidth
            );

            pv[eye].subImage.imageRect.extent.height = static_cast<int32_t>(
                run.views[eye].recommendedImageRectHeight
            );
        }
    }

    bool RunFrame(const GameRun& run, int i, OpenXrCheckCopies& copies) {
        XrFrameState fs = {XR_TYPE_FRAME_STATE};

        if (XR_FAILED(run.waitFrame(run.session, nullptr, &fs))) {
            return false;
        }

        if (XR_FAILED(run.beginFrame(run.session, nullptr))) {
            return false;
        }

        XrView located[2] = {{XR_TYPE_VIEW}, {XR_TYPE_VIEW}};
        LocateViews(run, fs, located);

        XrCompositionLayerProjectionView pv[2] = {
            {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},
            {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}
        };

        DrawEyes(run, i, located, pv);

        XrCompositionLayerProjection layer = {XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        layer.space = run.space;
        layer.viewCount = 2;
        layer.views = pv;

        const XrCompositionLayerBaseHeader* layers[] = {
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&layer)
        };

        XrFrameEndInfo ei = {XR_TYPE_FRAME_END_INFO};
        ei.displayTime = fs.predictedDisplayTime;
        ei.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        ei.layerCount = fs.shouldRender ? 1 : 0;
        ei.layers = layers;

        if (fs.shouldRender) {
            const XrPosef poses[2] = {pv[0].pose, pv[1].pose};
            const XrFovf fovs[2] = {pv[0].fov, pv[1].fov};
            copies.Submitted(i, fs.predictedDisplayTime, poses, fovs);
        }

        if (!Succeeded(run.endFrame(run.session, &ei), "xrEndFrame")) {
            return false;
        }

        return true;
    }

    // The last reading the performance overlay would show.
    void ReportPerformance(const PerformanceReading& r, int framesEnded) {
        printf(
            "  performance: %s, %d fps of %.1f, CPU %s %.2f ms (headroom %d%%), GPU %s %.2f ms (headroom "
            "%d%%)\n",
            r.known ? "read" : "no reading",
            r.fps,
            r.targetFps,
            r.cpuKnown ? "known" : "unknown",
            r.cpuMs,
            r.cpuHeadroom,
            r.gpuKnown ? "known" : "unknown",
            r.gpuMs,
            r.gpuHeadroom
        );

        const bool complete = r.known && r.fps > 0 && r.targetFps > 0 && r.cpuKnown && r.gpuKnown;

        if (framesEnded >= kPerformanceFrames) {
            EXPECT_TRUE(
                complete
            ) << "performance: the frame rate, the target, the CPU time or the GPU time is "
                 "not known";
        }
    }

    RunOutcome RunFrames(const GameRun& run, int frameCount, OpenXrCheckCopies& copies) {
        PerformanceReader performance;
        int framesEnded = 0;

        if (!WaitForState(run.instance, run.pollEvent, XR_SESSION_STATE_READY, 5.0)) {
            return RunOutcome::kNotReady;
        }

        XrSessionBeginInfo bi = {XR_TYPE_SESSION_BEGIN_INFO};
        bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

        if (!Succeeded(run.beginSession(run.session, &bi), "xrBeginSession")) {
            return RunOutcome::kFailed;
        }

        for (int i = 0; i < frameCount; i++) {
            if (!RunFrame(run, i, copies)) {
                break;
            }

            framesEnded++;
            copies.Poll();
            performance.Read();
        }

        ReportPerformance(performance.Read(), framesEnded);

        printf("  frames ended: %d of %d\n", framesEnded, frameCount);

        for (int i = 0; i < 20; i++) {  // the last copies' markers are only checked at later frames
            Sleep(10);
            copies.Poll();
        }

        copies.Report();
        run.requestExit(run.session);
        WaitForState(run.instance, run.pollEvent, XR_SESSION_STATE_STOPPING, 3.0);
        Succeeded(run.endSession(run.session), "xrEndSession");

        return RunOutcome::kRan;
    }

    // Starts the reader, on a device of its own, with the runtime's own time conversion (the layer asks for
    // the extension, as for the game).
    void StartReader(const GameRun& run, OpenXrCheckCopies& copies) {
        const bool srgb = run.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        const bool rgba = srgb || run.format == DXGI_FORMAT_R8G8B8A8_UNORM;
        EXPECT_TRUE(copies.Start(run.reqs.adapterLuid, rgba, srgb)) << "the reader's device was not made";

        PFN_xrVoidFunction convert = nullptr;

        if (XR_SUCCEEDED(run.getProc(run.instance, "xrConvertWin32PerformanceCounterToTimeKHR", &convert))) {
            copies.SetClock(run.instance, reinterpret_cast<PFN_XrCounterToTime>(convert));
        }
    }

    // Runs the game, with the loader's `getProc`, for `frameCount` frames, and destroys what it made. The
    // reason for kNotReady goes into `skipReason`.
    RunOutcome RunGame(PFN_xrGetInstanceProcAddr getProc, int frameCount, std::string* skipReason) {
        OpenXrCheckCopies copies;  // declared first: a reader stays while the game destroys its session
        GameRun run;
        run.getProc = getProc;
        const RunOutcome started = StartGame(run, skipReason);

        if (started != RunOutcome::kRan) {
            return started;
        }

        if (!CreateGameSession(run)) {
            return RunOutcome::kFailed;
        }

        StartReader(run, copies);
        const RunOutcome outcome = RunFrames(run, frameCount, copies);

        if (outcome == RunOutcome::kNotReady) {
            *skipReason = "the session didn't become ready in 5 s (headset asleep, or Pimax Play closed?): "
                          "no frames";
        }

        return outcome;
    }

    // The layer as the game runs it (the comment at the top of this file).
    TEST(OpenXrCheck, LayerAsInTheGame) {
        std::string lockError;
        ASSERT_TRUE(TakeOpenXrTestLock(&lockError)) << lockError;
        ASSERT_TRUE(ChooseLayer(g_options.installed))
            << "SetEnvironmentVariable failed (" << GetLastError() << ")";

        const HMODULE loader = LoadLoader(g_options.loaders);

        if (!loader) {
            GTEST_SKIP() << "no OpenXR loader found; pass --loader <path>";
        }

        const auto getProc = reinterpret_cast<PFN_xrGetInstanceProcAddr>(
            GetProcAddress(loader, "xrGetInstanceProcAddr")
        );
        ASSERT_TRUE(getProc) << "the loader has no xrGetInstanceProcAddr";

        const std::wstring logBefore = NewestLayerLog();
        std::string skipReason;
        const RunOutcome outcome = RunGame(getProc, g_options.frames, &skipReason);

        if (outcome == RunOutcome::kNotReady) {
            GTEST_SKIP() << skipReason;
        }

        if (outcome == RunOutcome::kFailed) {
            return;
        }

        Sleep(500);  // the layer's log writer, a thread of this process, writes the last lines
        const std::wstring log = NewestLayerLog();
        printf("the layer's log: %ls\n", log.empty() ? L"(none found)" : log.c_str());
        ASSERT_TRUE(!log.empty() && log != logBefore) << "the layer wrote no log of this run";
        CheckLayerLog(log);
    }

}

int wmain(int argc, wchar_t** argv) {
    testing::InitGoogleTest(&argc, argv);

    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"--loader") == 0 && i + 1 < argc) {
            g_options.loaders.push_back(argv[++i]);
        } else if (wcscmp(argv[i], L"--frames") == 0 && i + 1 < argc) {
            g_options.frames = _wtoi(argv[++i]);
        } else if (wcscmp(argv[i], L"--installed") == 0) {
            g_options.installed = true;
        } else {
            printf("unknown option: %ls\n", argv[i]);

            return 1;
        }
    }

    return RUN_ALL_TESTS();
}
