# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the repo's CMake project (CMakeLists.txt at the root) from a command line: sets up the 64-bit
# MSVC compiler with vs_env.bat, configures the build folder build\ with the preset windows
# (CMakePresets.json, the Ninja generator), and builds every part, or only the targets in -Target.
# The checks on GitHub run it, and it runs the same on any PC:
#   powershell -NoProfile -ExecutionPolicy Bypass -File shared\build\build.ps1 [-Target <target>,...]
# It uses the cmake.exe and ninja.exe on PATH (from PyPI, CONTRIBUTING.md), not the copies that
# vcvars64.bat puts on PATH, if any. Without them on PATH, it uses Visual Studio's. It fails when the
# configuration or a build fails. A warning of the compiler, the linker or the resource compiler fails
# the build. Without LMU's headers, the plugins build without LMU and the fake LMU isn't built, and
# without Pimax's SDK the PVR layout check isn't built. The configuration states each. The layer and
# setup are built unsigned. Nothing here signs.
param([string[]]$Target = @())
$ErrorActionPreference = 'Stop'

$repo = Resolve-Path (Join-Path $PSScriptRoot '..\..')

function Find-Tool([string]$name) {
    $command = Get-Command $name -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1

    if ($command) {
        return $command.Source
    }

    return $null
}

# vs_env.bat sets up the compiler in its own cmd; its environment comes back as the lines of set.
function Enter-VsEnvironment {
    $lines = @(& cmd /c "call `"$PSScriptRoot\vs_env.bat`" && set")

    if ($LASTEXITCODE -ne 0) {
        $lines | ForEach-Object { Write-Host $_ }
        exit 1
    }

    foreach ($line in $lines) {
        $equals = $line.IndexOf('=')

        if ($equals -gt 0) {
            [Environment]::SetEnvironmentVariable($line.Substring(0, $equals), $line.Substring($equals + 1))
        }
    }
}

function Main {
    $cmake = Find-Tool 'cmake.exe'
    $ninja = Find-Tool 'ninja.exe'
    Enter-VsEnvironment

    if (-not $cmake) {
        $cmake = Find-Tool 'cmake.exe'
    }

    if (-not $ninja) {
        $ninja = Find-Tool 'ninja.exe'
    }

    if (-not $cmake -or -not $ninja) {
        Write-Host 'error: cmake.exe or ninja.exe was not found on PATH. Install them for the current user:'
        Write-Host '  python -m pip install --user cmake ninja'
        Write-Host "and put the user's Python Scripts folder on PATH."
        return 1
    }

    Push-Location $repo

    try {
        # Out-Host, because the output of a program in a function would become the function's value.
        & $cmake --preset windows "-DCMAKE_MAKE_PROGRAM=$ninja" | Out-Host

        if ($LASTEXITCODE -ne 0) {
            return 1
        }

        $targetOptions = @()

        # powershell -File passes "-Target a,b" as one string.
        $targets = @($Target | ForEach-Object { $_ -split ',' } | Where-Object { $_ })

        if ($targets.Count -gt 0) {
            $targetOptions = @('--target') + $targets
        }

        & $cmake --build --preset windows @targetOptions | Out-Host
        return [int]($LASTEXITCODE -ne 0)
    } finally {
        Pop-Location
    }
}

exit (Main)
