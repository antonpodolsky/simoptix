// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// layer_check: runs the OpenXR layer the way the game will, before it goes anywhere near the game.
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
#include <dxgi.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

#include "openxr_check_copies.h"
#include "openxr_d3d11.h"
#include "shared/local_files.h"
#include "shared/performance/performance_reader.h"
#include "vr_mirror/e2e/fake_game/openxr_game_lock.h"

namespace {

    constexpr int64_t kGameFormat = 29;  // DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, what LMU asks for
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
    PFN_xrGetInstanceProcAddr g_gipa = nullptr;

    template <typename Fn>
    Fn Get(XrInstance instance, const char* name) {
        PFN_xrVoidFunction f = nullptr;
        const XrResult r = g_gipa(instance, name, &f);
        EXPECT_TRUE(XR_SUCCEEDED(r) && f) << name << ": not found (" << static_cast<int>(r) << ")";
        return reinterpret_cast<Fn>(f);
    }

    // Whether the OpenXR call `call` returned success with `r`. A failure fails the test.
    bool Succeeded(XrResult r, const char* call) {
        EXPECT_TRUE(XR_SUCCEEDED(r)) << call << " failed (" << static_cast<int>(r) << ")";
        return XR_SUCCEEDED(r);
    }

    std::wstring ExeDir() {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring p = path;
        return p.substr(0, p.find_last_of(L'\\'));
    }

    HMODULE LoadLoader() {
        std::vector<std::wstring> candidates = g_options.loaders;

        candidates.push_back(
            L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\SteamVR\\bin\\win64\\"
            L"openxr_loader.dll"
        );

        candidates.push_back(
            L"C:\\Program Files\\Pimax\\PVRHome\\Engine\\Binaries\\ThirdParty\\OpenXR\\win64\\"
            L"openxr_loader.dll"
        );

        for (const std::wstring& c : candidates) {
            HMODULE m = LoadLibraryExW(c.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
            if (m) {
                printf("loader: %ls\n", c.c_str());
                return m;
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

    struct GameRun {
        PFN_xrDestroyInstance destroyInstance = nullptr;
        PFN_xrGetSystem getSystem = nullptr;
        PFN_xrEnumerateViewConfigurationViews enumViews = nullptr;
        PFN_XrGetD3d11Requirements getReqs = nullptr;
        PFN_xrCreateSession createSession = nullptr;
        PFN_xrDestroySession destroySession = nullptr;
        PFN_xrBeginSession beginSession = nullptr;
        PFN_xrEndSession endSession = nullptr;
        PFN_xrRequestExitSession requestExit = nullptr;
        PFN_xrPollEvent pollEvent = nullptr;
        PFN_xrEnumerateSwapchainFormats enumFormats = nullptr;
        PFN_xrCreateSwapchain createSwapchain = nullptr;
        PFN_xrDestroySwapchain destroySwapchain = nullptr;
        PFN_xrEnumerateSwapchainImages enumImages = nullptr;
        PFN_xrAcquireSwapchainImage acquire = nullptr;
        PFN_xrWaitSwapchainImage waitImage = nullptr;
        PFN_xrReleaseSwapchainImage release = nullptr;
        PFN_xrCreateReferenceSpace createSpace = nullptr;
        PFN_xrDestroySpace destroySpace = nullptr;
        PFN_xrWaitFrame waitFrame = nullptr;
        PFN_xrBeginFrame beginFrame = nullptr;
        PFN_xrEndFrame endFrame = nullptr;
        PFN_xrLocateViews locateViews = nullptr;

        XrInstance instance = XR_NULL_HANDLE;
        XrSystemId system = XR_NULL_SYSTEM_ID;
        XrViewConfigurationView views[2] = {
            {XR_TYPE_VIEW_CONFIGURATION_VIEW},
            {XR_TYPE_VIEW_CONFIGURATION_VIEW}
        };

        uint32_t viewCount = 0;
        XrD3d11Requirements reqs = {XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        XrSession session = XR_NULL_HANDLE;
        int64_t format = 0;
        XrSwapchain chains[2] = {};
        std::vector<ID3D11RenderTargetView*> targets[2];
        XrSpace space = XR_NULL_HANDLE;
    };

    void ChooseLayer(bool installed) {
        if (installed) {
            printf("layer from: the registry (the installed copy)\n");
        } else {
            // The freshly built layer, for this program only. An installed copy is kept out, so this checks
            // the build next to it.
            std::wstring layerDir = ExeDir() + L"\\..";
            SetEnvironmentVariableW(L"XR_API_LAYER_PATH", layerDir.c_str());
            SetEnvironmentVariableW(L"XR_ENABLE_API_LAYERS", L"XR_APILAYER_SIMOPTIX_frame_source");
            SetEnvironmentVariableW(L"DISABLE_XR_APILAYER_SIMOPTIX_frame_source", L"1");
            printf("layer from: %ls\n", layerDir.c_str());
        }
    }

    XrResult CreateGameInstance(PFN_xrCreateInstance createInstance, XrInstance* instance) {
        const char* extensions[] = {"XR_KHR_D3D11_enable"};
        XrInstanceCreateInfo ci = {XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy_s(ci.applicationInfo.applicationName, "LeMansUltimate");
        ci.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
        ci.enabledExtensionCount = 1;
        ci.enabledExtensionNames = extensions;
        return createInstance(&ci, instance);
    }

    void LoadCalls(GameRun& run) {
        const XrInstance instance = run.instance;
        run.destroyInstance = Get<PFN_xrDestroyInstance>(instance, "xrDestroyInstance");
        run.getSystem = Get<PFN_xrGetSystem>(instance, "xrGetSystem");
        run.enumViews = Get<PFN_xrEnumerateViewConfigurationViews>(
            instance,
            "xrEnumerateViewConfigurationViews"
        );

        run.getReqs = Get<PFN_XrGetD3d11Requirements>(instance, "xrGetD3D11GraphicsRequirementsKHR");
        run.createSession = Get<PFN_xrCreateSession>(instance, "xrCreateSession");
        run.destroySession = Get<PFN_xrDestroySession>(instance, "xrDestroySession");
        run.beginSession = Get<PFN_xrBeginSession>(instance, "xrBeginSession");
        run.endSession = Get<PFN_xrEndSession>(instance, "xrEndSession");
        run.requestExit = Get<PFN_xrRequestExitSession>(instance, "xrRequestExitSession");
        run.pollEvent = Get<PFN_xrPollEvent>(instance, "xrPollEvent");
        run.enumFormats = Get<PFN_xrEnumerateSwapchainFormats>(instance, "xrEnumerateSwapchainFormats");
        run.createSwapchain = Get<PFN_xrCreateSwapchain>(instance, "xrCreateSwapchain");
        run.destroySwapchain = Get<PFN_xrDestroySwapchain>(instance, "xrDestroySwapchain");
        run.enumImages = Get<PFN_xrEnumerateSwapchainImages>(instance, "xrEnumerateSwapchainImages");
        run.acquire = Get<PFN_xrAcquireSwapchainImage>(instance, "xrAcquireSwapchainImage");
        run.waitImage = Get<PFN_xrWaitSwapchainImage>(instance, "xrWaitSwapchainImage");
        run.release = Get<PFN_xrReleaseSwapchainImage>(instance, "xrReleaseSwapchainImage");
        run.createSpace = Get<PFN_xrCreateReferenceSpace>(instance, "xrCreateReferenceSpace");
        run.destroySpace = Get<PFN_xrDestroySpace>(instance, "xrDestroySpace");
        run.waitFrame = Get<PFN_xrWaitFrame>(instance, "xrWaitFrame");
        run.beginFrame = Get<PFN_xrBeginFrame>(instance, "xrBeginFrame");
        run.endFrame = Get<PFN_xrEndFrame>(instance, "xrEndFrame");
        run.locateViews = Get<PFN_xrLocateViews>(instance, "xrLocateViews");
    }

    bool CreateDevice(GameRun& run) {
        IDXGIFactory1* factory = nullptr;
        IDXGIAdapter1* adapter = nullptr;
        CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory));
        for (UINT i = 0; factory && factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; i++) {
            DXGI_ADAPTER_DESC1 d;
            adapter->GetDesc1(&d);
            if (memcmp(&d.AdapterLuid, &run.reqs.adapterLuid, sizeof(LUID)) == 0) {
                break;
            }
            adapter->Release();
            adapter = nullptr;
        }

        HRESULT hr = D3D11CreateDevice(
            adapter,
            adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            0,
            nullptr,
            0,
            D3D11_SDK_VERSION,
            &run.device,
            nullptr,
            &run.context
        );

        if (adapter) {
            adapter->Release();
        }
        if (factory) {
            factory->Release();
        }
        if (FAILED(hr)) {
            ADD_FAILURE() << "D3D11CreateDevice failed (" << std::hex << std::showbase << hr << ")";
            return false;
        }

        return true;
    }

    void ChooseFormat(GameRun& run) {
        uint32_t formatCount = 0;
        run.enumFormats(run.session, 0, &formatCount, nullptr);
        std::vector<int64_t> formats(formatCount);
        run.enumFormats(run.session, formatCount, &formatCount, formats.data());
        run.format = formats.empty() ? kGameFormat : formats[0];
        for (int64_t f : formats) {
            if (f == kGameFormat) {
                run.format = f;
            }
        }
    }

    void CreateSwapchains(GameRun& run) {
        for (uint32_t eye = 0; eye < 2 && eye < run.viewCount; eye++) {
            XrSwapchainCreateInfo sc = {XR_TYPE_SWAPCHAIN_CREATE_INFO};

            // LMU's: drawn into and copied into, not sampled (0x11).
            sc.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
            sc.format = run.format;
            sc.sampleCount = 1;
            sc.width = run.views[eye].recommendedImageRectWidth;
            sc.height = run.views[eye].recommendedImageRectHeight;
            sc.faceCount = 1;
            sc.arraySize = 1;
            sc.mipCount = 1;

            if (!Succeeded(run.createSwapchain(run.session, &sc, &run.chains[eye]), "xrCreateSwapchain")) {
                continue;
            }

            uint32_t n = 0;
            run.enumImages(run.chains[eye], 0, &n, nullptr);
            std::vector<XrD3d11SwapchainImage> images(n, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
            run.enumImages(
                run.chains[eye],
                n,
                &n,
                reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())
            );

            for (const XrD3d11SwapchainImage& img : images) {
                D3D11_RENDER_TARGET_VIEW_DESC rd = {};
                rd.Format = static_cast<DXGI_FORMAT>(run.format);
                rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
                ID3D11RenderTargetView* rtv = nullptr;
                run.device->CreateRenderTargetView(img.texture, &rd, &rtv);
                run.targets[eye].push_back(rtv);  // may be null: that image is then left as it is
            }
        }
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
                run.context->ClearRenderTargetView(run.targets[eye][index], colour);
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
            ) << "performance: the frame rate, target, CPU and GPU time should all be known";
        }
    }

    enum class Frames { kNotReady, kNotBegun, kRan };

    Frames RunFrames(const GameRun& run, int frameCount, OpenXrCheckCopies& copies) {
        PerformanceReader performance;
        int framesEnded = 0;
        if (!WaitForState(run.instance, run.pollEvent, XR_SESSION_STATE_READY, 5.0)) {
            return Frames::kNotReady;
        }

        XrSessionBeginInfo bi = {XR_TYPE_SESSION_BEGIN_INFO};
        bi.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;

        if (!Succeeded(run.beginSession(run.session, &bi), "xrBeginSession")) {
            return Frames::kNotBegun;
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
        return Frames::kRan;
    }

    void ReleaseAll(GameRun& run) {
        if (run.space) {
            run.destroySpace(run.space);
        }
        for (uint32_t eye = 0; eye < 2; eye++) {
            for (ID3D11RenderTargetView* t : run.targets[eye]) {
                if (t) {
                    t->Release();
                }
            }

            if (run.chains[eye]) {
                Succeeded(run.destroySwapchain(run.chains[eye]), "xrDestroySwapchain");
            }
        }

        Succeeded(run.destroySession(run.session), "xrDestroySession");
        Succeeded(run.destroyInstance(run.instance), "xrDestroyInstance");
        run.context->Release();
        run.device->Release();
    }

    // The newest layer log, or "" if there is none.
    std::wstring NewestLayerLog() {
        wchar_t path[MAX_PATH] = L"";
        return NewestLocalFile(LocalFileKind::kLayerLog, path, MAX_PATH) ? path : L"";
    }

    // What the layer logs only on a failure (CoreLogError's lines in vr_mirror\frame_sources\openxr\).
    constexpr const char* kLayerErrors[] = {
        " failed: ",
        "not created",
        "not made",
        "not mapped",
        "not tracked",
        "no frames for VR Mirror",
        "no performance overlay",
        "stopped by an unexpected error",
        "handshake refused",
        "the loader passed layer",
    };

    // Checks the layer's log of a run with frames: it holds the runtime, the time conversion, the session,
    // both swapchains, the frame layout, the frame source's lines, and no error.
    void CheckLayerLog(const std::wstring& path) {
        std::ifstream file(path);
        std::vector<std::string> lines;

        for (std::string line; std::getline(file, line);) {
            lines.push_back(line);
        }

        const auto count = [&](const std::regex& pattern) {
            int n = 0;

            for (const std::string& line : lines) {
                n += std::regex_search(line, pattern) ? 1 : 0;
            }

            return n;
        };

        const auto has = [&](const char* pattern) { return count(std::regex(pattern)) > 0; };
        EXPECT_TRUE(has("  runtime: ")) << "the layer's log has the runtime";
        EXPECT_TRUE(has("  XR_KHR_win32_convert_performance_counter_time: ")) << "...the time conversion";
        EXPECT_TRUE(has("  session [0-9a-f]+ created: graphics D3D11")) << "...the session";
        EXPECT_TRUE(has("  session [0-9a-f]+ began: ")) << "...its start";
        EXPECT_GE(count(std::regex("  swapchain [0-9a-f]+: \\d+x\\d+")), 2) << "...both swapchains";
        EXPECT_TRUE(has("  layer 0: projection, flags 0x[0-9a-f]+, 2 view")) << "...the frame layout";
        EXPECT_TRUE(has("  view 1: swapchain ")) << "...both views of the frame layout";
        EXPECT_TRUE(has("  frame source: shared memory ready")) << "...the frame source's shared memory";
        EXPECT_TRUE(has("  frame source: 3 shared textures of the left eye")) << "...the left eye's textures";
        EXPECT_TRUE(has("  frame source: 3 shared textures of the right eye"))
            << "...the right eye's textures";

        std::string errors;

        for (const std::string& line : lines) {
            for (const char* error : kLayerErrors) {
                if (line.find(error) != std::string::npos) {
                    errors += "\n  " + line;
                    break;
                }
            }
        }

        EXPECT_TRUE(errors.empty()) << "the layer's log has errors:" << errors;
    }

    // The layer as the game runs it (the comment at the top of this file).
    TEST(OpenXrCheck, LayerAsInTheGame) {
        ASSERT_TRUE(LockOpenXrGame()) << "the OpenXR test programs' lock (openxr_game_lock.h)";
        ChooseLayer(g_options.installed);
        SetEnvironmentVariableW(L"XR_LOADER_DEBUG", L"warn");

        HMODULE loader = LoadLoader();

        if (!loader) {
            GTEST_SKIP() << "no OpenXR loader found; pass --loader <path>";
        }

        g_gipa = reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(loader, "xrGetInstanceProcAddr"));
        ASSERT_TRUE(g_gipa) << "the loader has no xrGetInstanceProcAddr";

        auto createInstance = Get<PFN_xrCreateInstance>(XR_NULL_HANDLE, "xrCreateInstance");
        ASSERT_TRUE(createInstance);
        const std::wstring logBefore = NewestLayerLog();

        GameRun run;
        const XrResult made = CreateGameInstance(createInstance, &run.instance);

        if (made == XR_ERROR_RUNTIME_UNAVAILABLE) {
            GTEST_SKIP() << "no OpenXR runtime (xrCreateInstance: XR_ERROR_RUNTIME_UNAVAILABLE)";
        }

        ASSERT_TRUE(Succeeded(made, "xrCreateInstance"));
        LoadCalls(run);

        if (HasFailure()) {
            return;
        }

        XrSystemGetInfo si = {XR_TYPE_SYSTEM_GET_INFO};
        si.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        const XrResult system = run.getSystem(run.instance, &si, &run.system);

        if (system == XR_ERROR_FORM_FACTOR_UNAVAILABLE) {
            run.destroyInstance(run.instance);
            GTEST_SKIP() << "no headset (xrGetSystem: XR_ERROR_FORM_FACTOR_UNAVAILABLE)";
        }

        if (!Succeeded(system, "xrGetSystem")) {
            run.destroyInstance(run.instance);
            return;
        }

        Succeeded(
            run.enumViews(
                run.instance,
                run.system,
                XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                2,
                &run.viewCount,
                run.views
            ),
            "xrEnumerateViewConfigurationViews"
        );

        Succeeded(run.getReqs(run.instance, run.system, &run.reqs), "xrGetD3D11GraphicsRequirementsKHR");

        if (!CreateDevice(run)) {
            run.destroyInstance(run.instance);
            return;
        }

        XrD3d11Binding binding = {XR_TYPE_GRAPHICS_BINDING_D3D11_KHR, nullptr, run.device};
        XrSessionCreateInfo sci = {XR_TYPE_SESSION_CREATE_INFO};
        sci.next = &binding;
        sci.systemId = run.system;

        if (!Succeeded(run.createSession(run.instance, &sci, &run.session), "xrCreateSession")) {
            run.context->Release();
            run.device->Release();
            run.destroyInstance(run.instance);
            return;
        }

        ChooseFormat(run);
        CreateSwapchains(run);

        XrReferenceSpaceCreateInfo rs = {XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        rs.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
        rs.poseInReferenceSpace.orientation.w = 1;
        Succeeded(run.createSpace(run.session, &rs, &run.space), "xrCreateReferenceSpace");

        // The reader, on a device of its own, and the runtime's own time conversion (the layer asks for the
        // extension, as for the game).
        OpenXrCheckCopies copies;
        const bool rgba = run.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
                          || run.format == DXGI_FORMAT_R8G8B8A8_UNORM;
        EXPECT_TRUE(copies.Start(run.reqs.adapterLuid, rgba, run.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB))
            << "the reader's device wasn't made";

        PFN_xrVoidFunction convert = nullptr;
        if (XR_SUCCEEDED(g_gipa(run.instance, "xrConvertWin32PerformanceCounterToTimeKHR", &convert))) {
            copies.SetClock(run.instance, reinterpret_cast<PFN_XrCounterToTime>(convert));
        }

        const Frames frames = RunFrames(run, g_options.frames, copies);
        ReleaseAll(run);

        if (frames == Frames::kNotReady) {
            GTEST_SKIP() << "the session didn't become ready in 5 s (headset asleep, or Pimax Play closed?): "
                            "no frames";
        }

        if (frames != Frames::kRan) {
            return;
        }

        Sleep(500);  // the layer's log writer, a thread of this process, writes the last lines
        const std::wstring log = NewestLayerLog();
        printf("the layer's log: %ls\n", log.empty() ? L"(none found)" : log.c_str());
        ASSERT_TRUE(!log.empty() && log != logBefore) << "the layer wrote a log of this run";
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
