---
name: dev
description: Dev workflow for SimOptix. The rules for the whole repo, and the order of the work. Read all of this skill before you do work on the repo.
---

# Dev workflow for SimOptix

SimOptix is a set of sim racing tools that capture stabilized VR footage and overlays, as two OBS
plugins: VR Mirror and Overlays. The root `README.md` describes the plugins, and the games and the
headsets that they support. Each part has its own README. This skill contains the rules for the
whole repo (below) and the order of the work. Its `reference\` files contain the procedures. Its
`findings\` files contain the measurements and the methods that were tried, for each part. The
terms are in `reference\terms.md`. If you do not know a word, read that file first.

The rules apply to the whole repo. The code is in these folders:
- `src\`: the plugins, the OpenXR layer and the code that the plugins share, with their tests and
  their own tools
  - `src\vr_mirror\`: VR Mirror with race auto-record, its frame sources with the OpenXR layer, its
    core, the mirror app, e2e and the recording analysis
  - `src\overlays\`: the G-meter, the performance overlay, the Coach Overlay and the speech program
    (`src\overlays\speech\`), with their tests
  - `src\shared\`: the code that both plugins use, with the telemetry and the fake LMU, and the code
    that the tests of both plugins use (`src\shared\e2e\`)
- `setup\`: SimOptix Setup, which installs the plugins and the OpenXR layer
- `tools\`: only the tools that belong to no single part
  - `tools\build\`: the build script and the CMake code that all parts use
  - `tools\test_game\`: the test game
- `third_party\`: third-party code, which nobody edits

Put a test or a tool for one part in that part's folder. For example, the mirror app and the
recording analysis are for VR Mirror, so they are in `src\vr_mirror\`. Apart from the folders with the
code, the repo's root contains only these items:
- the skills (`.agents\`)
- the docs of the whole repo
- the version
- the settings for the build, Git, GitHub, the formatters and the AI agents

`CONTRIBUTING.md` in the repo's root is a short version of this workflow, for human contributors.
It has a short version of these items, from the files in parentheses: the prerequisites and the
build table (`reference\build.md`), the install steps (`reference\install.md`), the e2e steps (step
5), the code rules (the code-practices and code-style skills), the sign-off (step 6), the rule that
each change goes through a pull request with a type label (step 7), the checks on GitHub and
Copilot's review (`reference\github.md`), and the release steps (`reference\release.md`).

The READMEs describe SimOptix and its parts, and the docs skill specifies the contents of each
README. This skill describes how to work on the project, and the files adjacent to it contain the
details. The paths below are relative to this skill's folder, `.agents\skills\dev\`.

| File | Contents |
|---|---|
| `reference\terms.md` | The terms of this repo, general and coined, and the names that older builds used, which their findings, traces, logs and e2e results keep |
| `reference\build.md` | What you need to build, what to build and test for each changed folder, and how to run the builds |
| `reference\e2e.md` | The tests in CTest and how to write a test, how to run the e2e suite, `pipeline_replay`, the local files test, the coach test, the performance overlay test and the speech test, their options, how to add a replay of a real session, how to tune the fake, how to measure angles |
| `reference\e2e_results.md` | The numbers to compare an e2e run with |
| `reference\recording_analysis.md` | How to analyse a recording frame by frame, how to measure by hand, and how to read the traces of older builds |
| `reference\pipeline.md` | How to add an implementation of a pipeline stage |
| `reference\mirror_app.md` | The build of the mirror app, and its use in the tests |
| `reference\openxr.md` | The OpenXR layer: build, check, sign, install, the Easy Anti-Cheat test |
| `reference\install.md` | How to install the OBS plugins, also when SimOptix Setup installed them |
| `reference\overlays.md` | How an overlay sets its size, how to take a design into it, and how to correct its centring and spacing |
| `reference\github.md` | Copilot's review and how to answer it, the checks on GitHub, and the cleanup after the merge |
| `reference\release.md` | The version and the files that contain it, when to increase it, the changelog from each pull request, how to make a release, and the voice model's release |
| `reference\hooks.md` | Claude Code's hooks, which block commands that break these rules, and how to add a rule to them |
| `findings\<part>.md` | For each part, the measurements, the fixes, and the methods that were tried and then dropped: `obs_plugin`, `frame_sources`, `openxr`, `overlays`, `telemetry`, `mirror_app`, `pipeline`, `e2e`, `recording_analysis` |

The other skills in `.agents\skills\` hold the rules for each kind of work: thorough-work (how to
complete a task fully the first time), writing and docs (the docs), docs-review (the review of the
docs before a push), code-style and code-practices (the code), code-review (the review of the code
before a push, and the changes to the rules that it proposes), pull-requests and issues (GitHub),
and public-text (what stays out of all public text). `AGENTS.md` lists when to read each of them.

The skills in `.agents\skills\` are the instructions for all coding agents. `AGENTS.md`,
`CLAUDE.md` and `.github\copilot-instructions.md` only point at them, for the agents that read those
files. Change the rules here, never in those files. `.claude\settings.json` points Claude Code at the
hooks in `hooks\` adjacent to this file. The hooks block the commands that break a rule here
(`reference\hooks.md`).

## Rules

### General

- **Access the game only through its official interfaces.** Le Mans Ultimate (LMU) uses Easy
  Anti-Cheat. Do not inject code, hook functions, put DLLs in the game folder, or read the game's
  memory. Use only these official interfaces:
  - Pimax's PVR client interface
  - LMU's shared memory (`LMU_Data`)
  - the OpenVR mirror
  - Windows capture
  - the OpenXR mechanism for API layers, for one layer only: `src\vr_mirror\frame_sources\openxr\`
    - The layer is registered with the OpenXR loader, which puts it into every OpenXR program. It is
      not in the game folder.
    - It passes each call on with no change, with one exception. The layer needs the time conversion
      extension (`XR_KHR_win32_convert_performance_counter_time`). When the game creates its OpenXR
      instance without this extension, the layer adds it, if the runtime supports it.
    - It reads only what the game sends to the headset, and when the game makes its frame calls. It
      copies an eye's image only while VR Mirror reads that eye. It measures the game's frames only
      while the performance overlay reads them. For this measurement, it puts two GPU timestamps for
      each frame in the game's immediate context, on the thread that its copies use. Until a frame
      shows that the game draws in that context, it also puts in a query that counts the frame's
      primitives.
    - It never makes the game wait. The footprint rules below apply to the layer even more strictly.
    - Nothing else goes into the game process.
    - Sign each build of the layer that goes into the game with a code signing certificate that
      Windows trusts, because Easy Anti-Cheat blocks an unsigned layer. The repo contains no signing
      tools. Sign the layer with the user's own skill, which is outside the repo and whose
      description states that it signs the OpenXR layer. If you do not have this skill, tell the
      user that the layer is unsigned (`reference\openxr.md`, "Signing").
    - Test the signed layer in LMU with Easy Anti-Cheat, first outside online sessions, then in an
      online session (`reference\openxr.md`, "The Easy Anti-Cheat test").
- **Other games.** Before the support for a different game ships, read that game's terms about
  external tools.
- **Licences.** The repo's licence is GPL-2.0-or-later (`LICENSE`, `THIRD_PARTY_NOTICES.md`).
  Each item that you add must be compatible with it, with one exception. Code that is compatible only
  with version 3 of the GPL can go into a separate program, and the plugins must not link that code. An
  example is sherpa-onnx, in the speech program.
  - LMU's SDK headers stay in the game folder (`LMU_SDK`). Do not copy them or Pimax's SDK headers
    into the repo. VR Mirror uses a part of Pimax's interface. The project declares that
    part in its own file, `src\vr_mirror\frame_sources\pimax\pvr_interface.h`, which is not a copy of the
    SDK. Only that file's layout check (`src\vr_mirror\frame_sources\pimax\check\`) reads Pimax's
    installed SDK.
  - `third_party\` contains vendored code with no changes, and the licence texts of code that the build
    downloads. Do not edit the vendored code.
  - Before you add new third-party code, ask the user. List the code in `THIRD_PARTY_NOTICES.md`, and
    put its licence text adjacent to it.
  - Each of the project's source files starts with `Copyright (C) 2026 Anton Podolsky` and
    `SPDX-License-Identifier: GPL-2.0-or-later`, in its language's comment style. The full notice
    is in `README.md`, "Licence".
- **The game and the Pimax compositor come first.** Code that runs at the same time as them keeps a
  minimal footprint:
  - no busy loops
  - no allocations for each frame in hot paths
  - no GPU flushes, and no CPU stalls on the GPU (event queries with `DONOTFLUSH`)
  - no work while hidden or idle
  - normal GPU priority (the lowest priority caused black and frozen frames)
  - never make the game, Pimax or OBS's render thread wait. Use a try-lock, and skip the work
    when a different thread holds the lock.
- **Fast loops, end-to-end tests last.**
  - After each change, build each target that the change affects (step 3).
  - Run the e2e suite one time, at the end of a change to `src\vr_mirror\core\` or
    `src\vr_mirror\mirror_app\` (Tests, "The e2e suite"). Do not run it after each edit.
  - Do the checks in the headset or in OBS last. Tell the user exactly what to look at.
  - If a change is only to comments or docs, the programs do not change. Do not run the e2e suite,
    the other tests, or the checks in the headset or in OBS. Run only the formatters and the checks
    of step 6.
- **A new AI agent session for each pull request.** Sometimes a session starts with an
  investigation or a design, and then continues with the changes for a pull request. Before these
  changes, start a new session. If you cannot start a session, ask the user to start one. Give the
  new session a prompt with the goal, the user's decisions, the measurements and the files to
  change. Do this because a long session contains a large quantity of earlier work. When the context
  is full, the agent keeps only a summary of the earlier work. Thus, the agent possibly does not
  obey all the rules that it read.
- **Git instead of backups.** Make one small commit for each change (step 6). Each change goes into
  `main` through a pull request (step 7).
- **Nothing personal in public text.** Each file in the repo, each commit message and branch name,
  and all of GitHub are public and keep their history. The public-text skill lists what stays out of
  them, and describes the check to do before each commit and each post.
- **Docs move with the code, each in its place.**
  - The READMEs describe SimOptix and its parts for their readers (docs skill). They contain no
    build, test or work steps, no findings and no history. The commit messages contain the history.
  - When the behaviour, the settings or the files of a part change, update the applicable READMEs in
    the same commit. These are the root `README.md`, `src\vr_mirror\obs_plugin\README.md`,
    `src\overlays\README.md`, `src\vr_mirror\e2e\README.md`, `src\overlays\e2e\README.md` and the part's
    own README.
  - `CHANGELOG.md` is the only doc with history, and its readers are the users. A change that users
    notice adds its lines to the description of its pull request, as a README changes with the code
    (step 7). At a release, the release script writes these lines into `CHANGELOG.md`
    (`reference\release.md`).
  - The workflow and these rules are in this skill (`SKILL.md` and its `reference\` files), and the
    rules for the code in the code-practices and code-style skills. A short version for human
    contributors is in `CONTRIBUTING.md`. Change these files in the same commit as the change to the
    workflow or the rules that they describe.
  - Write all of these docs by the docs skill.
- **Record dead ends.** Write each method that was tried and dropped into the part's findings file
  (`findings\<part>.md`), with the measured reason, so that nobody tries it again. The measurements
  and the fixed bugs that are worth knowing also go there. Write them in the same commit as the
  change.
- **Measure, do not guess.** A statement about smoothness, timing, alignment or placement needs
  numbers: logs, e2e measurements, or screenshots that a script measured. State what you did not
  verify.

### Code structure

The code-practices skill has the rules for how the code is built: the two independent plugins, the
layers and the direction of their dependencies, logic apart from I/O, one responsibility for each
file, the settings, how to keep each stage of the pipeline swappable, the logging and libobs's
pitfalls. The code-style skill has the rules for the names of the parts, the files and the
programs, and for how the code and the tests look. Read both before you write, change or review code.
The code is C++17 on MSVC 2019 or newer, with no warnings at `/W3`.

### Tests

The tests and what each checks are in `src\vr_mirror\e2e\README.md` and `src\overlays\e2e\README.md`.
`reference\e2e.md` describes how to run and write them.

- **End-to-end tests, not unit tests.** The automated tests are end-to-end tests, with no
  unit-test layer. Each plugin has its tests in its own `e2e\` folder: VR Mirror's in
  `src\vr_mirror\e2e\`, the Overlays plugin's in `src\overlays\e2e\`. A new test goes in the folder of
  the plugin that it tests. `src\shared\e2e\` has the code that the tests of both plugins use, for
  example the private copy of OBS.
- **How a test looks.** The code-style skill ("Tests") has the rules for a test's name, its body and
  its files.
- **GoogleTest and CTest.** Each C++ test is a GoogleTest test. CTest runs the tests, and selects
  them by their program's label, for example `ctest --test-dir build -L local_files`. A test checks
  with GoogleTest's assertions, and has no failure counter, PASS or FAIL lines or exit code of its own.
  The hooks' tests are pytest tests (`reference\hooks.md`).
- **Skipped tests.** When the PC does not have what a test needs, the test fails. Only these tests are
  skipped instead, and their output states the reason (`reference\e2e.md`, "The tests in CTest"):
  - the OpenXR check, without an OpenXR loader, a runtime or a headset
  - the auto sync tests, without the menu cut
  - the full telemetry tests, the corner reference test and the coach test, without the fake LMU (the
    build needs LMU's headers to make the fake LMU)
  - the layout check, without Pimax's SDK
- **The e2e suite** (label `e2e`, `src\vr_mirror\e2e\bin\e2e_runner.exe`) runs the real
  `simoptix_vr_mirror.exe`, with no changes, against the fake PVR runtime, or against a fake game with
  the OpenXR layer in it. It covers the `src\vr_mirror\core\` pipeline.
  - Run it one time, at the end of a change to `src\vr_mirror\core\` or `src\vr_mirror\mirror_app\`.
  - Its 44 runs take about 11 minutes. Before the runs, close LMU, the other VR games and apps that
    use OpenXR, and the mirror app. Nobody may use the PC during the runs, so ask the user before you
    start the suite.
  - Only one OpenXR test or test that runs OBS may run on the PC at a time, across all sessions and
    worktrees, because their programs use the OpenXR layer's shared memory or OBS. A second one fails at
    once, before it starts a program.
  - For runs whose numbers you compare, also close Pimax Play. Its compositor changes the timing.
  - Compare the results with the numbers in `reference\e2e_results.md`. When the numbers change for
    a known cause, update them in that file.
- **The local files test** (label `local_files`, `src\vr_mirror\e2e\bin\local_files_e2e.exe`) checks
  the files that the plugins and the OpenXR layer write in `%LOCALAPPDATA%\simoptix`, and the lines
  that they log.
  - Run it at the end of a change to one of these items:
    - `src\shared\local_files.*`, `src\shared\trace_writer.*`, the crash dump, the frame trace's files,
      the full telemetry file, the corner reference's file or the layer's log
    - the lines that a plugin logs with Debug on or off
    - the lines that log a source's settings and the game's eye
    - the file adjacent to a recording
    - `src\shared\e2e\`
  - For such a change, add a test or an expectation.
- **The performance overlay test** (label `performance`, `src\overlays\e2e\bin\performance_e2e.exe`)
  checks the numbers that the Performance Overlay shows in OBS, with fake OpenXR games.
  - Run it at the end of a change to one of these items:
    - `src\overlays\performance\`, `src\shared\performance\` or `src\shared\text_raster.*`
    - the layer's timing (`openxr_layer_timing.*`, `openxr_frame_timing.*`, `openxr_scene_check.*` and
      `openxr_session_device.*`)
    - the code that the test uses: `src\overlays\e2e\`, `src\shared\e2e\` and
      `src\vr_mirror\e2e\fake_openxr\`
  - For such a change, add a test or an expectation.
- **The auto sync test** (label `auto_sync`, `src\vr_mirror\e2e\bin\auto_sync_e2e.exe`) checks the
  value that auto sync settles at, on a clip of a real recording of LMU's menus.
  - Run it at the end of a change to `src\vr_mirror\obs_plugin\auto_sync\`, to the fakes that it uses,
    or to `src\shared\e2e\`.
  - The speakers play its sound, no other sound may play, and nobody may use the PC, so ask the user
    before you start it.
- **The coach test** (label `coach_obs`, `src\overlays\e2e\bin\coach_e2e.exe`) runs the Coach Overlay,
  with Debug on and a voice selected, in a private copy of OBS. The fake LMU plays the corner scripts
  (`src\shared\telemetry\games\lmu\fake\corner_scripts.*`): one made-up corner for each verdict, and
  corners that test the rules of the corner analysis. Then it plays 3 laps for the corner reference. The
  test checks each corner's "Coach Overlay: corner" line against the table `kExpected` in
  `src\overlays\e2e\coach_e2e\coach_expect.cpp`. It also checks the zone passes, the voice line and the
  corner reference's file.
  - The label also has the voice sample test, which needs no fake LMU. It checks when the overlay speaks
    the voice sample.
  - Run the coach test, the voice sample test and the coach scripts test (label `coach_scripts`) at the
    end of a change to the corner analysis, the lap distance or the corner reference
    (`src\shared\telemetry\analyses\`, `src\shared\telemetry\reference_file.*`), to the Coach
    Overlay, or to the fake LMU. At the end of a change to `src\shared\e2e\`, run the coach test and
    the voice sample test.
  - The coach scripts test runs without OBS or the fake LMU, in less than a second. It makes the coach
    test's checks, except the checks of the corner reference's file and of the speech program. It also
    checks cases that the coach test does not cover.
  - A new verdict, or a new rule of the corner analysis, gets a corner script and a row in
    `kExpected`. While you write the script, run the coach scripts test.
  - After a change to the words of the voice lines or to the Coach Overlay's lexicons
    (`src\overlays\speech\coach_lexicon_*.txt`), run the voice words test, which also has the label
    `coach_scripts`. It checks that the voice model's lexicons have each word that a voice line can have.
  - The coach test, the voice sample test and the voice words test need the voice model. The speech test
    downloads it, so run the speech test first.
  - During the coach test and the voice sample test, the speakers play one voice line and 6 voice
    samples.
- **The speech test** (label `speech`, `src\overlays\e2e\bin\speech_e2e.exe`) runs the speech program
  (`src\overlays\speech\`) without OBS. It checks the download of the voice model, the time to the first
  sound, the voice sample and the plugin's client (`src\overlays\coach\speech_client.*`). It also checks
  that a new line cuts off the line before it, and that the program ends when its input closes.
  - Run it at the end of a change to the speech program, to the client, or to the files in `src\shared\`
    that they or the test use (`reference\build.md`).
  - Close OBS before you run it. The speakers play its lines for about 2 minutes.
- **What gets a scenario:**
  - New behaviour in the pipeline gets a scenario, or a new measurement in a scenario that exists.
  - A pipeline bug gets a scenario that reproduces it before the fix, if the fake runtime can make
    its conditions. If it cannot, extend the fake: fake the boundary. Do not add test hooks to the
    mirror app.
- **What e2e does not cover:** real hardware timing, and most of the OBS plugins: their sources, the
  G-meter, what the Coach Overlay draws, and LMU's telemetry. Of the plugins, the tests cover only the
  files that they write, auto sync, the Performance Overlay's numbers, and the Coach Overlay's log
  lines, voice line, voice sample and speech program. To check what e2e does not cover, build, install,
  read the logs and measure. Then tell the user exactly what to look at.
- **Visual output** (overlays, labels, layout): check it as step 5 describes ("Visual changes").
- **Copies that change together.**
  - `src\vr_mirror\recording_analysis\replica.py` is a Python copy of the slot check's helpers
    (`src\vr_mirror\core\pipeline\2_drawn_pose\slot_check_drawn_pose_lag.cpp`). Change both at the same
    time.
  - The G-meter's live parts in `src\overlays\gmeter\meter_chrono.cpp`, `meter_oled.cpp` and
    `meter_dot.cpp`, and the tables in `src\overlays\gmeter\design\README.md`, contain the same numbers.
    Change both at the same time.
- **Thresholds.** Before you make a scenario's limits less strict to get a pass, ask the user. Also
  ask the user before you remove a scenario to get a pass. Report each failure with its numbers.
- **The pipeline's expected output.** `src\vr_mirror\e2e\pipeline_replay\golden_expected.txt` contains
  the SHA-256 of each run's output from `pipeline_replay --golden`, from the build on GitHub's
  runners. The Pipeline output test (label `pipeline_output`) fails on each run whose output
  differs from this file. The Pipeline output check on GitHub runs it, so each change in the
  pipeline's output shows as a failed check.
  - A different compiler rounds some values differently in the last bits. So compare a local build
    with the build before it, as the refactor guard does, not with this file (`reference\e2e.md`,
    "Every output: `--golden` and the refactor guard").
  - When the output is meant to change, take the `golden_expected.txt` that the failed Pipeline
    output check uploads. Commit it in the same pull request. The commit message and the pull request
    list the runs that changed, and state the reason.
  - When GitHub's compiler changes, the Pipeline output check fails with no change in the code.
    Commit the new file in a separate commit, and state the reason in its message.
  - When the output is not meant to change, do not change the file.

## Correct, never easiest

- Always choose the correct solution: the solution that does what the user asked, as the repo's
  rules and design require. The work, the time or the code that it needs is never a reason to choose
  a different solution.
- Never recommend, offer or choose an option because it is the easiest, the fastest, the smallest or
  the least work. Effort is not a criterion. If the correct solution is a large quantity of work,
  tell the user and do the work.
- When you compare options, judge them only on correctness, the user's request, the rules above and
  the measured results. Do not recommend an option that is easier but worse.

## Consistency comes first

In naming and structure, consistency is more important than all other concerns. These concerns
include a smaller change, a name that is already merged, and the settings that users saved with an
older name.
- **One item has one name, everywhere.** The code, its comments, the READMEs, the skills, the text
  that OBS shows, the design system and the pull request use the same word. For example, Chrono and
  OLED are themes in all of them. The setting is Theme (key `theme`), and the code that draws one of
  them is also a theme (`MeterTheme`, `PerformanceTheme`). Do not use a second word for the same
  item, for example "look" in addition to "theme".
- **One concept, one method.** Parts that do the same type of job do it with the same method and the
  same names. For example, all the overlays select their theme with the same setting, the same
  choices and the same names in the code.
- **A new name follows the names that exist.** When a name that exists breaks the pattern, do not
  copy it. Rename it everywhere, in the same change.
- **A rename is complete.** Search the whole repo for the old word and each of its forms. The forms
  are in types, files, members, comments, docs and the build lists. Do not leave one, except where
  the word has a different meaning.
- **Words:**
  - "Frame" is a game frame and its record. "Image" is the image in it, in the docs and in the code
    (`image_room\`, `ImageNeeds`, `FrameSource::CopyImage`, `FakeGameImage`). "View" is what VR
    Mirror shows, and "video" is what OBS outputs. New text and new code do not use the word
    "picture", except for the event name that the code-style skill keeps ("Names") and the older
    names in `reference\terms.md` ("Older names").
  - "Drawn pose" is the head pose that a frame was drawn with: the stage (`2_drawn_pose\`,
    `DrawnPose`), the setting `drawn_pose`, and the trace's `drawn_pose` column.
  - "Look-ahead" is the smoothing that runs half a second behind the game. It is choice 2 of
    the Stabilization Method setting, `SmoothingKind::kLookahead`, `LookaheadSmoothing`, and the e2e
    runs `<name>_lookahead`.
  - "Pipeline replay" is the tool that runs the pipeline offline (`src\vr_mirror\e2e\pipeline_replay\`,
    `pipeline_replay.exe`).
  - The OBS settings are Stabilization Method (`stabilization_method`) and Stabilization Strength
    (`stabilization_strength`). Stabilization Strength is a level from 0 to 10, and
    `src\vr_mirror\obs_plugin\source_settings.cpp` converts it to the core's strength: level 0 to 0,
    which smooths nothing, and the levels from 1 to 10 to the range from 0.25 to 2. The core's own
    settings, `pipeline_replay --strength` and the mirror app's ini file use the core's strength,
    not the level. In the core's settings and the ini file, the keys are `smoothing` (the method)
    and `smoothing_strength`.
  - "Mirror" in a name ("VR Mirror", "Pimax Mirror", `MirrorView`, `src\vr_mirror\`) is the project's
    plugin and its sources. "The mirror" or "client mirror" in a sentence is only Pimax's client
    mirror (`PvrMirror`). A sentence about the plugin uses "VR Mirror".
  - Older builds used other names for some of these items. The findings, traces, logs and e2e
    results from those builds keep the old names (`reference\terms.md`, "Older names").

## 0. Work in a git worktree

- Other sessions use the main folder, sometimes on a different branch. Never switch its branch. Do
  not leave uncommitted changes there.
- **Start from GitHub's `main`, before all other work.** First, run `git fetch origin`. The local
  `main` can be behind GitHub's `main`. A branch made from it then conflicts with the changes that
  were merged after it.
- Make a worktree from GitHub's `main` in `.claude\worktrees\`
  (`git worktree add -b <name> .claude/worktrees/<name> origin/main`). Work, build and test in it.
  Its build output stays in it. Claude Code makes its own worktrees in that folder, and `.gitignore`
  excludes the folder.
- Before each push, run `git fetch origin` again. If GitHub's `main` moved, merge it into the branch
  (`git merge origin/main`). Thus the pull request has no conflicts.
- When the work is done, bring `main` up to it as step 7 describes. Install the OBS plugins from the
  worktree with the finished code (step 4). After the merge, remove the worktree and its branch
  (step 7, "After the merge").

## 1. Before editing

- Read the part's README, its findings file (`findings\<part>.md`) and the header comment of each
  file that you change. The findings file contains the measurements, and the dead ends that you must
  not try again.
- Decide where the change goes (code-practices skill, "Code structure"):
  - Logic goes in its own module, and gets the time and the inputs as parameters.
  - Adapters (OBS, D3D, PVR, shared memory, GDI+) stay thin.
- When your change adds a function to a file that mixes responsibilities or has more than about 500
  lines, first split out the part that the function belongs to, in a separate commit
  (code-practices skill, "One responsibility per file").
- If the change affects a stage of the pipeline, check it against the code-practices skill's "Keep
  every stage swappable".

## 2. Edit

- Edit code with your agent's file-editing tools, not with shell commands.
- **Do not write files with PowerShell's `Set-Content`, `Out-File` or `Get-Content -Raw`.** Windows
  PowerShell 5.1 adds a byte-order mark, and changes non-ASCII text (an en dash becomes `â€“`).
- **Quote a heredoc's end marker, and write the paths in code with forward slashes.** This
  applies to each script or text that the shell runs, a two-line check or a commit message.
  - Bash changes two backslashes into one in a heredoc whose end marker has no quotes (`<<EOF`). When
    the marker has quotes (`<<'EOF'`), bash passes the text with no change.
  - Python reads a backslash in a string as an escape: in front of `auto_sync`, it makes a control
    character. Windows and Python accept forward slashes (`src/vr_mirror/obs_plugin`).
  - Do not pass code that contains a backslash with `python -c`. Bash changes the backslashes in
    double quotes. Windows PowerShell 5.1 splits a quoted argument that contains double quotes. Pass
    the code in a heredoc with a quoted end marker (`python - <<'EOF'`).
  - Put code that needs backslashes in a script file, and write the file with a file-editing tool.
- In Claude Code, a hook blocks the commands that break these rules (`reference\hooks.md`).
- The files in the working copy have LF line endings. `.gitattributes` checks out each text file
  with LF, also on Windows. Keep the LF line endings.

## 3. Build (each change)

`reference\build.md` has what you need to build, the table of what to build and test for each
changed folder, and how to run the builds.

- After each change, build each target that the change affects, by the table in
  `reference\build.md`.
- A build must end with no new warnings.
- `tools\build\build.ps1` builds all parts with CMake and Ninja, or only the targets that you give
  it. The build stops on each warning of the compiler, the linker or the resource compiler. It
  builds the layer and setup without a signature, so sign after the build, never before.
- Before you commit code, run the formatters on the files that the change affects, as the
  code-style skill describes ("The formatters").
- `version.txt` in the repo's root contains SimOptix's version, one number for all parts. The
  version identifies a build for persons, and decides nothing at run time (`reference\release.md`).

## 4. Install the OBS plugins

Install both plugins from one build with `cmake --install build`. The two plugins share one
telemetry reader only when both have the same version of its shared block. Otherwise each plugin
reads the game on its own (`src\shared\telemetry\telemetry_area.h`). Build both first, and touch OBS
only when both builds pass. If OBS runs, close it as its close button does, never by force, and do
not ask the user to close it. Start it again afterwards, and read its new log for the plugins'
errors. `reference\install.md` has the steps, and what to do when SimOptix Setup installed the
plugins.

## 4a. Take a design into the plugin

The overlays' designs are in `src\overlays\gmeter\design\`, `src\overlays\performance\design\` and
`src\overlays\coach\design\`. Change the design folder first, then the plugin. `reference\overlays.md`
has the steps: how to render the static layers, how the plugin embeds them, and how to keep the live
parts' constants and the design README the same.

## 5. Verify

- **Behaviour in `src\vr_mirror\core\` or `src\vr_mirror\mirror_app\`:** run the e2e suite one time, at
  the end (Tests, "The e2e suite"). `reference\e2e.md` describes how to run it, its options and
  `pipeline_replay`.
- **Visual changes (overlays, layout):**
  - Take a screenshot of the OBS preview with .NET `Graphics.CopyFromScreen`.
  - Crop it, and measure the positions and the gaps with a script, so that you know where the items
    really are.
  - The preview is scaled down, so judge sharpness only at 1:1. The user can set **Preview Scaling →
    Canvas**, or you can check a recording.
  - Correct the centring and the spacing until they look correct to the user at 1:1, not until they
    measure correct (`reference\overlays.md`, "Centring and spacing are optical").
- **Smoothness and timing:** use the plugin's 10 s stats, or an analysis of a recording frame by
  frame with `src\vr_mirror\recording_analysis\analyse_recording.py`. Use the scripts in
  `src\vr_mirror\recording_analysis\` and extend them. Do not copy scripts from an earlier investigation.
  `reference\recording_analysis.md` describes how to run them, how to measure by hand, and how to see
  what a different setting would show.
- **The data folder.** The data and the scripts of analyses (frame traces, clips, scripts that align a
  video with a trace) stay outside the repo, in the data folder. This is the folder that
  `SIMOPTIX_DATA` is set to, where `analyse_recording.py` writes by default. If `SIMOPTIX_DATA` is not
  set, it writes adjacent to the recording. The data folder has one folder for each investigation,
  with a README. Other files of the repo use the name "the data folder" for it.
- Report numbers, and state what you did not check (headset, live telemetry, a real recording).

## 5a. Replay tests from real sessions

A replay (`src\vr_mirror\e2e\replay\*.csv`, scenario `replay_<name>`) plays a real session back through
the fake runtime. Make a replay each time that a problem shows in a real recording. Make the replay,
see it fail on the current build for the correct reason, and then fix the problem. If the fake cannot
make the failure, extend the fake, and do not add hooks to the mirror app. The video decides each
frame's lag, never the trace's own slots. The replay is public, and its sources stay in the data
folder. `reference\e2e.md`, "Adding a replay of a real session", has the steps, the file format and
the scripts that do them.

## 5b. Check the overlays and race auto-record without the game

`src\shared\telemetry\games\lmu\fake\lmu_fake.exe` publishes data on LMU's telemetry interface, only
while LMU is closed. Thus, the plugins read it exactly as they read LMU (through the shared reader,
`src\shared\telemetry\`).

- **The demo lap:** `lmu_fake.exe` plays the 12 s demo lap for 60 s. This checks the real telemetry path
  of the G-meter and the Coach Overlay. To only watch the meter, use **Start demo** in its properties.
- **A race:** `lmu_fake.exe --race` also plays a race's start and finish, for VR Mirror's
  race auto-record. Select **Record races automatically** in the Pimax source, and read the
  "LMU race auto-record:" lines in OBS's log.
- **LMU's menus:** `lmu_fake.exe --menus` publishes one update and then nothing. The telemetry reader
  disconnects after 5 s and connects again, as it does while LMU shows its menus. Use it to check that the
  full telemetry starts no file in the menus.
- **The corner scripts:** `lmu_fake.exe 220 --corners` plays the corner scripts for the Coach Overlay,
  and then 3 laps for the corner reference. They take about 205 s, so the command sets the run time to
  220 s. With the default of 60 s, the fake LMU stops after the 8th script. With the overlay's Debug on,
  read the "Coach Overlay: corner" and "Coach Overlay: zone" lines in OBS's log. When a voice is also
  selected, the log has the "Coach Overlay: voice" and "Coach Overlay: speech" lines too. To hear a
  voice line, use the fake LMU: the Coach Overlay's demo lap has no zone passes, so it speaks no voice
  line.
- **The voices:** to hear how a voice sounds, select it in the Coach Overlay's properties. The overlay
  then speaks the voice sample with that voice, without the fake LMU.

## 5c. Add a game to the telemetry

Add a folder in `src\shared\telemetry\games\` with code that implements `GameAdapter`
(`game_adapter.h`). Add one entry in `game_registry.cpp` (and its include), and add its source file
to `src\shared\telemetry\CMakeLists.txt`. Nothing else changes. When the game's SDK cannot be shipped,
the build compiles the game's code only when it finds the SDK, and then defines `HAVE_<GAME>`.
Before its support ships, read the game's terms about external tools (Rules, "Other games").

## 5d. The OpenXR layer

Build the layer, run its check program, sign it, install it and test it with Easy Anti-Cheat, as
`reference\openxr.md` describes. A new build of the DLL is unsigned, so sign the layer again after
each change, before it goes into the game. Install it with `install.ps1`, because `install.bat`
first builds the layer, and a layer that the build links again is unsigned. Record what each start
of the game showed in `findings\openxr.md`.

## 5e. Add a kind of computed data

1. Add a bit for the kind in `src\shared\telemetry\telemetry_data.h`, and increase `kTelemetryDataKinds`.
   Add the bit to `kTelemetryComputed`, and add a field for the kind's values to `CarData`.
2. If the analysis reads a field that the telemetry model does not have, add the field to the model
   (`src\shared\telemetry\README.md`, "The telemetry model").
3. Add the kind's analysis in `src\shared\telemetry\analyses\`: a class that gets the car's samples one
   at a time, in sequence, and returns the values. It contains only logic (code-practices skill). It
   is plain data that starts as all zeros, because the shared block holds it. Add its `.cpp` file to
   `src\shared\telemetry\CMakeLists.txt` and, for the coach scripts test, to
   `src\overlays\e2e\CMakeLists.txt`.
4. In `CarAnalyses` (`car_analyses.*`), add a member for the analysis. In `Step`, when `needs`
   contains the kind's bit, run the analysis and add the bit to `data.computed`.
5. Increase `TelemetryArea::kVersion` (`telemetry_area.h`), because the shared block changes.
6. In each user of the telemetry that reads the kind, add the kind's bit to the `needs` argument that
   the user passes to `Telemetry::Acquire` and `Telemetry::Release`. Read the values from `CarData`
   only when `CarData::computed` contains the bit.
7. Add a row for the kind to the table in `src\shared\telemetry\README.md`, "The data that each user
   reads".

## 6. Commit

- Commit each finished change separately. Do not wait until the user tells you to commit.
- Write the message by the pull-requests skill ("Commit messages"). An AI agent ends the message
  with the attribution line from its own instructions, if they have one. Before you push a branch,
  check that its messages follow the pull-requests skill.
- Each contributor and each AI agent commits with `git commit -s`. The `Signed-off-by:` line
  certifies the Developer Certificate of Origin (`CONTRIBUTING.md`, "Sign-off"). An amend or a
  rebase keeps the line. To add the line to the last commit, run `git commit --amend -s`. To add it
  to all commits of the branch, run `git rebase --signoff main`.
- Stage only the files that the change affects, by their paths. Never stage or commit build output,
  captures, local `.ini` files, or binaries that the build can make. For example, the build makes
  OBS's import library from `src\shared\obs_lib\obs.def`.
- In the same commit, update the docs and the findings file (Rules, "Docs move with the code" and
  "Record dead ends").
- The commit subjects are for developers. A change that users notice puts its text for users in its
  pull request's Changelog section (pull-requests skill). Never put this text in `CHANGELOG.md`,
  which changes only at a release.
- Before you commit docs, do the docs skill's check ("The check before you commit a doc"). It starts
  with `python -I .agents\skills\docs\check_docs.py`.
- Before each commit, check the staged changes for personal information and the other items of the
  public-text skill. Read the lines that the script lists:

  ```
  python -I .agents\skills\public-text\check_public_text.py --staged
  ```

## 7. Bring `main` up

`reference\github.md` has the procedures for Copilot's review, the checks on GitHub and the cleanup
after the merge.

- **Each change goes through a pull request on GitHub.** Push the worktree's branch, and open a pull
  request against `main`. It is merged on GitHub after its checks pass. Never push to `main`
  directly.
  Write the pull request by the pull-requests skill: its title, its description, its type label, and
  the issues that it closes or works on.
- **The code review, before each push.** Before you push changes to code, two separate AI agents
  review them, one against the rules and one for correctness
  (`.agents\skills\code-review\SKILL.md`). One review covers all the changes to code since the last
  push, so do not start one for each commit. Start it before you merge GitHub's `main` into the
  branch (step 0), so that the agents review only the branch's changes. Start it also before the docs
  review, so that the docs review covers the accepted changes to the rules. Answer the findings in
  order of rank (code-review skill), and show the user the findings and your answers. The user
  accepts or rejects each proposed change to the rules. A push that only answers Copilot's review,
  and a push of the AI agent after Auto-fix starts it again, need no code review.
- **The docs review, before each push.** Before you push changes to docs, two separate AI agents
  review all the changes to docs since the last push, one for the facts and one for the language
  (`.agents\skills\docs-review\SKILL.md`). They also review the Changelog section of a pull request
  before you post that section. Do not start a review for each commit. Answer the findings in order
  of rank (docs-review skill), and show the user the findings and your answers.
- **Answer Copilot's review.** GitHub Copilot reviews each pull request that is not a draft. Do not
  wait for Auto-fix. After you open the pull request, and after each push, look for the review of
  the head commit every minute, for a maximum of 20 minutes. Answer each comment: correct the
  problem, or write the reason. Decide each comment by the rules of the repo (`reference\github.md`,
  "Copilot's review").
- **A pull request is merged only when all checks pass.** The checks on GitHub build all parts and
  check the format, the docs, the hooks, the public text, the pipeline's output, the changelog lines
  with the label and the title, and the description (`reference\github.md`, "The checks on GitHub").
  GitHub's runners have no LMU, no Pimax SDK, no headset and no graphics card, and the checks never
  sign. Do these items by hand, as steps 3 to 5 describe:
  - the builds with LMU's headers, the fake LMU and the PVR layout check
  - the signature
  - the e2e suite, the local files test, the performance overlay test, the auto sync test, the coach
    test, the coach scripts test and the speech test
  - the checks in OBS and in the headset
- **After the merge, the AI agent that opened the pull request cleans up.** It removes the worktree
  and the branch, prunes the remote-tracking branch, and updates the local `main`
  (`reference\github.md`, "After the merge"). It starts the cleanup when the user says that the
  pull request is merged, when the user tells it to merge the pull request, or when it sees `MERGED`
  during the wait for Copilot's review or at the start of a later turn. It merges a pull request
  only when the user tells it to, and only when all checks pass.
