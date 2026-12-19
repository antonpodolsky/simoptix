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
| frame source | The code that delivers the game's frames and head poses to VR Mirror: the Pimax source, the OpenXR source or the demo source (`vr_mirror\frame_sources\`) |
| host | A program that runs VR Mirror's pipeline and shows its result: the OBS plugin or the mirror app |
| mirror app | `simoptix_vr_mirror.exe`, VR Mirror in a desktop window (`vr_mirror\mirror_app\`). The e2e tests run it |
| fake runtime | The stand-in for Pimax's client library that the e2e tests use in place of a headset and a game |
| replay | A real session played back through the fake runtime: its head poses, the runtime's predictions, and every game frame at its real arrival time |
| pipeline replay | `pipeline_replay.exe`. It runs the pipeline's stages offline, without the mirror app, the fake runtime or the GPU |
| data folder | The folder that `SIMOPTIX_DATA` is set to, outside the repo, where analyses of recordings are kept |
| auto sync | How a VR Mirror source puts the game's sound in step with its view by itself. It times the ticks of LMU's menus against the items that light up under the pointer |
| lap distance | The car's distance along the lap from the start line, in metres, at each sample of the car |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | Of the zone passes through a zone that never had 2 or more wheels off the road, the fastest |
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
  - OpenXR's own mechanism for API layers, for the one layer in `vr_mirror\frame_sources\openxr\`

  Every build of that layer that goes into the game is signed with a code signing certificate Windows
  trusts, because Easy Anti-Cheat keeps an unsigned one out. Unsigned, the layer runs only in LMU
  started without Easy Anti-Cheat.
- **The game and Pimax's compositor come first.** Code that runs beside them keeps a minimal footprint:
  - no busy loops
  - no allocations per frame
  - no waiting on the GPU
  - no work while hidden or idle
  - never making the game, Pimax or OBS's render thread wait
- **Third-party code.** Open an issue before adding any. It must be compatible with GPL-2.0, and it is
  listed in `THIRD_PARTY_NOTICES.md` with its licence text. Code that is compatible only with version 3
  of the GPL goes only into a separate program, which the plugins do not link, as sherpa-onnx does.
  Never copy LMU's or Pimax's SDK headers into the repo. The builds find LMU's in the game's folder. The
  part of Pimax's interface that VR Mirror uses is declared in the project's own
  `vr_mirror\frame_sources\pimax\pvr_interface.h`, written from scratch.

## What you need

| For | Needs |
|---|---|
| Every build | 64-bit Windows. Visual Studio 2019 or later, or its Build Tools, with "Desktop development with C++". The build finds it with `shared\build\vs_env.bat`. Only 2019 has been tried |
| Every build, also | Python 3, then CMake 3.21 or later and Ninja: `python -m pip install --user cmake==4.5.1 ninja==1.13.2`, with pip's `Scripts` folder on PATH. Visual Studio 2019's own CMake is too old |
| The first build in each working copy | An internet connection. The configure step downloads sherpa-onnx into `build\` and checks its SHA-256 (`overlays\speech\CMakeLists.txt`). `simoptix_speech.exe`, the program that speaks the Coach Overlay's lines, uses it |
| Reading LMU's telemetry | LMU installed through Steam, or `LMU_SDK` set to the game's `Support\SharedMemoryInterface` folder. The build finds that folder in any Steam library. Without it, both plugins build, the build says so, and they read no game. The fake LMU isn't built |
| Trying the plugins | OBS Studio 32.2.2. For VR Mirror's Pimax source, a Pimax headset with Pimax Play running. For its OpenXR source, a headset whose VR software is the active OpenXR runtime, and the API layer installed |
| The layout check of `pvr_interface.h` | Pimax's public PC SDK 1.26.1 (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`, or `PVR_SDK` set to its `Include` folder. Nothing else needs it |
| Signing the OpenXR layer | A code signing certificate of your own that Windows trusts, and `signtool`, which comes with the Visual Studio C++ workload. The repo builds the layer unsigned. Sign `bin\XR_APILAYER_SIMOPTIX_frame_source.dll` with SHA-256 and a timestamp, then install it with `install.ps1` |
| The e2e tests | A Windows SDK with the C++/WinRT headers (the Visual Studio C++ workload has one), Windows 10 1903 or later, and a D3D11 graphics card |
| The recording analysis | Python 3 with numpy. ffmpeg and ffprobe, on PATH or found through `FFMPEG`, set to the full path of `ffmpeg.exe` |
| Formatting the code | Python 3, then `python -m pip install --user clang-format ruff`. pip installs both for your user only, and adds nothing to the repo. Versions 23.1.5 and 0.17.4 were tried |

## Build

One CMake project in the repo's root builds all parts. Each part's `CMakeLists.txt` lists its files
and flags, and `CMakePresets.json` holds the settings (Ninja, Release, the `build\` folder). From the
repo's root, run:

```
powershell -NoProfile -ExecutionPolicy Bypass -File shared\build\build.ps1
```

It sets up Visual Studio's environment, then configures and builds all parts. `-Target` builds only the
targets you give it and what they need, for example `-Target mirror_app,e2e_runner`. A test's target
also builds the programs the test runs. Object files go to `build\`, and each part's programs and DLLs
to its own `bin\` folder or beside its sources, all ignored by git. Use only one build folder in each
working copy: a build in a second one writes the same programs and DLLs. A warning from the compiler,
the linker or the resource compiler stops the build.

| Changed | Build (targets) | e2e tests at the end |
|---|---|---|
| `vr_mirror\core\`, `vr_mirror\frame_sources\pimax\` | Both plugins, `mirror_app` and the e2e targets (`e2e_runner`, `fake_pvr`, `fake_openxr`, `fake_layer_game`, `local_files_e2e`, `auto_sync_e2e`, `pipeline_replay`) | Yes |
| `shared\` | The same, and `lmu_fake` and `coach_e2e` for a telemetry change, and `openxr_layer` for `shared\log.*`, `shared\local_files.*`, `shared\unique_handle.h` and `shared\performance\` | If the mirror app or the tests use the file. The local files test for a change to `shared\local_files.*`, `shared\trace_writer.*`, the crash dump, the telemetry file that VR Mirror's Debug writes or the corner reference's file. The coach test for the corner analysis, the lap distance, the corner reference or the fake LMU |
| `vr_mirror\obs_plugin\`, `overlays\` | Both plugins (`vr_mirror_obs_plugin`, `overlays_obs_plugin`), `coach_e2e` for `overlays\coach\`, and `speech_e2e` for `overlays\speech\` and `overlays\coach\speech_client.*` | The local files test for the trace files and the telemetry file that VR Mirror's Debug writes, what a plugin logs with Debug on or off, the lines that log a source's settings and the game's eye, or the file beside a recording. The auto sync test for `vr_mirror\obs_plugin\auto_sync\`. The coach test for `overlays\coach\`. The speech test for `overlays\speech\` and `overlays\coach\speech_client.*`. Otherwise no. Check in OBS (below) |
| `vr_mirror\mirror_app\` | `mirror_app` | Yes, for a change in behaviour |
| `vr_mirror\e2e\` | The e2e targets | The scenarios that changed |
| `overlays\e2e\`, `shared\e2e\` | `coach_e2e` and `speech_e2e`, and for `shared\e2e\` also the e2e targets | The tests that changed. For `shared\e2e\`, the local files test, the auto sync test and the coach test, and for `shared\e2e\child_processes.*` also the e2e suite and the speech test |
| `vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `vr_mirror\frame_sources\pimax\`. A build of all parts also builds and runs `pvr_layout_check`, which checks the declarations against Pimax's headers. Without the SDK the configure step says so, and there is no such target | Yes |
| `vr_mirror\frame_sources\openxr\` | `openxr_layer` and `openxr_check`, then run the check program, then sign the layer if it goes into the game | The local files test for the layer's log. Otherwise no |
| `vr_mirror\recording_analysis\` | `patch_shift`, `grid_shift` | No |
| `game\`, `vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `game` (`simoptix_game.exe`) | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup`, after `openxr_layer` (and signing). It builds both plugins and `simoptix_speech.exe` too. Change no file between signing and this build: a new commit or a first uncommitted change makes a new version, which links the layer again without its signature. The build then ends with a warning. Sign the layer and build `setup` again | No. Check its window and what it installs |

To install the plugins, build them, then run `cmake --install build`. It copies each plugin's DLL to
`C:\ProgramData\obs-studio\plugins\<its name>\bin\64bit`. It copies the plugin's `manifest.json`, from
which OBS 32 reads the plugin's name and version, to `data` beside `bin`. It also copies the sources'
icons from the plugin's `data\icons` folder to `data\icons` there, and `simoptix_speech.exe`, with the
files that it needs, to the `speech` folder in the Overlays plugin's `data`.
`--component simoptix_vr_mirror` or `--component simoptix_overlays` installs only that plugin. OBS must
be closed, because it holds the DLLs. Install both from the same build, because the telemetry they share
checks that they match. Plugins that SimOptix Setup installed belong to the administrators: the install
then stops with "cannot install", and it has to run as administrator.

## Test

SimOptix is tested end to end, not by unit tests. Each plugin has its tests in its own `e2e\`
folder: VR Mirror's in `vr_mirror\e2e\`, the Overlays plugin's in `overlays\e2e\`. The code that both
use to run OBS is in `shared\e2e\`. The scenarios in `vr_mirror\e2e\` run the real mirror app against
the fake runtime, which plays synthetic head motion or a replay. They capture the window the way OBS
does and measure what a viewer would see. `vr_mirror\e2e\README.md` says what each scenario checks.

1. Build the mirror app and the e2e targets (a build of all parts has them).
2. Close LMU and the mirror app. For runs whose numbers are compared, close Pimax Play too, because its
   compositor disturbs the timing.
3. Run `vr_mirror\e2e\bin\e2e_runner.exe`. To run some scenarios only, pass their names
   (`e2e_runner.exe head_still`). `--list` lists them. The 40 runs take about 10 minutes, each in a
   small window on top of everything. Don't use the PC meanwhile.
4. Compare the results with `.agents\skills\dev\reference\e2e_results.md`, and update the numbers there
   when they change for a reason. Each run's files are in `vr_mirror\e2e\out\<scenario>\`.

A change only to comments or docs changes no program, so it needs no tests.

The local files test (`vr_mirror\e2e\bin\local_files_e2e.exe`) checks the files the plugins and the
OpenXR layer write under `%LOCALAPPDATA%\simoptix`: the traces and the telemetry file that VR
Mirror's Debug writes, the corner references, crash dumps and the layer's logs. It also checks the
settings and the game's eye in OBS's log and the trace, the lines that OBS's log has with Debug on
and with Debug off, and the file beside a recording. It runs the built plugins in a private copy of
OBS, and the built layer in a fake game. Build all parts first, or only the `local_files_e2e` target,
which also builds both plugins, the layer and the fakes, and the fake LMU when LMU's headers are
found.
Without the fake LMU, the test skips the checks of the telemetry file and the corner references.
Close OBS and LMU. It takes about two minutes, and its first run copies OBS (466 MB).

The auto sync test (`vr_mirror\e2e\bin\auto_sync_e2e.exe`) checks auto sync in the built plugin, in a
private copy of OBS, with a fake game that plays a cut of a real recording of LMU's menus. The cut
stays in the data folder, so it runs only where it is. Run it after a change to `vr_mirror\obs_plugin\auto_sync\`.
It takes about half a minute, and its sound is heard. Play no other sound meanwhile: it drowns the ticks.

The coach test (`overlays\e2e\bin\coach_e2e.exe`) runs the built plugins in a private copy of OBS, with
the fake LMU's made-up corners and laps. It checks what the Coach Overlay shows after each corner and
each zone pass, what it speaks after a zone pass, the sample that it speaks when the user selects a
voice, and the corner reference's file. Run it after a change to the corner analysis, the lap distance,
the corner reference, the Coach Overlay or the fake LMU. Build all parts first, or only the `coach_e2e`
target, which also builds the Overlays plugin and, when LMU's headers are found, the fake LMU. Close OBS
and LMU. It takes about five minutes, and the Coach Overlay speaks 7 lines on Windows' default audio
device. With `--scripts`, it runs without OBS and the fake LMU, in less than a second. It makes the same
checks, except the checks of the reference file, of the sample and of `simoptix_speech.exe`. It also
checks that the voice model knows each word that the Coach Overlay can speak. With or without
`--scripts`, it needs the voice model, so run the speech test (below) one time first.

The speech test (`overlays\e2e\bin\speech_e2e.exe`) runs `simoptix_speech.exe` without OBS. It checks
the download of the voice model, the time from a line to its first sound, the sample that a voice speaks
when the user selects it, and the plugin's client. It also checks that a new line cuts off the line
before it, and that the program ends when its input closes. Run it after a change to `overlays\speech\`
or `overlays\coach\speech_client.*`. Close OBS. It takes about two minutes and plays lines on Windows'
default audio device. Its first run downloads the voice model (366 MB).

The pipeline replay (`vr_mirror\e2e\bin\pipeline_replay.exe`) runs in about a second. Use it to find out why
a scenario fails, to check that a refactor changes nothing, and to see what another setting would have
shown in a stretch of a real recording (`.agents\skills\dev\reference\e2e.md`).
`vr_mirror\e2e\pipeline_replay\golden_expected.txt` holds its expected output, as GitHub builds it, and the
Pipeline output check fails on any change to it. When your change is meant to change the output, the
failed check uploads the new `golden_expected.txt`. Commit it with your change. A build with another
compiler can differ from the file in the last bits with nothing changed.

- New behaviour in the pipeline gets a scenario, or a new measure in an existing one.
- A pipeline bug gets a scenario that fails before the fix, when the fake runtime can produce the
  conditions. If it can't, extend the fake. Don't add test hooks to the mirror app.
- Never loosen a scenario's limits or remove a scenario to get a pass. Report failures with their
  numbers.

**Checking by hand.** The tests cover VR Mirror's core, the mirror app, the files the plugins and the
layer write, what the Coach Overlay shows after each corner and zone pass, what it speaks, and
`simoptix_speech.exe`. Check the rest by hand: the OBS plugins, the G-meter, LMU's telemetry, the OpenXR
layer and real hardware timing.
- Install the plugins and read OBS's log (`%APPDATA%\obs-studio\logs`) for their lines. Crash dumps go
  to `%LOCALAPPDATA%\simoptix`, and the newest 10 are kept.
- Without the game, `shared\telemetry\games\lmu\fake\lmu_fake.exe` publishes a made-up lap on LMU's
  telemetry interface for 60 s, while LMU is closed. `--race` adds a race start and finish, for race
  auto-record. `lmu_fake.exe 220 --corners` plays made-up corners and laps, for the Coach Overlay.
  They take about 205 s, so give the time.
- For visual changes, measure positions in a screenshot of the OBS preview. Judge sharpness only at
  1:1 (OBS's Preview Scaling → Canvas).
- For the OpenXR layer, build it and run its check program,
  `"vr_mirror\frame_sources\openxr\bin\check\Le Mans Ultimate.exe"`, with the headset on
  (`.agents\skills\dev\reference\openxr.md`).

Say in the pull request what you checked, with numbers, and what you couldn't check.

## The code in short

The full rules for the code are in `.agents\skills\code-practices\SKILL.md` (how the code is built)
and `.agents\skills\code-style\SKILL.md` (how it reads). The rules for the whole repo are in
`.agents\skills\dev\SKILL.md` ("Rules"). The most important rules:
- **Two independent plugins.** VR Mirror and Overlays each build, install and run alone. What both
  need is in `shared\` and compiled into each.
- **Layers, with dependencies pointing inwards.** `vr_mirror\core\` is independent of OBS, windows and
  where the frames come from. The frame sources and the hosts include it, and it includes none of them.
- **Logic apart from input and output.** Maths, filters, state machines and decisions take time and
  inputs as parameters and make no D3D, OBS, PVR, Win32 or shared-memory calls. The code that makes
  those calls stays thin.
- **Every pipeline stage can be swapped.** Each stage answers one question through a small interface.
  A new way of doing a stage is its own files, tried in the tests side by side before it becomes the
  default (`.agents\skills\dev\reference\pipeline.md`).
- **One responsibility per file.** Each header starts with a comment that says what the file is and
  what it deliberately doesn't know. Split files past about 500 lines.
- **Threads.** Comment which thread owns each member. Share only through `std::atomic` or a briefly
  held mutex. Threads catch everything, log it and stop cleanly.
- **Consistency comes first.** One thing has one name everywhere: in the code, the comments, the docs
  and what OBS shows. Parts that do the same kind of job do it the same way, with the same names. A name
  that breaks the pattern is renamed everywhere in the same change, even a setting key saved in users'
  scenes (`.agents\skills\dev\SKILL.md`, "Consistency comes first").
- **Names.**
  - A part's name is its folder's: `frame_sources\pimax\` holds `pimax_source.*` and `PimaxSource`.
  - File names and the names programs see are snake_case with `simoptix_`, and never have hyphens.
    The files that the plugins and the OpenXR layer write under `%LOCALAPPDATA%\simoptix` have no
    `simoptix_` (`trace_<date>_<time>_ticks.csv`, or `trace_<date>_<time>-2_ticks.csv` for a second
    trace in the same second). The voice model's files, in the `speech\` folder, keep the model's own
    names (`model.onnx`). The notes file beside a recording has the recording's name. The files on a
    GitHub Release of SimOptix have hyphens (`SimOptixSetup-<version>.exe`).
  - "PVR" is the name for the code that wraps Pimax's client interface. "Pimax" is the name for the
    rest: the frame source, the headset and Pimax's software.
  - What OBS shows is "SimOptix: <what>", matching the id.

  The details are in `.agents\skills\code-style\SKILL.md`, "Names".
- **Logging.** Log state changes once. Periodic stats go out at most every 10 s.
- **Style.** clang-format (`.clang-format`) lays out the C++ and HLSL, and ruff (`ruff.toml`) the
  Python. Run both on the files you changed before committing:
  `clang-format -i <files>` and `ruff format <files>`. The rules they can't apply (paragraphs, names,
  comments) are in `.agents\skills\code-style\SKILL.md`.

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
  verified: the builds, the e2e results if the code in `vr_mirror\core\` or `vr_mirror\mirror_app\`
  changed (not only its comments), and what you checked by hand. The description covers that change
  only. How the work went and details of your own PC stay out. Plans, next steps and work on other
  branches go in an issue.
- Start the description with the issues it closes and works on, one line each. Use
  `Fixes #<number>` for an issue whose "Done when" the change meets, and GitHub closes it at the merge.
  Give each issue its own line, because in `Fixes #12, #27` GitHub closes only #12. Use
  `Part of #<number>` for an issue the change works on and leaves open.
- GitHub checks each pull request, and a failing check fails it: Build (every part, with no warnings),
  Format (clang-format and ruff), Docs, Hooks (each hook on its cases), Public text and Pipeline output
  (the pipeline replay's output against `vr_mirror\e2e\pipeline_replay\golden_expected.txt`), in
  `.github\workflows\checks.yml`. A pull request that changes only Markdown files skips Build and
  Pipeline output, because no build reads them, and runs the other checks. Changelog checks the label
  and the Changelog section the way a release reads them, and the title's form and type. Description
  checks the description's public text. Both run each time the title, the description or the label
  changes (`.github\workflows\pull_request.yml`). The Changelog section ends the description, so
  nothing goes after it. GitHub's runners have no LMU, no Pimax SDK, no headset and no graphics card,
  so the e2e suite, the local files test, the auto sync test, the coach test and the speech test run only
  by hand (Test, above). Say in the pull request what you checked by hand.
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
