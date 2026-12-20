// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The OpenXR game that the check program imitates, up to its first frame: the calls of OpenXR, the instance,
// the headset, the D3D11 device, the scene, the session and the eyes' swapchains. A step that fails is an
// error of the run. Knows nothing about the layer, the frames or the reader.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

#include "openxr_check_scene.h"
#include "vr_mirror/frame_sources/openxr/openxr_d3d11.h"

// The OpenXR game that the check program is: its calls, and what it made. Destroying it destroys each
// thing that was made, in the order a game does.
struct GameRun {
    GameRun() = default;
    GameRun(const GameRun&) = delete;
    GameRun& operator=(const GameRun&) = delete;
    ~GameRun();

    // Whether the OpenXR call `call` returned success with `r`. If not, adds it to `errors`.
    bool CheckCall(XrResult r, const char* call) const;

    std::vector<std::string>* errors = nullptr;  // the steps that failed; the caller sets it

    PFN_xrGetInstanceProcAddr getProc = nullptr;  // the loader's; the caller sets it
    PFN_xrDestroyInstance destroyInstance = nullptr;
    PFN_xrGetSystem getSystem = nullptr;
    PFN_xrEnumerateViewConfigurationViews enumerateViews = nullptr;
    PFN_XrGetD3d11Requirements getRequirements = nullptr;
    PFN_xrCreateSession createSession = nullptr;
    PFN_xrDestroySession destroySession = nullptr;
    PFN_xrBeginSession beginSession = nullptr;
    PFN_xrEndSession endSession = nullptr;
    PFN_xrRequestExitSession requestExit = nullptr;
    PFN_xrPollEvent pollEvent = nullptr;
    PFN_xrEnumerateSwapchainFormats enumerateFormats = nullptr;
    PFN_xrCreateSwapchain createSwapchain = nullptr;
    PFN_xrDestroySwapchain destroySwapchain = nullptr;
    PFN_xrEnumerateSwapchainImages enumerateImages = nullptr;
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

    XrViewConfigurationView views[2] = {{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}};

    uint32_t viewCount = 0;
    XrD3d11Requirements requirements = {XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    OpenXrCheckScene scene;
    XrSession session = XR_NULL_HANDLE;
    int64_t format = 0;
    XrSwapchain chains[2] = {};
    std::vector<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>> targets[2];
    XrSpace space = XR_NULL_HANDLE;
};

// How far a run came. kNotReady: the runtime or the headset wasn't ready, so there is nothing to check.
// kFailed: a step failed. kRan: it came to its end, or its first step (StartGame) did.
enum class RunOutcome { kNotReady, kFailed, kRan };

// Creates the game's instance, finds the headset, and makes the D3D11 device that the runtime requires, and
// the scene on it.
// The reason for kNotReady goes into `skipReason`.
RunOutcome StartGame(GameRun& run, std::string* skipReason);

// Creates the session, the eyes' swapchains and the space of the poses. False when there is no session or no
// space.
bool CreateGameSession(GameRun& run);
