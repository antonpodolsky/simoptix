# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Shows whether the OpenXR layer that SimOptix Setup carries is validly signed, and a warning when it
# isn't, or when its version is different from setup's (simoptix_version.h). A fresh build of the
# layer is unsigned (a new worktree has no other), and setup would carry it. A layer built at another
# commit has another version than the plugins and setup. The build of setup runs it after each link
# (setup\CMakeLists.txt). The warnings have no code, so they don't stop the build.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File check_layer.ps1 <layer DLL> <simoptix_version.h>
param([string]$LayerPath, [string]$VersionHeaderPath)

$status = (Get-AuthenticodeSignature $LayerPath).Status

if ($status -eq 'Valid') {
    Write-Host 'The OpenXR layer in setup is signed (Valid).'
} else {
    Write-Host "warning: the OpenXR layer in setup is not validly signed ($status)."
}

$setupVersion = ([regex]::Match([IO.File]::ReadAllText($VersionHeaderPath), '#define SIMOPTIX_VERSION "([^"]+)"')).Groups[1].Value
$layerVersion = (Get-Item $LayerPath).VersionInfo.ProductVersion

if ($layerVersion -ne $setupVersion) {
    Write-Host "warning: the OpenXR layer in setup is version $layerVersion, setup $setupVersion."
}
