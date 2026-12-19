// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// fake_layer_game: a fake game that loads the real OpenXR layer's DLL as the OpenXR loader does in LMU, for
// the local files test (vr_mirror\e2e\local_files\). The build names it bin\fake_layer_game\Le Mans
// Ultimate.exe, because the layer does nothing in a program with any other name. It loads the DLL, which
// buffers the load line for the layer's log, and with --handshake makes the loader's first call, which
// starts the log. With --wrong-name that call passes another layer's name, which the layer refuses and logs
// as a failure. It needs no OpenXR runtime or headset, creates no instance and reads no frames, so no reader
// with Debug on connects to the layer. Started by hand, it stops at once, with a message, while another
// OpenXR test runs on the PC (openxr_test_lock.h).
//
// Usage: "Le Mans Ultimate.exe" <the layer's DLL> [--handshake | --wrong-name]
// Exit code 0 when the DLL loaded and, with --handshake, accepted the handshake, or with --wrong-name,
// refused it.
#include <windows.h>

#include <cstdio>
#include <cwchar>

#include "openxr/openxr.h"
#include "openxr/openxr_loader_negotiation.h"
#include "vr_mirror/e2e/fake_game/openxr_test_lock.h"

namespace {

    constexpr const char* kLayerName = "XR_APILAYER_SIMOPTIX_frame_source";
    constexpr const char* kOtherLayerName = "XR_APILAYER_SIMOPTIX_another";
    constexpr DWORD kLogWriteMs = 500;  // time for the layer's own thread to write its log before the exit

    // Makes the loader's first call for the layer named `name`, and returns the layer's answer.
    XrResult Handshake(HMODULE layer, const char* name) {
        const auto negotiate = reinterpret_cast<PFN_xrNegotiateLoaderApiLayerInterface>(
            GetProcAddress(layer, "xrNegotiateLoaderApiLayerInterface")
        );

        if (!negotiate) {
            printf("the layer has no xrNegotiateLoaderApiLayerInterface\n");
            return XR_ERROR_FUNCTION_UNSUPPORTED;
        }

        XrNegotiateLoaderInfo info = {};
        info.structType = XR_LOADER_INTERFACE_STRUCT_LOADER_INFO;
        info.structVersion = XR_LOADER_INFO_STRUCT_VERSION;
        info.structSize = sizeof(info);
        info.minInterfaceVersion = 1;
        info.maxInterfaceVersion = XR_CURRENT_LOADER_API_LAYER_VERSION;
        info.minApiVersion = XR_MAKE_VERSION(1, 0, 0);
        info.maxApiVersion = XR_CURRENT_API_VERSION;

        XrNegotiateApiLayerRequest request = {};
        request.structType = XR_LOADER_INTERFACE_STRUCT_API_LAYER_REQUEST;
        request.structVersion = XR_API_LAYER_INFO_STRUCT_VERSION;
        request.structSize = sizeof(request);

        return negotiate(&info, name, &request);
    }

}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        printf("usage: \"Le Mans Ultimate.exe\" <the layer's DLL> [--handshake | --wrong-name]\n");
        return 2;
    }

    std::string error;

    if (!TakeOpenXrTestLock(&error)) {
        printf("%s\n", error.c_str());
        return 1;
    }

    const bool handshake = argc > 2 && wcscmp(argv[2], L"--handshake") == 0;
    const bool wrongName = argc > 2 && wcscmp(argv[2], L"--wrong-name") == 0;
    const HMODULE layer = LoadLibraryW(argv[1]);

    if (!layer) {
        printf("the layer's DLL didn't load: %lu\n", GetLastError());
        return 1;
    }

    if (handshake) {
        const XrResult r = Handshake(layer, kLayerName);

        if (XR_FAILED(r)) {
            printf("the layer refused the handshake: %d\n", static_cast<int>(r));
            return 1;
        }
    }

    if (wrongName && XR_SUCCEEDED(Handshake(layer, kOtherLayerName))) {
        printf("the layer accepted a handshake for another layer\n");
        return 1;
    }

    Sleep(kLogWriteMs);
    return 0;
}
