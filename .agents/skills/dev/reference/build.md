# Building SimOptix

Terms: `reference\terms.md`. The rules for builds: `SKILL.md`, step 3. The version that each build
contains: `reference\release.md`. A short version of this file for human contributors is in
`CONTRIBUTING.md`, "What you need" and "Build".

## What you need

- Visual Studio 2019 or later, or its Build Tools, with the C++ tools. Each `build.bat` finds the
  newest version through `shared\build\vs_env.bat`. Only 2019 was tried.
- LMU's headers. `shared\telemetry\sources.bat` finds them in `Support\SharedMemoryInterface` in the
  game's folder, in any Steam library. `LMU_SDK` overrides this search. Without the headers, both
  plugins build, state this, and read no game (the G-meter's demo lap still plays).
- The formatters, clang-format and ruff, from PyPI for the current user. Nothing goes into the repo.
  Versions 23.1.5 and 0.17.4 were tried.

  ```
  python -m pip install --user clang-format ruff
  ```

  pip puts `clang-format.exe` and `ruff.exe` in the user's Python `Scripts` folder. It shows a
  warning when that folder is not on `PATH`.

The plugin builds make OBS's import library from `shared\obs_lib\obs.def`.

## What to build, and the tests at the end

| Changed | Build | e2e at the end |
|---|---|---|
| `vr_mirror\core\`, `vr_mirror\frame_sources\pimax\` | Both plugins (`SKILL.md`, step 4), `vr_mirror\mirror_app\build.bat`, `vr_mirror\e2e\build.bat` | Yes |
| `shared\` | The same items. Also `shared\telemetry\games\lmu\fake\build.bat` for a telemetry change, and `vr_mirror\frame_sources\openxr\build.bat` for `shared\log.*` and `shared\local_files.*` | If the mirror app or e2e use the file. The local files test for `shared\local_files.*` and the crash dump |
| `vr_mirror\obs_plugin\`, `overlays\` | Both plugins (`SKILL.md`, step 4) | The local files test for the frame trace's files, and for the lines that a plugin logs with Debug on or off. The same test for the lines that log a source's settings and the game's eye, and for the file adjacent to a recording. The auto sync test for `vr_mirror\obs_plugin\auto_sync\`. If not, no. Verify as `SKILL.md`, step 5, describes |
| `vr_mirror\mirror_app\` | `vr_mirror\mirror_app\build.bat`. If `simoptix_vr_mirror.exe` runs, build `simoptix_vr_mirror_dev.exe` | Yes, for changes of behaviour |
| `vr_mirror\e2e\` | `vr_mirror\e2e\build.bat` | The scenarios that changed |
| `vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `vr_mirror\frame_sources\pimax\`, then `vr_mirror\frame_sources\pimax\check\build.bat`: the layout check (below the table) | Yes |
| `vr_mirror\frame_sources\openxr\` | `vr_mirror\frame_sources\openxr\build.bat`, then its check program. If the layer goes into the game, sign it (`reference\openxr.md`) | The local files test for the layer's log. If not, no |
| `vr_mirror\recording_analysis\` | `build.bat` in that folder, for `patch_shift.exe` and `grid_shift.exe` | No |
| `game\`, `vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `game\build.bat`, for `simoptix_game.exe` | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup\build.bat`, after `vr_mirror\frame_sources\openxr\build.bat` and the signature (below the table) | No. Run it (Windows asks for administrator rights). Check its buttons, and the items that Install, Update and Uninstall leave on the PC |

- **The layout check** of `pvr_interface.h` needs a PC with Pimax's public PC SDK 1.26.1
  (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`. `PVR_SDK`
  sets a different `Include` folder. Without the SDK, the check is skipped, with a message.
- **Setup** uses the layer with no change, because a new build of the layer replaces a signed DLL
  with an unsigned DLL. Setup builds both plugins itself, and puts all three in `simoptix_setup.exe`.
  A new worktree has no layer build, so first build and sign the layer there. The build ends with a
  warning when the layer in it has no valid signature, or has a different version from the plugins.

## How to run the builds

- From PowerShell, run the build scripts through `cmd /c "<full path>\build.bat"`. PowerShell does
  not find a `build.bat` with no path from a different folder.
- `shared\build\build_all.ps1` builds all parts in the table's sequence, the layer before setup. It
  fails when a build fails, or when the compiler, the linker or the resource compiler shows a
  warning. The checks on GitHub run it (`reference\github.md`). Each build's output goes to
  `shared\build\obj\logs\`.

  ```
  powershell -NoProfile -ExecutionPolicy Bypass -File shared\build\build_all.ps1
  ```

  It builds the layer and setup without a signature, so run it before you sign, never after.
  Without LMU's headers, the plugins build without LMU, and the fake LMU does not build. Each build
  states this in its log.
