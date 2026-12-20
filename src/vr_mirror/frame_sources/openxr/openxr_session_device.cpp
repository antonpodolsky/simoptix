// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_session_device.h"

ID3D11Device* D3d11DeviceOf(const XrSessionCreateInfo& info) {
    const auto* structure = static_cast<const XrBaseInStructure*>(info.next);

    for (; structure; structure = structure->next) {
        if (structure->type == XR_TYPE_GRAPHICS_BINDING_D3D11_KHR) {
            return reinterpret_cast<const XrD3d11Binding*>(structure)->device;
        }
    }

    return nullptr;
}
