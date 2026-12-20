// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The scene of the check program and of the fake OpenXR game (src\vr_mirror\e2e\fake_openxr): as many
// triangles as a game's scene draws in a frame, so the layer finds that the program draws with Direct3D 11
// and reports its GPU time (openxr_scene_check.h). The triangles have no area, so the image keeps its
// colours.
//
// It doesn't know OpenXR or the swapchains.
#pragma once

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

class OpenXrCheckScene {
public:
    bool Init(ID3D11Device* device);
    // Draws the scene in the game's immediate context. Nothing without Init.
    void Draw(ID3D11DeviceContext* context) const;

private:
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
};
