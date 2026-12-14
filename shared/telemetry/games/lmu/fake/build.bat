@echo off
rem Copyright (C) 2026 Anton Podolsky
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Builds lmu_fake.exe: publishes a made-up lap (and with --race a race's start and finish) on LMU's
rem telemetry interface, for checking the G-meter and race auto-record without the game. The lap is
rem the G-meter's demo lap (..\..\..\demo_lap.cpp), and with --corners the Coach Overlay's corners
rem (corner_scripts.cpp, with the corner analysis's grip limits). Needs LMU's telemetry headers
rem (..\..\..\sources.bat finds them, or LMU_SDK specifies their folder). Without them, says so and
rem stops, like the PVR layout check, so that a build of every part (..\..\..\..\build\build_all.ps1)
rem goes on.
setlocal
cd /d "%~dp0"
call ..\..\..\sources.bat
if not defined LMU_SDK (
   echo lmu_fake.exe needs LMU's telemetry headers: not built.
   exit /b 0
)
call "%~dp0..\..\..\..\build\vs_env.bat" || exit /b 1
cd /d "%~dp0"
if not exist obj mkdir obj
cl /nologo /std:c++17 /EHsc /O2 /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Fo:obj\ ^
   /I"%LMU_SDK%" /I..\..\..\..\.. ^
   lmu_fake.cpp corner_scripts.cpp ..\..\..\demo_lap.cpp ..\..\..\analyses\corner_analysis.cpp ^
   ..\..\..\analyses\corner_reference.cpp ^
   /Fe:lmu_fake.exe /link winmm.lib || exit /b 1
