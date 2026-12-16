@echo off
rem Copyright (C) 2026 Anton Podolsky
rem SPDX-License-Identifier: GPL-2.0-or-later
rem The telemetry's sources, for the builds of both plugins (vr_mirror\obs_plugin\build.bat and
rem overlays\obs_plugin\build.bat call this) and of the fake LMU. Sets:
rem   TELEMETRY_FILES  the telemetry's source files, with the games whose SDK was found
rem   TELEMETRY_FLAGS  those games' compiler options (/DHAVE_<GAME> and their SDK's folder)
rem   LMU_SDK          Le Mans Ultimate's Support\SharedMemoryInterface folder, if found
rem LMU's headers stay in the game's folder (their licence doesn't allow copying them into this repo):
rem LMU_SDK, if set, specifies the folder; otherwise games\lmu\find_lmu_sdk.ps1 looks for the game in every
rem Steam library. Without them the plugin builds without LMU (HAVE_LMU undefined) and reads no game.
set "T=%~dp0"
if not defined LMU_SDK (
   for /f "usebackq delims=" %%d in (`powershell -NoProfile -ExecutionPolicy Bypass -File "%T%games\lmu\find_lmu_sdk.ps1"`) do set "LMU_SDK=%%d"
)
set TELEMETRY_FILES="%T%telemetry.cpp" "%T%telemetry_ring.cpp" "%T%telemetry_area.cpp"
set TELEMETRY_FILES=%TELEMETRY_FILES% "%T%telemetry_reader.cpp" "%T%game_registry.cpp" "%T%reference_file.cpp"
set TELEMETRY_FILES=%TELEMETRY_FILES% "%T%analyses\car_analyses.cpp" "%T%analyses\g_force_analysis.cpp"
set TELEMETRY_FILES=%TELEMETRY_FILES% "%T%analyses\lap_distance_analysis.cpp"
set TELEMETRY_FILES=%TELEMETRY_FILES% "%T%analyses\corner_analysis.cpp" "%T%analyses\corner_reference.cpp"
set "TELEMETRY_FLAGS="
rem LMU's own files, set here: a block in parentheses expands each variable once, before it runs.
set LMU_FILES="%T%games\lmu\lmu_telemetry.cpp" "%T%games\lmu\lmu_full_telemetry.cpp"
set LMU_FILES=%LMU_FILES% "%T%games\lmu\lmu_full_telemetry_columns.cpp"
if exist "%LMU_SDK%\SharedMemoryInterface.hpp" (
   echo LMU's telemetry headers: %LMU_SDK%
   set TELEMETRY_FLAGS=/DHAVE_LMU /I"%LMU_SDK%"
   set TELEMETRY_FILES=%TELEMETRY_FILES% %LMU_FILES%
) else (
   set "LMU_SDK="
   echo LMU's telemetry headers not found in any Steam library: building without LMU. Set LMU_SDK to the game's Support\SharedMemoryInterface folder.
)
set "T="
set "LMU_FILES="
