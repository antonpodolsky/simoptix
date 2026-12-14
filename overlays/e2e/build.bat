@echo off
rem Copyright (C) 2026 Anton Podolsky
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Builds the Overlays plugin's e2e tests: the coach test (bin\coach_e2e.exe), which runs the Coach
rem Overlay in a private copy of OBS on the fake LMU's corner scripts (README.md).
setlocal
call "%~dp0..\..\shared\build\vs_env.bat" || exit /b 1
cd /d "%~dp0"
if not exist bin mkdir bin
if not exist obj\coach_e2e mkdir obj\coach_e2e

cl /nologo /std:c++17 /EHsc /O2 /W3 /DNOMINMAX /DUNICODE /D_UNICODE /Fo:obj\coach_e2e\ ^
   /I..\.. ^
   coach_e2e\coach_e2e.cpp ..\..\shared\e2e\private_obs.cpp ..\..\shared\e2e\child_processes.cpp ^
   ..\..\shared\telemetry\games\lmu\fake\corner_scripts.cpp ..\..\shared\telemetry\demo_lap.cpp ^
   ..\..\shared\telemetry\analyses\car_analyses.cpp ..\..\shared\telemetry\analyses\g_force_analysis.cpp ^
   ..\..\shared\telemetry\analyses\lap_distance_analysis.cpp ^
   ..\..\shared\telemetry\analyses\corner_analysis.cpp ^
   ..\..\shared\telemetry\analyses\corner_reference.cpp ..\coach\coach_view.cpp ..\coach\coach_voice.cpp ^
   ..\..\shared\telemetry\reference_file.cpp ..\..\shared\local_files.cpp ^
   /Fe:bin\coach_e2e.exe /link user32.lib || exit /b 1
