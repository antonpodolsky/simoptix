// Copyright (C) 2026 Anton Podolsky
// SPDX-License-Identifier: GPL-2.0-or-later
// The graphics device of a session that the game makes, for the parts of the layer that work only with
// Direct3D 11. Knows nothing about what the layer does with it.
#pragma once

#include "openxr_d3d11.h"

// Returns the device of the D3D11 session that `info` asks for, or nullptr for a session with another
// graphics API.
ID3D11Device* D3d11DeviceOf(const XrSessionCreateInfo& info);
