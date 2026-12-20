# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Removes the OpenXR layer: its registration with the OpenXR loader and its folder under
# C:\Program Files\simoptix\. Run as administrator, with the VR games and apps that use OpenXR closed.
# Its logs in %LOCALAPPDATA%\simoptix stay.
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\installed_layer.ps1"

Assert-Administrator
Assert-LayerNotLoaded (Join-Path $target "$name.dll")

if ((Test-Path $key) -and ((Get-Item $key).Property -contains $manifest)) {
    Remove-ItemProperty -Path $key -Name $manifest
    Write-Host "Unregistered from $key"
} else {
    Write-Host 'Was not registered.'
}

if (Test-Path $target) {
    Remove-Item -Recurse -Force $target
    Write-Host "Removed $target"
}

$parent = Split-Path $target

if ((Test-Path $parent) -and -not (Get-ChildItem $parent)) {
    Remove-Item $parent
}
