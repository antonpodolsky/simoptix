@echo off
rem Copyright (C) 2026 Anton Podolsky
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Double-click to install the OpenXR layer. Builds it first (so it never installs an old build,
rem tools\build\build.ps1), then runs install.ps1 as administrator (Windows asks for permission) in a
rem window that stays open, so the result can be read. Close the VR games and apps that use OpenXR first.
setlocal
cd /d "%~dp0"
set build=%~dp0..\..\..\..\tools\build\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File "%build%" -Target openxr_layer ^
   || (echo The build failed. & pause & exit /b 1)
powershell -NoProfile -Command "Start-Process powershell -Verb RunAs -ArgumentList '-NoProfile -ExecutionPolicy Bypass -NoExit -File \"%~dp0install.ps1\"'"
