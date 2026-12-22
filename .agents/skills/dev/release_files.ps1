# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Packs a release's built files for its GitHub Release (reference\release.md, step 8):
#   SimOptixSetup-<version>.exe        SimOptix Setup, which carries both plugins and the layer
#   SimOptixOBSPlugins-<version>.zip   both plugins, laid out as in OBS's plugin folder,
#                                      C:\ProgramData\obs-studio\plugins: <name>\bin\64bit\<name>.dll
#                                      and <name>\data\manifest.json, with the sources' icons in
#                                      <name>\data\icons, and the speech program, with the files
#                                      beside it, in simoptix_overlays\data\speech
#   SimOptixOpenXRLayer-<version>.zip  the layer and its manifest in bin\, beside install.ps1,
#                                      uninstall.ps1, uninstall.bat and installed_layer.ps1,
#                                      which install it from there
# Refuses when a file's version isn't exactly the one in version.txt (a build off the release tag, or with
# changes), or when the layer's or setup's signature isn't valid.
# Usage: powershell -NoProfile -ExecutionPolicy Bypass -File release_files.ps1 <output folder>
param([string]$OutputPath)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$version = ([IO.File]::ReadAllText((Join-Path $root 'version.txt'))).Trim()
$layerName = 'XR_APILAYER_SIMOPTIX_frame_source'
$layerBin = Join-Path $root 'src\vr_mirror\frame_sources\openxr\bin'
$plugins = [ordered]@{
    simoptix_vr_mirror = Join-Path $root 'src\vr_mirror\obs_plugin\bin'
    simoptix_overlays = Join-Path $root 'src\overlays\obs_plugin\bin'
}

$speechBin = Join-Path $root 'src\overlays\speech\bin'
$setup = Join-Path $root 'setup\bin\simoptix_setup.exe'
$dlls = @($plugins.Keys | ForEach-Object { Join-Path $plugins[$_] "$_.dll" })
$dlls += Join-Path $layerBin "$layerName.dll"
$dlls += Join-Path $speechBin 'simoptix_speech.exe'
$dlls += $setup
foreach ($dll in $dlls) {
    if (-not (Test-Path $dll)) {
        Write-Host "error: $dll is missing. Build it first."
        exit 1
    }

    $built = (Get-Item $dll).VersionInfo.ProductVersion
    if ($built -ne $version) {
        Write-Host "error: $dll is version $built, not $version."
        Write-Host "Build it from the tag v$version, with nothing changed."
        exit 1
    }
}

foreach ($signed in (Join-Path $layerBin "$layerName.dll"), $setup) {
    $signature = Get-AuthenticodeSignature $signed
    if ($signature.Status -ne 'Valid') {
        Write-Host "error: the signature of $signed is $($signature.Status)."
        Write-Host 'Sign it first (.agents\skills\dev\reference\release.md, "Making a release").'
        exit 1
    }
}

$staging = Join-Path $OutputPath "staging_$version"
if (Test-Path $staging) { Remove-Item -Recurse -Force $staging }

$pluginsFolder = Join-Path $staging 'obs_plugins'
foreach ($name in $plugins.Keys) {
    $binFolder = Join-Path $pluginsFolder "$name\bin\64bit"
    $dataFolder = Join-Path $pluginsFolder "$name\data"
    $iconsFolder = Join-Path $dataFolder 'icons'
    New-Item -ItemType Directory -Force $binFolder, $iconsFolder | Out-Null
    Copy-Item (Join-Path $plugins[$name] "$name.dll") $binFolder
    Copy-Item (Join-Path $plugins[$name] 'manifest.json') $dataFolder
    Copy-Item (Join-Path $plugins[$name] '..\data\icons\*.svg') $iconsFolder
}

$speechFolder = Join-Path $pluginsFolder 'simoptix_overlays\data\speech'
New-Item -ItemType Directory -Force $speechFolder | Out-Null

foreach ($pattern in '*.exe', '*.dll', '*.txt') {
    Copy-Item (Join-Path $speechBin $pattern) $speechFolder
}

$layerFolder = Join-Path $staging 'openxr_layer'
New-Item -ItemType Directory -Force (Join-Path $layerFolder 'bin') | Out-Null
foreach ($file in "$layerName.dll", "$layerName.json") {
    Copy-Item (Join-Path $layerBin $file) (Join-Path $layerFolder 'bin')
}

foreach ($script in 'install.ps1', 'uninstall.ps1', 'uninstall.bat', 'installed_layer.ps1') {
    Copy-Item (Join-Path $root "src\vr_mirror\frame_sources\openxr\$script") $layerFolder
}

$setupCopy = Join-Path $OutputPath "SimOptixSetup-$version.exe"
$pluginsZip = Join-Path $OutputPath "SimOptixOBSPlugins-$version.zip"
$layerZip = Join-Path $OutputPath "SimOptixOpenXRLayer-$version.zip"
Copy-Item $setup $setupCopy -Force
Compress-Archive -Path (Join-Path $pluginsFolder '*') -DestinationPath $pluginsZip -Force
Compress-Archive -Path (Join-Path $layerFolder '*') -DestinationPath $layerZip -Force
Remove-Item -Recurse -Force $staging
Write-Host $setupCopy
Write-Host $pluginsZip
Write-Host $layerZip
