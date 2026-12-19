# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# What install.ps1 and uninstall.ps1 share: where the installed layer is, and the checks before either of
# them changes it. Both load this file with `. "$PSScriptRoot\installed_layer.ps1"`. It changes nothing
# itself.
$name = 'XR_APILAYER_SIMOPTIX_frame_source'
$target = 'C:\Program Files\simoptix\openxr_frame_source'
$key = 'HKLM:\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit'
$manifest = Join-Path $target "$name.json"

# Ends the script if it doesn't run as administrator.
function Assert-Administrator {
    $user = [Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()

    if (-not $user.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        Write-Host 'Run this as administrator (it changes Program Files and HKLM).'
        exit 1
    }
}

# Ends the script if the DLL `$path` can't be replaced or deleted. A program that has the layer loaded holds
# the installed DLL, and Windows then refuses both.
function Assert-LayerNotLoaded([string]$path) {
    if (-not (Test-Path $path)) {
        return
    }

    try {
        [IO.File]::Open($path, 'Open', 'ReadWrite', 'None').Close()
    } catch {
        $failure = $_.Exception.GetBaseException()
        $sharingViolation = 0x80070020  # ERROR_SHARING_VIOLATION, as an HRESULT

        if ($failure.HResult -eq $sharingViolation) {
            Write-Host 'A program has the layer loaded: close the VR games and apps that use OpenXR first.'
        } else {
            Write-Host "The installed layer can't be changed: $($failure.Message)"
        }

        exit 1
    }
}
