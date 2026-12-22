# Contributing to SimOptix

Thank you for helping. This page is the short version of how to build, test and send a change.
`.agents\skills\dev\SKILL.md` has the rules for the whole repo and the full workflow, written for AI
coding agents and people alike. Beside it are longer procedures (`reference\`) and what was measured
and tried so far (`findings\`). They are plain Markdown and worth reading before a larger change.
`.agents\skills\writing\SKILL.md` and `.agents\skills\docs\SKILL.md` have the rules for writing
docs, and `.agents\skills\code-style\SKILL.md` and `.agents\skills\code-practices\SKILL.md` the
rules for writing code. `.agents\skills\pull-requests\SKILL.md` and `.agents\skills\issues\SKILL.md`
have the rules for writing pull requests, commit messages, issues and comments.
`.agents\skills\public-text\SKILL.md` says what stays out of everything public.
`.agents\skills\thorough-work\SKILL.md` says how to work so that a task is complete the first time.

`AGENTS.md` points coding agents at these skills. Codex, Cursor, Windsurf, Zed and Cline read it
on their own. Claude Code reads it through `CLAUDE.md`. GitHub Copilot reads `AGENTS.md` or `.github\copilot-instructions.md`, which points
at the same skills. Aider reads it when started with `--read AGENTS.md`. Gemini CLI reads it when its
project settings set `context.fileName` to `AGENTS.md`.

Claude Code also runs the project's hooks, which `.claude\settings.json` lists. A hook blocks a shell
command that breaks one of the dev skill's rules for the shell, and explains to the agent why
(`.agents\skills\dev\reference\hooks.md`).

## Terms

| Term | Meaning |
|---|---|
| PVR | Pimax's own name for its client interface: the client library `libPVRClient64.dll` that Pimax Play installs, and the table of functions it hands out. The project's code that wraps it is named after it |
| frame source | The code that delivers the game's frames and head poses to VR Mirror: the Pimax source, the OpenXR source or the demo source (`src\vr_mirror\frame_sources\`) |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`src\vr_mirror\mirror_app\`). The e2e tests run it |
| fake runtime | The stand-in for Pimax's client library that the e2e tests use in place of a headset and a game |
| replay | A real session played back through the fake runtime: its head poses, the runtime's predictions, and every game frame at its real arrival time |
| pipeline replay | `pipeline_replay.exe`. It runs the pipeline's stages offline, without the mirror app, the fake runtime or the GPU |
| data folder | The folder that `SIMOPTIX_DATA` is set to, outside the repo, where analyses of recordings are kept |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| lap distance | The car's distance along the lap from the start line, in metres, at each sample of the car |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| corner reference | The zones of one car on one track, and the best pass through each zone. The telemetry reader keeps them in one file for each car and track |

## Before you start

- **Licence.** SimOptix is GPL-2.0-or-later (`LICENSE`), and what you contribute is licensed the same
  way ("Sign-off", below). Every new source file starts with a copyright line and the licence tag, as
  the existing ones do. Yours carries the year and your name: `Copyright (C) <year> <your name>` and
  `SPDX-License-Identifier: GPL-2.0-or-later`.
- **The game is accessed only through official interfaces.** LMU runs Easy Anti-Cheat. Don't inject code, hook, put DLLs in the game
  folder, or read the game's memory. Use only official interfaces:
  - Pimax's client interface (PVR)
  - LMU's shared memory
  - Windows capture
  - OpenXR's own mechanism for API layers, for the one layer in `src\vr_mirror\frame_sources\openxr\`

  Every build of that layer that goes into the game is signed with a code signing certificate Windows
  trusts, because Easy Anti-Cheat keeps an unsigned one out. Unsigned, the layer runs in LMU only
  when the game is started without Easy Anti-Cheat.
- **The game and Pimax's compositor come first.** Code that runs beside them keeps a minimal footprint:
  - no busy loops
  - no allocations per frame
  - no waiting on the GPU
  - no work while hidden or idle
  - never making the game, Pimax or OBS's render thread wait
- **Third-party code.** Open an issue before adding any. It must be compatible with GPL-2.0, with one
  exception: code that is compatible only with version 3 of the GPL can go into a separate program, and the
  plugins must not link that code. An example is sherpa-onnx, in `simoptix_speech.exe`. All third-party
  code is listed in `THIRD_PARTY_NOTICES.md` with its licence text. Never copy LMU's or Pimax's SDK headers
  into the repo. The builds find LMU's in the game's folder. The part of Pimax's interface that VR Mirror
  uses is declared in the project's own `src\vr_mirror\frame_sources\pimax\pvr_interface.h`, written from
  scratch.

## What you need

| For | Needs |
|---|---|
| Every build | 64-bit Windows. Visual Studio 2019 or later, or its Build Tools, with "Desktop development with C++". The build finds it with `tools\build\vs_env.bat`. Only 2019 has been tried |
| Every build, also | Python 3, then CMake 3.21 or later and Ninja: `python -m pip install --user cmake==4.5.1 ninja==1.13.2`, with pip's `Scripts` folder on PATH. Visual Studio 2019's own CMake is too old. CMake comes with CTest, which starts the tests |
| The first build in each working copy | An internet connection. The configure step downloads sherpa-onnx into `build\` and checks its SHA-256 (`src\overlays\speech\CMakeLists.txt`). `simoptix_speech.exe`, the program that speaks the Coach Overlay's lines, uses it |
| Reading LMU's telemetry | LMU installed through Steam, or `LMU_SDK` set to the game's `Support\SharedMemoryInterface` folder. The build finds that folder in any Steam library. Without it, both plugins build, the build says so, and they read no game. The fake LMU isn't built |
| Trying the plugins | OBS Studio 32.2.2. For VR Mirror's Pimax source, a Pimax headset with Pimax Play running. For its OpenXR source, a headset whose VR software is the active OpenXR runtime, and the API layer installed |
| The layout check of `pvr_interface.h` | Pimax's public PC SDK 1.26.1 (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`, or `PVR_SDK` set to its `Include` folder. Nothing else needs it |
| Signing the OpenXR layer | A code signing certificate of your own that Windows trusts, and `signtool`, which comes with the Visual Studio C++ workload. The repo builds the layer unsigned. Sign `bin\XR_APILAYER_SIMOPTIX_frame_source.dll` with SHA-256 and a timestamp, then install it with `install.ps1` |
| The e2e tests | A Windows SDK with the C++/WinRT headers (the Visual Studio C++ workload has one), Windows 10 1903 or later, and a D3D11 graphics card |
| The recording analysis | Python 3 with numpy. ffmpeg and ffprobe, on PATH or found through `FFMPEG`, set to the full path of `ffmpeg.exe` |
| Formatting the code | Python 3, then `python -m pip install --user clang-format ruff`. pip installs both for your user only, and adds nothing to the repo. Versions 23.1.5 and 0.17.4 were tried |
| The hooks' tests | Python 3, then `python -m pip install --user pytest==9.2.0` |

## Build

One CMake project in the repo's root builds all parts. Each part's `CMakeLists.txt` lists its files
and flags, and `CMakePresets.json` holds the settings (Ninja, Release, the `build\` folder). From the
repo's root, run:

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\build.ps1
```

It sets up Visual Studio's environment, then configures and builds all parts. `-Target` builds only the
targets you give it and what they need, for example `-Target mirror_app,e2e_runner`. A test's target
also builds the programs the test runs. Object files go to `build\`, and each part's programs and DLLs
to its own `bin\` folder or beside its sources, all ignored by git. Use only one build folder in each
working copy: a build in a second one writes the same programs and DLLs. A warning from the compiler,
the linker or the resource compiler stops the build.

| Changed | Build (targets) | e2e tests at the end |
|---|---|---|
| `src\vr_mirror\core\`, `src\vr_mirror\frame_sources\pimax\` | Both plugins, `mirror_app` and the e2e targets (`e2e_runner`, `fake_pvr`, `fake_openxr`, `fake_layer_game`, `local_files_e2e`, `auto_sync_e2e`, `pipeline_replay`, `pipeline_output`) | Yes |
| `src\shared\` | The same, and `performance_e2e`. For a telemetry change, also `lmu_fake`, `coach_e2e` and `coach_scripts`. For `src\shared\log.*`, also `speech_e2e`, `openxr_layer` and `openxr_check`. For `src\shared\local_files.*`, also `coach_e2e`, `openxr_layer` and `openxr_check`. For `src\shared\performance\`, also `openxr_layer` and `openxr_check`. For `src\shared\unique_handle.h`, all parts | If the mirror app or the tests use the file. The local files test for a change to `src\shared\local_files.*`, `src\shared\trace_writer.*`, the crash dump, the telemetry file that VR Mirror's Debug writes or the corner reference's file. The performance overlay test for `src\shared\performance\` and `src\shared\text_raster.*`. The speech test for `src\shared\log.*` and `src\shared\unique_handle.h`. The coach test and the coach scripts test for the corner analysis, the lap distance, the corner reference or the fake LMU |
| `src\vr_mirror\obs_plugin\`, `src\overlays\` | Both plugins (`vr_mirror_obs_plugin`, `overlays_obs_plugin`), `coach_e2e` and `coach_scripts` for `src\overlays\coach\` and `src\overlays\speech\model_files.*`, `performance_e2e` for `src\overlays\performance\`, and `speech_e2e` for `src\overlays\speech\` and `src\overlays\coach\speech_client.*` | The local files test for a change to the trace files or the telemetry file that VR Mirror's Debug writes, to what a plugin logs with Debug on or off, to the lines that log a source's settings and the game's eye, or to the file beside a recording. The auto sync test for `src\vr_mirror\obs_plugin\auto_sync\`. The performance overlay test for `src\overlays\performance\`. The coach test and the coach scripts test for `src\overlays\coach\`. The speech test for `src\overlays\speech\` and `src\overlays\coach\speech_client.*`. No tests for other changes. Check in OBS (below) |
| `src\vr_mirror\mirror_app\` | `mirror_app` | Yes, for a change in behaviour |
| `src\vr_mirror\e2e\` | The e2e targets, and `performance_e2e` for `fake_openxr\` | The scenarios that changed. The performance overlay test for `fake_openxr\` |
| `src\overlays\e2e\`, `src\shared\e2e\` | `performance_e2e`, `coach_e2e`, `coach_scripts` and `speech_e2e`, and for `src\shared\e2e\` also the e2e targets. For `src\shared\e2e\openxr_test_lock.*`, also `openxr_check` | The tests that changed. For `src\shared\e2e\`, the local files test, the auto sync test, the performance overlay test and the coach test. Also the speech test and the coach scripts test for `test_files.*`, `log_lines.h` and the other files that their programs use too (`src\overlays\e2e\CMakeLists.txt`), and the e2e suite for the files that `e2e_runner` uses too (`src\vr_mirror\e2e\CMakeLists.txt`) |
| `src\vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `src\vr_mirror\frame_sources\pimax\`. A build of all parts also builds `pvr_layout_check`, whose build checks the declarations against Pimax's headers. Without the SDK the configure step says so, and its test shows as not run | Yes, and `ctest --test-dir build -L layout_check` |
| `src\vr_mirror\frame_sources\openxr\` | The same as for `src\vr_mirror\core\`, and `performance_e2e`, `openxr_layer` and `openxr_check`. Then run the check program, and sign the layer if it goes into the game | The local files test for the layer's log. The e2e suite's OpenXR scenarios (`-R OpenXrScenarioTest`) for the layer's frames (`openxr_layer_frames.*`, `openxr_publisher.*`), the reader (`openxr_source.*`, `openxr_images.*`) and `openxr_share.h`. The performance overlay test for the layer's timing (`openxr_layer_timing.*`, `openxr_frame_timing.*`, `openxr_scene_check.*`). Both for `openxr_session_device.*`. None for the other files |
| `src\vr_mirror\recording_analysis\` | `patch_shift`, `grid_shift` | No |
| `tools\build\` | All parts (`build.ps1` with no option). For `install_obs_plugin.cmake`, also install the plugins | If the programs that the tests run change |
| `tools\test_game\`, `src\vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `test_game` (`simoptix_test_game.exe`) | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup`, after `openxr_layer` (and signing). It builds both plugins and `simoptix_speech.exe` too. Change no file between signing and this build: a new commit or a first uncommitted change makes a new version, which links the layer again without its signature. The build then ends with a warning. If you see it, sign the layer and build `setup` again | No. Check its window and what it installs |

To install the plugins, build them, then run `cmake --install build`. It copies each plugin's DLL to
`C:\ProgramData\obs-studio\plugins\<its name>\bin\64bit`. It copies the plugin's `manifest.json`, from
which OBS 32 reads the plugin's name and version, to `data` beside `bin`. It also copies the sources'
icons from the plugin's `data\icons` folder to `data\icons` there. For Overlays, it also copies
`simoptix_speech.exe` and the files that it needs to the `speech` folder in `data`.
`--component simoptix_vr_mirror` or `--component simoptix_overlays` installs only that plugin. OBS must
be closed, because it holds the DLLs. Install both from the same build, because the telemetry they share
checks that they match. Plugins that SimOptix Setup installed belong to the administrators: the install
then stops with "cannot install", and it has to run as administrator.

## Test

SimOptix is tested end to end, not by unit tests. Each plugin has its tests in its own `e2e\`
folder: VR Mirror's in `src\vr_mirror\e2e\`, the Overlays plugin's in `src\overlays\e2e\`. The code that the
tests of both plugins use is in `src\shared\e2e\`. The scenarios in `src\vr_mirror\e2e\` run the real mirror
app against the fake runtime, which plays synthetic head motion or a replay. They capture the window the way
OBS does and measure what a viewer would see. `src\vr_mirror\e2e\README.md` says what each scenario checks.

Each C++ test is a GoogleTest test (`third_party\googletest\`). CTest runs the tests, and selects them
by their program's label: `e2e`, `local_files`, `performance`, `auto_sync`, `coach_obs`,
`coach_scripts`, `speech`, `openxr_check`, `pipeline_output` and `layout_check`.
`ctest --test-dir build -N -L <label>` lists a label's tests.

Some tests show as not run when the PC doesn't have what they need:
- the OpenXR layer's check program, without a headset and its OpenXR runtime
- the auto sync tests, without their recording
- the local files tests of VR Mirror's telemetry file and of the corner references, and the coach test,
  without LMU's headers
- the layout check, without Pimax's SDK

How to write a test: `.agents\skills\dev\reference\e2e.md`, "The tests in CTest".

To run the e2e suite:

1. Build the mirror app and the e2e targets (a build of all parts has them).
2. Close LMU, the other VR games and apps that use OpenXR, and the mirror app. For runs whose numbers
   are compared, close Pimax Play too, because its compositor disturbs the timing.
3. From the repo's root, run `ctest --test-dir build -L e2e --output-on-failure`. The 44 runs take about
   11 minutes, each in a small window on top of everything. Don't use the PC meanwhile.
4. Compare the results with `.agents\skills\dev\reference\e2e_results.md`, and update the numbers there
   when they change for a reason. Each run's files are in `src\vr_mirror\e2e\out\`, and each test's measures
   in `build\test_results\e2e\`.

Each scenario is one test, which runs it at both smoothings. To run some scenarios only, replace
`-L e2e` with `-R` and a part of a test's name, for example `-R HeadIsStill`. `src\vr_mirror\e2e\README.md`
("Scenarios") lists the tests.

Some tests run a fake OpenXR game, the OpenXR layer's check program, or OBS. Only one of these can run on
the PC at a time: a second one, from another working copy, stops at once and fails.

A change only to comments or docs changes no program, so it needs no tests.

The local files test (`src\vr_mirror\e2e\bin\local_files_e2e.exe`) checks the files the plugins and the
OpenXR layer write under `%LOCALAPPDATA%\simoptix`: crash dumps, the layer's logs, the corner
references, and the traces and the telemetry file that VR Mirror's Debug writes. It also checks the
settings and the game's eye in OBS's log and the trace, the lines that OBS's log has with Debug on and
with Debug off, and the file beside a recording. It runs the built plugins in a private copy of OBS,
and the built layer in a fake game. In the tests of VR Mirror's telemetry file and of the corner
references, a fake LMU publishes the telemetry. The build makes the fake LMU only when it finds LMU's
headers.

Build all parts first, or only the `local_files_e2e` target, which also builds both plugins, the layer
and the fakes. Close OBS, LMU, and the other VR games and apps that use OpenXR, and run
`ctest --test-dir build -L local_files --output-on-failure`. The tests take about 3 minutes together.
The first time that a test runs OBS, the test takes longer, because it copies OBS (466 MB). Later tests
and runs use the same copy.

The performance overlay test (`src\overlays\e2e\bin\performance_e2e.exe`) runs the built Overlays plugin in
a private copy of OBS, with fake OpenXR games. It reads the Performance Overlay's numbers back from
OBS's recording (`src\overlays\e2e\README.md`). Build all parts first, or only the `performance_e2e` target.
Close the same programs as for the local files test, and run
`ctest --test-dir build -L performance --output-on-failure`. It takes about a minute.

The auto sync test (`src\vr_mirror\e2e\bin\auto_sync_e2e.exe`) checks auto sync in the built plugin, in a
private copy of OBS, with a fake game that plays a cut of a real recording of LMU's menus. The cut
stays in the data folder, so the test runs only on a PC that has it. After a change to
`src\vr_mirror\obs_plugin\auto_sync\`, to the fakes that the test uses or to `src\shared\e2e\`, run the test
with `ctest --test-dir build -L auto_sync --output-on-failure`. It starts OBS three times, for about 10 s
each, and you hear its sound. Play no other sound meanwhile, because other sound drowns the menus' ticks.

The coach test (`src\overlays\e2e\bin\coach_e2e.exe`) runs the built plugins in a private copy of OBS, with
the fake LMU's made-up corners and laps. It checks what the Coach Overlay logs after each corner and
each zone pass, the line that it speaks, and the corner reference's file. A second test in the program
checks the sample that the Coach Overlay speaks when the user selects a voice. Run them after a change
to the corner analysis, the lap distance, the corner reference, the Coach Overlay, the fake LMU or
`src\shared\e2e\`. Build all parts first, or only `coach_e2e`, whose target also builds both plugins,
`simoptix_speech.exe` and, when the build finds LMU's headers, the fake LMU. Before the first run, run the
speech test (below). It downloads the voice model (the files that `simoptix_speech.exe` speaks with),
which both tests need. Close the same programs as for the local files test, and run
`ctest --test-dir build -L coach_obs --output-on-failure`. The two tests take about 5 minutes together, and
the Coach Overlay speaks 7 lines on Windows' default audio device.

The coach scripts test (`src\overlays\e2e\bin\coach_scripts.exe`) checks the same corners and laps without
OBS or the fake LMU, in less than a second. It makes the same checks, except the checks of the corner
reference's file and of `simoptix_speech.exe`. It also checks cases that the coach test does not cover,
for example a zone pass that ends while OBS hides the overlay (`src\overlays\e2e\README.md`, "The coach
scripts test"). Run it after a change to the corner analysis, the lap distance, the corner reference,
the Coach Overlay or the fake LMU, with `ctest --test-dir build -L coach_scripts --output-on-failure`.
This command also runs the voice words test, which checks that the voice model knows each word that the
Coach Overlay can speak. The voice words test needs the voice model, as the coach test does.

The speech test (`src\overlays\e2e\bin\speech_e2e.exe`) runs `simoptix_speech.exe` without OBS. It checks
the download of the voice model, the time from a line to its first sound, the sample that a voice speaks
when the user selects it, and the plugin's client. It also checks that a new line cuts off the line
before it, and that the program ends when its input closes. Run it after a change to `src\overlays\speech\`,
to `src\overlays\coach\speech_client.*`, or to the files in `src\shared\` that it uses (the table in "Build").
Close OBS, and run `ctest --test-dir build -L speech --output-on-failure`. It takes about 2 minutes and
plays lines on Windows' default audio device. Its first run downloads the voice model (366 MB).

The pipeline replay (`src\vr_mirror\e2e\bin\pipeline_replay.exe`) runs in about a second. Use it to find out
why a scenario fails, to check that a refactor changes nothing, and to see what another setting would have
shown in a stretch of a real recording (`.agents\skills\dev\reference\e2e.md`).
`src\vr_mirror\e2e\pipeline_replay\golden_expected.txt` holds its expected output, as GitHub builds it. The
Pipeline output test (`ctest --test-dir build -L pipeline_output`) fails when the pipeline replay's
output differs from this file, and the Pipeline output check on GitHub runs this test. When your change is meant to change the output, the
failed check uploads the new `golden_expected.txt`. Commit it with your change. A build with another
compiler can differ from the file in the last bits with nothing changed.

- New behaviour in the pipeline gets a scenario, or a new measure in an existing one.
- A pipeline bug gets a scenario that fails before the fix, when the fake runtime can produce the
  conditions. If it can't, extend the fake. Don't add test hooks to the mirror app.
- Never loosen a scenario's limits or remove a scenario to get a pass. Report failures with their
  numbers.

**Checking by hand.** The tests cover:
- VR Mirror's core and the mirror app
- the files and the log lines that the plugins and the layer write, among them what the Coach
  Overlay logs after each corner and each zone pass
- auto sync
- the Performance Overlay's numbers
- what the Coach Overlay speaks, and `simoptix_speech.exe`
- with the headset on, the OpenXR layer's check program

Check the rest by hand: everything else in the OBS plugins, the G-meter, what the Coach Overlay draws,
LMU's telemetry, the OpenXR layer in the game and real hardware timing.
- Install the plugins and read OBS's log (`%APPDATA%\obs-studio\logs`) for their lines. Crash dumps go
  to `%LOCALAPPDATA%\simoptix`, and the newest 10 are kept.
- Without the game, `src\shared\telemetry\games\lmu\fake\lmu_fake.exe` publishes a made-up lap on LMU's
  telemetry interface for 60 s, while LMU is closed. `--race` adds a race start and finish, for race
  auto-record. `--menus` publishes one update and then nothing, as when LMU shows its menus, to check
  that Debug writes no telemetry file then. `lmu_fake.exe 220 --corners` plays made-up corners and laps, for the
  Coach Overlay. They take about 205 s, so the command sets the run time to 220 s. The default is 60 s.
- For visual changes, measure positions in a screenshot of the OBS preview. Judge sharpness only at
  1:1 (OBS's Preview Scaling → Canvas).
- For the OpenXR layer, build it and run its check program with the headset on:
  `ctest --test-dir build -L openxr_check --output-on-failure`
  (`.agents\skills\dev\reference\openxr.md`).

Say in the pull request what you checked, with numbers, and what you couldn't check.

## The code in short

The full rules for the code are in `.agents\skills\code-practices\SKILL.md` (how the code is built)
and `.agents\skills\code-style\SKILL.md` (how it reads). The rules for the whole repo are in
`.agents\skills\dev\SKILL.md` ("Rules"). The most important rules:
- **Each part in its place.** `src\` holds the plugins, the OpenXR layer and the code that the plugins
  share, with their tests and their own tools. `setup\` holds SimOptix Setup, and `third_party\` holds
  third-party code. `tools\` holds only the tools that belong to no single part: the build script with
  the CMake code that all parts use, and the test game. Put a new test or tool for one part in that
  part's folder.
- **Two independent plugins.** VR Mirror and Overlays each build, install and run alone. What both
  need is in `src\shared\` and compiled into each.
- **Layers, with dependencies pointing inwards.** `src\vr_mirror\core\` is independent of OBS, windows and
  where the frames come from. The frame sources and the hosts include it, and it includes none of them.
- **Logic apart from input and output.** Maths, filters, state machines and decisions take time and
  inputs as parameters and make no D3D, OBS, PVR, Win32 or shared-memory calls. The code that makes
  those calls stays thin.
- **Every pipeline stage can be swapped.** Each stage answers one question through a small interface.
  A new way of doing a stage is its own files, tried in the tests side by side before it becomes the
  default (`.agents\skills\dev\reference\pipeline.md`).
- **One responsibility per file.** Each header starts with a comment that says what the file is and
  what it deliberately doesn't know. Before you add a function to a file that mixes responsibilities,
  or that is longer than about 500 lines, split out the part that the function belongs to.
- **Code that two files need is one function.** Put it in a file that both use. A value that two
  places need has one definition. The exception is a log text that a test looks for: the tests have
  their own copy.
- **A message states only the cause that the code checked.** For any other cause, it shows the error's
  own text.
- **Tests.** A test's name starts with `Should` and states what must be true
  (`ShouldLogRefusedHandshake_WhenDebugIsOff`). Its body shows the settings, the run and each check. The
  `Expect` functions, which do the checks, only read the run's results and change nothing. Don't add a
  comment that describes what the test checks (`.agents\skills\code-style\SKILL.md`, "Tests").
- **Threads.** Comment which thread owns each member. Share only through `std::atomic` or a briefly
  held mutex. Threads catch everything, log it and stop cleanly.
- **Consistency comes first.** One thing has one name everywhere: in the code, the comments, the docs
  and what OBS shows. Parts that do the same kind of job do it the same way, with the same names. A name
  that breaks the pattern is renamed everywhere in the same change, even a setting key saved in users'
  scenes (`.agents\skills\dev\SKILL.md`, "Consistency comes first").
- **Names.**
  - A part's name is its folder's: `frame_sources\pimax\` holds `pimax_source.*` and `PimaxSource`.
  - File names and the names programs see are snake_case with `simoptix_`, without hyphens. Some
    names are different:
    - The files that the plugins and the OpenXR layer write under `%LOCALAPPDATA%\simoptix` have no
      `simoptix_`, for example `trace_<date>_<time>_ticks.csv`. When a trace starts in the same second
      as an earlier one, its name has a hyphen and a number after the time:
      `trace_<date>_<time>-2_ticks.csv`.
    - The notes file beside a recording has the recording's name.
    - The voice model's files, in the `speech\` folder there, keep the model's own names, for
      example `model.onnx`.
    - The files on a GitHub Release of SimOptix have hyphens, for example `SimOptixSetup-<version>.exe`.
  - "PVR" is the name for the code that wraps Pimax's client interface. "Pimax" is the name for the
    rest: the frame source, the headset and Pimax's software.
  - What OBS shows is "SimOptix: <what>", matching the id.
  - A number's name has its unit (`kIdleWaitMs`). The unit is optional for seconds, metres and metres per
    second.

  The details are in `.agents\skills\code-style\SKILL.md`, "Names".
- **Logging.** Log state changes once. Periodic stats go out at most every 10 s.
- **Style.** clang-format (`.clang-format`) lays out the C++ and HLSL, and ruff (`ruff.toml`) the
  Python. Run both on the files you changed before committing:
  `clang-format -i <files>` and `ruff format <files>`. The rules they can't apply (paragraphs, names,
  comments, tests) are in `.agents\skills\code-style\SKILL.md`.

## Commits and pull requests

- Make one small commit per change. The subject is `type(scope): summary`. Write the summary in the
  imperative mood and in plain words, in 50 characters at most, for example
  `fix(overlays): move the G-meter's live G up 1 px`. The body says why. The pull request's title has
  the same form ("The title" in `.agents\skills\pull-requests\SKILL.md`).
- Docs move with the code. When behaviour, settings or files change, update the matching README in
  the same commit. READMEs describe what the project is and does. How to work on it, and the rules,
  go here, in `.agents\skills\dev\` and in the code-practices and code-style skills. Write docs by
  `.agents\skills\docs\SKILL.md`. Before committing, do all of its check ("The check before you
  commit a doc"). The check script is only its first step. Record approaches that were tried and
  dropped, with the measured reason, in the part's findings file
  (`.agents\skills\dev\findings\<part>.md`).
- Never commit build output, captures or local `.ini` files.
- Sign off every commit ("Sign-off", below).
- Send changes as a pull request against `main`. Say what changed and why. Also say what you
  verified: the builds, the e2e results if the code in `src\vr_mirror\core\` or `src\vr_mirror\mirror_app\`
  changed (not only its comments), and what you checked by hand. The description covers that change
  only. How the work went and details of your own PC stay out. Plans, next steps and work on other
  branches go in an issue.
- Start the description with the issues it closes and works on, one line each. Use
  `Fixes #<number>` for an issue whose "Done when" the change meets, and GitHub closes it at the merge.
  Give each issue its own line, because in `Fixes #12, #27` GitHub closes only #12. Use
  `Part of #<number>` for an issue the change works on and leaves open.
- GitHub checks each pull request, and a failing check fails it: Build (every part, with no warnings),
  Format (clang-format and ruff), Docs, Hooks (the tests of Claude Code's hooks, with pytest), Public text and
  Pipeline output (the pipeline replay's output against
  `src\vr_mirror\e2e\pipeline_replay\golden_expected.txt`, with CTest), in
  `.github\workflows\checks.yml`. A pull request that changes only Markdown files skips Build and
  Pipeline output, because no build reads them, and runs the other checks. Changelog checks the label
  and the Changelog section the way a release reads them, and the title's form and type. Description
  checks the description's public text. Both run each time the title, the description or the label
  changes (`.github\workflows\pull_request.yml`). The Changelog section ends the description, so
  nothing goes after it. GitHub's runners have no LMU, no Pimax SDK, no headset and no graphics card,
  so the e2e suite, the local files test, the performance overlay test, the auto sync test, the coach
  tests and the speech test run only by hand (Test, above). Say in the pull request what you checked by
  hand.
- Give the pull request one label, which decides whether it has lines in `CHANGELOG.md` and the
  types its title may start with. Issues take the same labels.
  - If users notice the change, label it `feature`, `change`, `bug`, `deprecation` or `security`.
    Then write one to three lines in the Changelog section of its description, each under its
    heading: `### Added`, `### Changed`, `### Deprecated`, `### Removed`, `### Fixed` or
    `### Security`. Write them for a VR sim racer, in plain words with no code names, as
    `.agents\skills\docs\SKILL.md` says ("The changelog").
  - If only contributors notice it, label it `documentation` (contributors' docs, the skills,
    findings) or `maintenance` (tests, refactors, the build, the checks), and leave the Changelog
    section empty.
- GitHub Copilot reviews each pull request that is not a draft, when it opens and after a push,
  but not after each push. Answer each of its comments. If the comment finds a problem, correct it
  and answer with the commit. If not, answer with the reason.
- Keep personal information out of everything public: every file in the repo, commit messages, branch
  names, pull requests, issues and comments. That means recording names, dates and times (of your
  sessions and of your work on the code alike), tracks, cars and local paths. Git and GitHub keep every version.
  `.agents\skills\public-text\SKILL.md` lists what stays out. Before each commit,
  `python -I .agents\skills\public-text\check_public_text.py --staged` lists lines to review.

## Releases

SimOptix has one version for all its parts, in `version.txt` at the repo's root, such as 0.1.0. Every
build carries it, and a build that isn't a release adds the commits since the last one
(`0.1.0+12.gabc1234`). The maintainer makes the releases.

1. In a "chore(release): v<version>" pull request, bump `version.txt` and run
   `python -I .agents\skills\dev\release.py`. It writes the release's section of `CHANGELOG.md` from
   the labels and Changelog sections of the pull requests since the last release.
2. After it merges, tag the merge commit on `main` as `v<version>`, annotated.
3. Build the OpenXR layer from the tag, and sign it, because the version in it makes every build a new
   DLL.
4. Build SimOptix Setup, which builds both plugins and `simoptix_speech.exe`, and carries them and
   the signed layer. Sign it too.
5. Create the GitHub Release with that section of `CHANGELOG.md` as its notes, and the built files:
   SimOptix Setup, and zips of the plugins and of the layer.

While the version starts with 0, a patch release (0.1.1) holds only fixes. A minor one (0.2.0) adds or
changes things, and also anything that breaks. `.agents\skills\dev\reference\release.md` has the
details.

## Sign-off

Every commit ends with a sign-off line with your name and email:

```
Signed-off-by: Your Name <you@example.com>
```

`git commit -s` adds it from your git config (`user.name` and `user.email`).

By signing off, you certify the [Developer Certificate of Origin 1.1](https://developercertificate.org/)
(DCO). In short, you have the right to submit the change under the project's licence, and the record of
the change, with your sign-off, stays public.

Your contribution is licensed under the project's licence, GPL-2.0-or-later, and you keep its copyright.

If commits in your pull request lack the line, add it to every commit of your branch after `main`, then
push the branch again:

```
git rebase --signoff main
```

```
git push --force-with-lease
```
