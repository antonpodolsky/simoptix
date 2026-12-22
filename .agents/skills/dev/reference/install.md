# Installing the OBS plugins

Terms: `reference\terms.md`. What each plugin installs, for its users:
`src\vr_mirror\obs_plugin\README.md` and `src\overlays\README.md`, "Install". The OpenXR layer installs
in a different way (`reference\openxr.md`).

## What `cmake --install build` does

`cmake --install build` in the repo's root copies each plugin's DLL to
`C:\ProgramData\obs-studio\plugins\<its name>\bin\64bit`. It does not build: build the plugins first
(`reference\build.md`). It also copies these files to the plugin's `data` folder, adjacent to `bin`:
- the `manifest.json` that the build wrote into the plugin's own `bin` folder, with the version. OBS
  32 and later read it in the `data` folder.
- the sources' icons, from the plugin's own `data\icons` folder to `data\icons`
- for Overlays, the speech program and the files that it needs, from `src\overlays\speech\bin\` to the
  `speech` folder in `data`. The speech program downloads the voice model itself, to
  `%LOCALAPPDATA%\simoptix\speech\` (`src\overlays\speech\README.md`)

`--component simoptix_vr_mirror` or `--component simoptix_overlays` installs only that plugin.
`--prefix <folder>` installs to a different folder.

OBS must be closed, because it holds the DLLs. Install both plugins from one build. The two
plugins share one telemetry reader only when both have the same version of its shared block.
Otherwise each plugin reads the game on its own (`src\shared\telemetry\telemetry_area.h`).

## The steps

1. Build both plugins first (`-Target vr_mirror_obs_plugin,overlays_obs_plugin`). If the build
   fails, do not touch OBS.
2. If OBS runs, close it as its close button does, never by force. In PowerShell, run
   `(Get-Process obs64).CloseMainWindow()`, then wait up to 20 s for the process to stop. If it does
   not stop, a recording or a dialog is possibly open. Tell the user and stop. Do not ask the user to
   close OBS.
3. Run `cmake --install build`.
4. If you closed OBS in step 2, start `C:\Program Files\obs-studio\bin\64bit\obs64.exe` again, with
   its folder as the working directory. Then, in its new log, look for the plugins' lines with an
   error, a failure, a crash or an exception.

OBS's logs are in `%APPDATA%\obs-studio\logs`. Crash dumps go to `%LOCALAPPDATA%\simoptix`, and the
newest 10 stay.

## Plugins that SimOptix Setup installed

When SimOptix Setup installed the plugins, the Administrators group owns their files, and the
install stops with "cannot install". Then run `cmake --install build` with administrator rights:
start a PowerShell script that runs it with `Start-Process -Verb RunAs`. Windows asks the user to
permit it. Then check the version in the installed `manifest.json`.
