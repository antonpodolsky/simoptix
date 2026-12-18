// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
#include "openxr_check_scene.h"

#include <d3dcompiler.h>

#include <cstring>

using Microsoft::WRL::ComPtr;

namespace {

    constexpr UINT kTriangles = 10000;

    // Every vertex at one point: triangles without area, which cover no pixel.
    constexpr char kShader[] = "float4 main() : SV_Position { return float4(0, 0, 0, 1); }";

}

bool OpenXrCheckScene::Init(ID3D11Device* device) {
    ComPtr<ID3DBlob> code;

    const HRESULT hr = D3DCompile(
        kShader,
        strlen(kShader),
        "openxr_check_scene",
        nullptr,
        nullptr,
        "main",
        "vs_5_0",
        0,
        0,
        &code,
        nullptr
    );

    if (FAILED(hr)) {
        return false;
    }

    const HRESULT made = device->CreateVertexShader(
        code->GetBufferPointer(),
        code->GetBufferSize(),
        nullptr,
        &vertexShader_
    );

    return SUCCEEDED(made);
}

void OpenXrCheckScene::Draw(ID3D11DeviceContext* context) const {
    if (!vertexShader_) {
        return;
    }

    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertexShader_.Get(), nullptr, 0);
    context->Draw(3 * kTriangles, 0);
}
