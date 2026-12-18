# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Installs the OpenXR layer: copies the DLL and its manifest from bin\ (the build) to
# C:\Program Files\simoptix\openxr_frame_source\ and registers it with the OpenXR loader for every user
# (HKLM, as layers loaded into games should be). Run as administrator, with the VR games and apps that
# use OpenXR closed. From then on, every OpenXR program loads the layer.
# Undo: uninstall.ps1. Switch off without uninstalling: set the registry value below to 1.
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\installed_layer.ps1"

Assert-Administrator
Assert-LayerNotLoaded (Join-Path $target "$name.dll")

$source = Join-Path $PSScriptRoot 'bin'

foreach ($file in "$name.dll", "$name.json") {
    if (-not (Test-Path (Join-Path $source $file))) {
        Write-Host "Missing $source\$file"
        Write-Host 'Build the layer first: shared\build\build.ps1 -Target openxr_layer'
        exit 1
    }
}

New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item (Join-Path $source "$name.dll") $target -Force
Copy-Item (Join-Path $source "$name.json") $target -Force

if (-not (Test-Path $key)) {
    New-Item -Path $key -Force | Out-Null
}

New-ItemProperty -Path $key -Name $manifest -PropertyType DWord -Value 0 -Force | Out-Null
Write-Host "Installed to $target"

# LMU's Easy Anti-Cheat keeps the layer out unless Windows reports this as Valid.
$signature = Get-AuthenticodeSignature (Join-Path $target "$name.dll")
Write-Host "Signature: $($signature.Status) ($($signature.SignerCertificate.Subject))"

$logs = Join-Path $env:LOCALAPPDATA 'simoptix\openxr_frame_source_<date>_<time>.log'
Write-Host "Registered in $key (0 = on)"
Write-Host "The layer's logs, one per start of an OpenXR program: $logs"

Write-Host 'Layers registered now:'

Get-Item $key | Select-Object -ExpandProperty Property | ForEach-Object {
    Write-Host "  $_ = $((Get-ItemProperty $key).$_)"
}
