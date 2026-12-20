// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_game.h"

#include <dxgi.h>

#include <cstdio>
#include <cstring>

namespace {

    using Microsoft::WRL::ComPtr;

    constexpr int64_t kGameFormat = 29;  // DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, what LMU asks for

    // The OpenXR call `name` of the run's instance, or null. A call that isn't found is an error of the run.
    template <typename Fn>
    Fn Get(const GameRun& run, const char* name) {
        PFN_xrVoidFunction function = nullptr;
        const XrResult r = run.getProc(run.instance, name, &function);

        if (XR_FAILED(r) || !function) {
            run.errors->push_back(
                std::string(name) + ": not found (" + std::to_string(static_cast<int>(r)) + ")"
            );
        }

        return reinterpret_cast<Fn>(function);
    }

    XrResult CreateGameInstance(PFN_xrCreateInstance createInstance, XrInstance* instance) {
        const char* const extensions[] = {"XR_KHR_D3D11_enable"};
        XrInstanceCreateInfo createInfo = {XR_TYPE_INSTANCE_CREATE_INFO};
        strcpy_s(createInfo.applicationInfo.applicationName, "simoptix_openxr_check");
        createInfo.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
        createInfo.enabledExtensionCount = 1;
        createInfo.enabledExtensionNames = extensions;

        return createInstance(&createInfo, instance);
    }

    void LoadCalls(GameRun& run) {
        run.destroyInstance = Get<PFN_xrDestroyInstance>(run, "xrDestroyInstance");
        run.getSystem = Get<PFN_xrGetSystem>(run, "xrGetSystem");
        run.enumerateViews = Get<PFN_xrEnumerateViewConfigurationViews>(
            run,
            "xrEnumerateViewConfigurationViews"
        );
        run.getRequirements = Get<PFN_XrGetD3d11Requirements>(run, "xrGetD3D11GraphicsRequirementsKHR");
        run.createSession = Get<PFN_xrCreateSession>(run, "xrCreateSession");
        run.destroySession = Get<PFN_xrDestroySession>(run, "xrDestroySession");
        run.beginSession = Get<PFN_xrBeginSession>(run, "xrBeginSession");
        run.endSession = Get<PFN_xrEndSession>(run, "xrEndSession");
        run.requestExit = Get<PFN_xrRequestExitSession>(run, "xrRequestExitSession");
        run.pollEvent = Get<PFN_xrPollEvent>(run, "xrPollEvent");
        run.enumerateFormats = Get<PFN_xrEnumerateSwapchainFormats>(run, "xrEnumerateSwapchainFormats");
        run.createSwapchain = Get<PFN_xrCreateSwapchain>(run, "xrCreateSwapchain");
        run.destroySwapchain = Get<PFN_xrDestroySwapchain>(run, "xrDestroySwapchain");
        run.enumerateImages = Get<PFN_xrEnumerateSwapchainImages>(run, "xrEnumerateSwapchainImages");
        run.acquire = Get<PFN_xrAcquireSwapchainImage>(run, "xrAcquireSwapchainImage");
        run.waitImage = Get<PFN_xrWaitSwapchainImage>(run, "xrWaitSwapchainImage");
        run.release = Get<PFN_xrReleaseSwapchainImage>(run, "xrReleaseSwapchainImage");
        run.createSpace = Get<PFN_xrCreateReferenceSpace>(run, "xrCreateReferenceSpace");
        run.destroySpace = Get<PFN_xrDestroySpace>(run, "xrDestroySpace");
        run.waitFrame = Get<PFN_xrWaitFrame>(run, "xrWaitFrame");
        run.beginFrame = Get<PFN_xrBeginFrame>(run, "xrBeginFrame");
        run.endFrame = Get<PFN_xrEndFrame>(run, "xrEndFrame");
        run.locateViews = Get<PFN_xrLocateViews>(run, "xrLocateViews");
    }

    // The adapter that the runtime requires, or null when it isn't found.
    ComPtr<IDXGIAdapter1> FindAdapter(LUID luid) {
        ComPtr<IDXGIFactory1> factory;

        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
            return nullptr;
        }

        ComPtr<IDXGIAdapter1> adapter;

        for (UINT i = 0; SUCCEEDED(factory->EnumAdapters1(i, &adapter)); i++) {
            DXGI_ADAPTER_DESC1 description = {};

            if (SUCCEEDED(adapter->GetDesc1(&description))
                && memcmp(&description.AdapterLuid, &luid, sizeof(LUID)) == 0) {
                return adapter;
            }
        }

        return nullptr;
    }

    bool CreateDevice(GameRun& run) {
        const ComPtr<IDXGIAdapter1> adapter = FindAdapter(run.requirements.adapterLuid);

        const HRESULT hr = D3D11CreateDevice(
            adapter.Get(),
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

        if (FAILED(hr)) {
            char code[16];
            snprintf(code, sizeof(code), "0x%08lx", hr);
            run.errors->push_back(std::string("D3D11CreateDevice failed (") + code + ")");

            return false;
        }

        if (!run.scene.Init(run.device.Get())) {
            run.errors->push_back("the scene's shader was not made");
            return false;
        }

        return true;
    }

    void ChooseFormat(GameRun& run) {
        uint32_t formatCount = 0;

        // Not checked: the count then stays 0, and the second call returns no list.
        (void)run.enumerateFormats(run.session, 0, &formatCount, nullptr);
        std::vector<int64_t> formats(formatCount);

        const XrResult listed = run.enumerateFormats(run.session, formatCount, &formatCount, formats.data());

        if (XR_FAILED(listed)) {
            formats.clear();  // without a list, the game's own format is tried
        }

        run.format = formats.empty() ? kGameFormat : formats[0];

        for (int64_t format : formats) {
            if (format == kGameFormat) {
                run.format = format;
            }
        }
    }

    void CreateSwapchains(GameRun& run) {
        for (uint32_t eye = 0; eye < 2 && eye < run.viewCount; eye++) {
            XrSwapchainCreateInfo swapchainInfo = {XR_TYPE_SWAPCHAIN_CREATE_INFO};

            // LMU's: drawn into and copied into, not sampled (0x11).
            swapchainInfo.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT
                                       | XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
            swapchainInfo.format = run.format;
            swapchainInfo.sampleCount = 1;
            swapchainInfo.width = run.views[eye].recommendedImageRectWidth;
            swapchainInfo.height = run.views[eye].recommendedImageRectHeight;
            swapchainInfo.faceCount = 1;
            swapchainInfo.arraySize = 1;
            swapchainInfo.mipCount = 1;

            const XrResult created = run.createSwapchain(run.session, &swapchainInfo, &run.chains[eye]);

            if (!run.CheckCall(created, "xrCreateSwapchain")) {
                continue;
            }

            uint32_t imageCount = 0;

            // Neither call is checked: an eye without images fails the comparison.
            (void)run.enumerateImages(run.chains[eye], 0, &imageCount, nullptr);
            std::vector<XrD3d11SwapchainImage> images(imageCount, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});

            (void)run.enumerateImages(
                run.chains[eye],
                imageCount,
                &imageCount,
                reinterpret_cast<XrSwapchainImageBaseHeader*>(images.data())
            );

            for (const XrD3d11SwapchainImage& image : images) {
                D3D11_RENDER_TARGET_VIEW_DESC targetInfo = {};
                targetInfo.Format = static_cast<DXGI_FORMAT>(run.format);
                targetInfo.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
                ComPtr<ID3D11RenderTargetView> target;

                // Null when it fails: that image is then left as it is.
                (void)run.device->CreateRenderTargetView(image.texture, &targetInfo, &target);
                run.targets[eye].push_back(target);
            }
        }
    }

}

GameRun::~GameRun() {
    if (space) {
        (void)destroySpace(space);  // the session's end destroys it too
    }

    for (uint32_t eye = 0; eye < 2; eye++) {
        targets[eye].clear();

        if (chains[eye]) {
            (void)CheckCall(destroySwapchain(chains[eye]), "xrDestroySwapchain");
        }
    }

    if (session) {
        (void)CheckCall(destroySession(session), "xrDestroySession");
    }

    if (instance && destroyInstance) {
        (void)CheckCall(destroyInstance(instance), "xrDestroyInstance");
    }
}

bool GameRun::CheckCall(XrResult r, const char* call) const {
    if (XR_SUCCEEDED(r)) {
        return true;
    }

    errors->push_back(std::string(call) + " failed (" + std::to_string(static_cast<int>(r)) + ")");

    return false;
}

RunOutcome StartGame(GameRun& run, std::string* skipReason) {
    const auto createInstance = Get<PFN_xrCreateInstance>(run, "xrCreateInstance");

    if (!createInstance) {
        return RunOutcome::kFailed;
    }

    const XrResult instanceResult = CreateGameInstance(createInstance, &run.instance);

    if (instanceResult == XR_ERROR_RUNTIME_UNAVAILABLE) {
        *skipReason = "no OpenXR runtime (xrCreateInstance: XR_ERROR_RUNTIME_UNAVAILABLE)";
        return RunOutcome::kNotReady;
    }

    if (!run.CheckCall(instanceResult, "xrCreateInstance")) {
        return RunOutcome::kFailed;
    }

    LoadCalls(run);

    if (!run.errors->empty()) {
        return RunOutcome::kFailed;
    }

    XrSystemGetInfo systemInfo = {XR_TYPE_SYSTEM_GET_INFO};
    systemInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    const XrResult systemResult = run.getSystem(run.instance, &systemInfo, &run.system);

    if (systemResult == XR_ERROR_FORM_FACTOR_UNAVAILABLE) {
        *skipReason = "no headset (xrGetSystem: XR_ERROR_FORM_FACTOR_UNAVAILABLE)";
        return RunOutcome::kNotReady;
    }

    if (!run.CheckCall(systemResult, "xrGetSystem")) {
        return RunOutcome::kFailed;
    }

    const XrResult viewsResult = run.enumerateViews(
        run.instance,
        run.system,
        XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
        2,
        &run.viewCount,
        run.views
    );

    if (!run.CheckCall(viewsResult, "xrEnumerateViewConfigurationViews")) {
        return RunOutcome::kFailed;
    }

    const XrResult requirementsResult = run.getRequirements(run.instance, run.system, &run.requirements);

    if (!run.CheckCall(requirementsResult, "xrGetD3D11GraphicsRequirementsKHR")) {
        return RunOutcome::kFailed;
    }

    return CreateDevice(run) ? RunOutcome::kRan : RunOutcome::kFailed;
}

bool CreateGameSession(GameRun& run) {
    const XrD3d11Binding binding = {XR_TYPE_GRAPHICS_BINDING_D3D11_KHR, nullptr, run.device.Get()};
    XrSessionCreateInfo sessionInfo = {XR_TYPE_SESSION_CREATE_INFO};
    sessionInfo.next = &binding;
    sessionInfo.systemId = run.system;

    if (!run.CheckCall(run.createSession(run.instance, &sessionInfo, &run.session), "xrCreateSession")) {
        return false;
    }

    ChooseFormat(run);
    CreateSwapchains(run);

    XrReferenceSpaceCreateInfo spaceInfo = {XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    spaceInfo.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
    spaceInfo.poseInReferenceSpace.orientation.w = 1;

    return run.CheckCall(run.createSpace(run.session, &spaceInfo, &run.space), "xrCreateReferenceSpace");
}
