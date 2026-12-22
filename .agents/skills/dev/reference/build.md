# Building SimOptix

Terms: `reference\terms.md`. The rules for builds: `SKILL.md`, step 3. The version that each build
contains: `reference\release.md`. A short version of this file for human contributors is in
`CONTRIBUTING.md`, "What you need" and "Build".

## What you need

- Visual Studio 2019 or later, or its Build Tools, with the C++ tools. `tools\build\build.ps1`
  finds the newest version through `tools\build\vs_env.bat`. Only 2019 was tried.
- CMake 3.21 or later and Ninja. Versions 4.5.1 and 1.13.2 were tried, and the checks on GitHub use
  them. The CMake that comes with Visual Studio 2019 is too old. CTest, which starts the tests
  (`reference\e2e.md`, "The tests in CTest"), comes with CMake.
- An internet connection for the first configure step in a working copy. This step downloads
  sherpa-onnx's build for Windows (2.0.4) into `build\_deps\` and checks its SHA-256
  (`src\overlays\speech\CMakeLists.txt`). Only the speech program uses it.
- LMU's headers. `src\shared\telemetry\CMakeLists.txt` finds them in `Support\SharedMemoryInterface` in
  the game's folder, in any Steam library. `LMU_SDK` overrides this search. Without the headers, the
  configure step says that they are missing, and both plugins still build. The plugins then read no
  game, but the demo lap of the G-meter and the Coach Overlay still plays.
- The formatters, clang-format and ruff. The Format check on GitHub uses clang-format 23.1.5 and
  ruff 0.17.4.
- pytest, for the hooks' tests (`reference\hooks.md`). The Hooks check on GitHub uses
  pytest 9.2.0.

Install CMake, Ninja, the formatters and pytest from PyPI for the current user. Nothing goes into
the repo.

```
python -m pip install --user cmake==4.5.1 ninja==1.13.2 clang-format ruff pytest==9.2.0
```

pip puts `cmake.exe`, `ctest.exe`, `ninja.exe`, `clang-format.exe`, `ruff.exe` and `pytest.exe` in
the user's Python `Scripts` folder. It shows a warning when that folder is not on `PATH`. Add the
folder to `PATH`.

The plugin builds make OBS's import library from `src\shared\obs_lib\obs.def`.

## What to build, and the tests at the end

| Changed | Build (targets) | Tests at the end |
|---|---|---|
| `src\vr_mirror\core\`, `src\vr_mirror\frame_sources\pimax\` | Both plugins (`SKILL.md`, step 4), `mirror_app` and the e2e targets: `e2e_runner`, `fake_pvr`, `fake_openxr`, `fake_layer_game`, `local_files_e2e`, `auto_sync_e2e`, `pipeline_replay` and `pipeline_output` | Yes |
| `src\shared\` | The same items, and `performance_e2e`. For a telemetry change, also `lmu_fake`, `coach_e2e` and `coach_scripts`. For `src\shared\log.*`, also `speech_e2e`, `openxr_layer` and `openxr_check`. For `src\shared\local_files.*`, also `coach_e2e`, `openxr_layer` and `openxr_check`. For `src\shared\performance\`, also `openxr_layer` and `openxr_check`. For `src\shared\unique_handle.h`, all parts | If the mirror app or e2e use the file. The local files test for a change to `src\shared\local_files.*`, `src\shared\trace_writer.*`, the crash dump, the full telemetry file or the corner reference's file. The performance overlay test for `src\shared\performance\` and `src\shared\text_raster.*`. The speech test for `src\shared\log.*` and `src\shared\unique_handle.h`. The coach test and the coach scripts test for the corner analysis, the lap distance, the corner reference and the fake LMU |
| `src\vr_mirror\obs_plugin\`, `src\overlays\` | Both plugins (`SKILL.md`, step 4): `vr_mirror_obs_plugin` and `overlays_obs_plugin`. The `overlays_obs_plugin` target also builds the speech program (the `speech` target). Also `coach_e2e` and `coach_scripts` for `src\overlays\coach\` and `src\overlays\speech\model_files.*`, `performance_e2e` for `src\overlays\performance\`, and `speech_e2e` for `src\overlays\speech\` and `src\overlays\coach\speech_client.*` | The local files test for the frame trace's files and the full telemetry file, and for the lines that a plugin logs with Debug on or off. The same test for the lines that log a source's settings and the game's eye, and for the file adjacent to a recording. The auto sync test for `src\vr_mirror\obs_plugin\auto_sync\`. The performance overlay test for `src\overlays\performance\`. The coach test and the coach scripts test for the Coach Overlay. The speech test for the speech program and its client. No tests for other changes. Verify as `SKILL.md`, step 5, describes |
| `src\vr_mirror\mirror_app\` | `mirror_app`. If `simoptix_vr_mirror.exe` runs, build `mirror_app_dev` (`simoptix_vr_mirror_dev.exe`), which a build of all parts does not build | Yes, for changes of behaviour |
| `src\vr_mirror\e2e\` | The e2e targets, and `performance_e2e` for `fake_openxr\` | The scenarios that changed. The performance overlay test for `fake_openxr\` |
| `src\overlays\e2e\`, `src\shared\e2e\` | `performance_e2e`, `coach_e2e`, `coach_scripts` and `speech_e2e`, and for `src\shared\e2e\` also the e2e targets. For `src\shared\e2e\openxr_test_lock.*`, also `openxr_check` | The tests that changed. For `src\shared\e2e\`, the local files test, the auto sync test, the performance overlay test and the coach test. Also the speech test and the coach scripts test for `test_files.*`, `log_lines.h` and the other files that their programs use too (`src\overlays\e2e\CMakeLists.txt`), and the e2e suite for the files that `e2e_runner` uses too (`src\vr_mirror\e2e\CMakeLists.txt`) |
| `src\vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `src\vr_mirror\frame_sources\pimax\`. A build of all parts also builds `pvr_layout_check`: the layout check (below the table) | Yes. `ctest --test-dir build -L layout_check` shows whether the build did the layout check |
| `src\vr_mirror\frame_sources\openxr\` | The same items as for `src\vr_mirror\core\`, and `performance_e2e`, `openxr_layer` and `openxr_check`. Then run the check program (`ctest --test-dir build -L openxr_check`). If the layer goes into the game, sign it (`reference\openxr.md`) | The local files test for the layer's log. The e2e suite's OpenXR scenarios (`-R OpenXrScenarioTest`) for the layer's frames (`openxr_layer_frames.*`, `openxr_publisher.*`), the reader (`openxr_source.*`, `openxr_images.*`) and `openxr_share.h`. The performance overlay test for the layer's timing (`openxr_layer_timing.*`, `openxr_frame_timing.*`, `openxr_scene_check.*`). Both for `openxr_session_device.*`. None for the other files |
| `src\vr_mirror\recording_analysis\` | `patch_shift` and `grid_shift` | No |
| `tools\build\` | All parts (`build.ps1` with no option). For `install_obs_plugin.cmake`, also install the plugins | If the programs that the tests run change |
| `tools\test_game\`, `src\vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `test_game`, for `simoptix_test_game.exe` | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup`, after `openxr_layer` and the signature (Setup, below the table) | No. Run it (Windows asks for administrator rights). Check its buttons, and the items that Install, Update and Uninstall leave on the PC |

- **The layout check** of `pvr_interface.h` needs a PC with Pimax's public PC SDK 1.26.1
  (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`. `PVR_SDK`
  sets a different `Include` folder. The compiler does the check: a layout that differs from the
  SDK's stops the build of `pvr_layout_check`. When the build succeeds, its test shows that the
  check ran. Without the SDK, the configure step says so, the program builds without the check,
  and its test shows as not run.
- **Setup** depends on the layer, on both plugins and on the speech program. It builds them when their
  files changed, and puts all four in `simoptix_setup.exe`. The build never signs the layer, and Ninja
  links the layer again only when one of its files changed. A new version changes the layer's files:
  each commit makes a new version, and so does the first change to a tracked file after a commit
  (`.dirty`). So build all parts, then sign the layer, then build `setup`, with no change to a file
  between these steps. The build ends with a warning when the layer in setup has no valid signature, or
  has a different version from the plugins. If you see this warning, sign the layer and build `setup`
  again.

## How to run the builds

One CMake project in the repo's root builds all parts. The `CMakeLists.txt` in each part's folder
holds the part's files and flags. `CMakePresets.json` holds the settings: Ninja, Release and the
`build\` folder. `tools\build\build.ps1` runs `vs_env.bat` and copies the compiler's environment
from it. Then it configures and builds the project with the preset:

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\build.ps1
```

- With no option, it builds all parts. `-Target` builds only the given targets and what they need,
  for example `-Target openxr_layer` or `-Target mirror_app,e2e_runner`. Each e2e test needs the
  programs that it runs, so its target builds them too.
- The build writes its object files, and the files that it makes from the sources, into `build\` in
  the repo's root. Each part's programs and DLLs go to its own `bin\` folder or beside its sources.
  So use only one build folder in each working copy: a build in a second folder writes the same
  programs and DLLs.
- The build stops when the compiler, the linker or the resource compiler shows a warning. The checks
  on GitHub run `build.ps1` (`reference\github.md`).
- Ninja recompiles only what changed. To build everything again, delete `build\`.
- It builds the layer and setup without a signature, so sign after the build, never before
  (Setup, above).
