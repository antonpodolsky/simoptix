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

The rules apply to the whole repo:
- `vr_mirror\`: VR Mirror with race auto-record, its frame sources, its core, the mirror app, e2e and
  the recording analysis
- `overlays\`: the G-meter and the performance overlay
- `shared\`: the code that both plugins use, with the telemetry and the fake LMU

`CONTRIBUTING.md` in the repo's root is a short version of this workflow, for human
contributors. It contains the prerequisites, the build table (step 3), the e2e steps (step 5) and
the code rules. It also contains the sign-off (step 6), the pull-request rule with its label (step 7)
and the release steps (`reference\release.md`). When one of these items changes here, change it in
`CONTRIBUTING.md` in the same commit.

The READMEs describe SimOptix and its parts, and the docs skill specifies the contents of each
README. This skill describes how to work on the project, and the files adjacent to it contain the
details. The paths below are relative to this skill's folder, `.agents\skills\dev\`.

| File | Contents |
|---|---|
| `reference\terms.md` | The terms of this repo, general and coined |
| `reference\e2e.md` | How to run the e2e suite and `pipeline_replay`, their options, how to add a replay of a real session, how to tune the fake, how to measure angles |
| `reference\e2e_results.md` | The numbers to compare an e2e run with |
| `reference\recording_analysis.md` | How to analyse a recording frame by frame, how to measure by hand, and how to read the traces of older builds |
| `reference\pipeline.md` | How to add an implementation of a pipeline stage |
| `reference\mirror_app.md` | The build of the mirror app, and its use in the tests |
| `reference\openxr.md` | The OpenXR layer: build, check, sign, install, the Easy Anti-Cheat test |
| `reference\install.md` | How to install the OBS plugins, also over plugins that SimOptix Setup installed |
| `reference\overlays.md` | How to take a design into an overlay, and how to correct its centring and spacing |
| `reference\github.md` | Copilot's review and how to answer it, the checks on GitHub, and the cleanup after the merge |
| `reference\release.md` | The version and the files that contain it, when to increase it, the changelog from each pull request, and how to make a release |
| `reference\hooks.md` | Claude Code's hooks, which block commands that break these rules, and how to add a rule to them |
| `findings\<part>.md` | For each part, the measurements, the fixes, and the methods that were tried and then dropped: `obs_plugin`, `frame_sources`, `openxr`, `overlays`, `telemetry`, `mirror_app`, `pipeline`, `e2e`, `recording_analysis` |

Read `.agents\skills\thorough-work\SKILL.md` when a task starts, after each correction from the user,
and before you show the user a result. It explains how to complete a task fully the first time.

Read `.agents\skills\writing\SKILL.md` before you write or change a doc.

The rules for docs are in `.agents\skills\docs\SKILL.md`. Read that skill when you write or change a
README, `CONTRIBUTING.md` or a file in `.agents\skills\`. Before you push a change to a doc, two
separate AI agents review it, as `.agents\skills\docs-review\SKILL.md` describes.

The rules for code are in `.agents\skills\code-style\SKILL.md` (how the code looks) and
`.agents\skills\code-practices\SKILL.md` (how to write the code). Read both when you write, change or
review code (C++, HLSL, scripts, Python).

The rules for GitHub are in `.agents\skills\pull-requests\SKILL.md` (pull requests and commit
messages) and `.agents\skills\issues\SKILL.md` (issues and the comments on issues). Read the
applicable skill before you write a commit message, a pull request, an issue or a comment on an
issue.

The information that stays out of all public text is in `.agents\skills\public-text\SKILL.md`. The
whole repo, the commit messages, the branch names and all of GitHub are public. Read that skill
before you write a text that you commit, push or post.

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
  - the OpenXR mechanism for API layers, for one layer only: `vr_mirror\frame_sources\openxr\`
    - The layer is registered with the OpenXR loader, and it starts only in LMU. It is not in the
      game folder.
    - It passes each call on with no change, with one exception. The layer needs the time conversion
      extension (`XR_KHR_win32_convert_performance_counter_time`). When the game creates its OpenXR
      instance without this extension, the layer adds it, if the runtime supports it.
    - It reads only what the game sends to the headset, and when the game makes its frame calls. It
      copies an eye's image only while VR Mirror reads that eye. It measures the game's frames only
      while the performance overlay reads them. For this measurement, it puts two GPU timestamps for
      each frame in the game's immediate context, on the thread that its copies use.
    - It never makes the game wait. The footprint rules below apply to the layer even more strictly.
    - Nothing else goes into the game process.
    - Sign each build of the layer that goes into the game with a code signing certificate that Windows
      trusts, because Easy Anti-Cheat blocks an unsigned layer. The repo contains no signing tools.
      The user signs the layer with a personal skill outside the repo, whose description states that
      it signs the OpenXR layer. If you do not have this skill, state that the layer is unsigned
      (`reference\openxr.md`, "Signing").
    - Test the signed layer in LMU with Easy Anti-Cheat, first outside online sessions, then in an
      online session (`reference\openxr.md`, "The Easy Anti-Cheat test").
- **Other games.** Before the support for a different game ships, read that game's terms about
  external tools.
- **Licences.** The repo's licence is GPL-2.0-or-later (`LICENSE`, `THIRD_PARTY_NOTICES.md`).
  Each item that you add must be compatible with it.
  - LMU's SDK headers stay in the game folder (`LMU_SDK`). Do not copy them or Pimax's SDK headers
    into the repo. VR Mirror uses a part of Pimax's interface. The project declares that
    part in its own file, `vr_mirror\frame_sources\pimax\pvr_interface.h`, which is not a copy of the
    SDK. Only that file's layout check (`vr_mirror\frame_sources\pimax\check\`) reads Pimax's
    installed SDK.
  - `third_party\` contains vendored code with no changes. Do not edit it.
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
  - Run the e2e suite one time, at the end of a change to `vr_mirror\core\` or
    `vr_mirror\mirror_app\` (Tests, "End-to-end"). Do not run it after each edit.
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
  and all of GitHub are public and keep their history. They contain no recording names, dates, clock
  times, tracks, cars, local paths or information about a contributor's PC. They also contain no
  history of the work. Check before each commit and each post (public-text skill).
- **Docs move with the code, each in its place.**
  - The READMEs describe SimOptix and its parts for their readers (docs skill). They contain no
    build, test or work steps, no findings and no history. The commit messages contain the history.
  - When the behaviour, the settings or the files of a part change, update the applicable READMEs in
    the same commit. These are the root `README.md`, `vr_mirror\obs_plugin\README.md`,
    `overlays\README.md`, `vr_mirror\e2e\README.md` and the part's own README.
  - `CHANGELOG.md` is the only doc with history, and its readers are the users. A change that users
    notice adds its lines to the description of its pull request, as a README changes with the code
    (step 7). At a release, the release script writes these lines into `CHANGELOG.md`
    (`reference\release.md`).
  - The workflow and these rules are in this skill (`SKILL.md` and its `reference\` files). A short
    version for human contributors is in `CONTRIBUTING.md`. Change these files in the same commit as
    the change to the workflow that they describe.
  - Write all of these docs by the docs skill.
- **Record dead ends.** Write each method that was tried and dropped into the part's findings file
  (`findings\<part>.md`), with the measured reason, so that nobody tries it again. The measurements
  and the fixed bugs that are worth knowing also go there. Write them in the same commit as the
  change.
- **Measure, do not guess.** A statement about smoothness, timing, alignment or placement needs
  numbers: logs, e2e measurements, or screenshots that a script measured. State what you did not
  verify.

### Code structure

- **Two independent plugins.** VR Mirror (`vr_mirror\`) and Overlays (`overlays\`) each build,
  install and run alone.
  - Neither plugin includes the other's code. Neither loads or calls the other at run time.
  - The code that both need is in `shared\`, and each plugin compiles it in. This code is the
    logging, the CPU counters, the crash dump, the list of libobs functions and the game's telemetry.
  - At run time, the plugins share data only through two named memory blocks in the OBS process.
    The first plugin creates each block, and the other plugin opens the same block. One block
    contains the output delay (`shared\shared_memory.h`, `shared\program_delay.h`). The other
    contains the game's telemetry (`shared\telemetry\telemetry_area.h`), which one reader reads for
    both plugins.
- **Layers, with dependencies that point inwards:**
  - `vr_mirror\core\` contains the logic that all VR Mirror hosts share. It does not know about OBS,
    windows, swap chains, the UI or where the frames come from. In core, the dependencies also point
    inwards:
    - `vr_mirror\core\common\` contains plain data and logic that all parts share. It includes only
      `common\`.
    - `vr_mirror\core\pipeline\` is the frame pipeline.
    - `vr_mirror\core\adapters\` is thin input and output glue (D3D, Windows). It can include the
      pipeline's interfaces. The pipeline never includes it.
  - The frame sources (`vr_mirror\frame_sources\`) supply the game's frames and head poses. They are
    thin input and output glue, as core's adapters are. They can include core, and core never
    includes them. Each frame source is included from the repo root
    (`#include "vr_mirror/frame_sources/pimax/pimax_source.h"`), and lists its own `.cpp` files
    (`pimax\pimax.rsp`). The OpenXR layer is a separate DLL in the game, and it includes no code of
    core.
  - In `vr_mirror\core\`:
    - Includes are relative to core's root, with the `/I..\core` that each build has:
      `#include "common/rot.h"` and `#include "pipeline/4_smoothing/smoothing.h"`. `shared\` is
      included from the repo root, which each build adds as `/I..\..`: `#include "shared/log.h"`.
    - A stage folder contains only its stage:
      - `<stage>.h`: the interface and the types that are specific to this stage
      - one `<implementation>.h/.cpp` pair for each implementation, with a name that describes what it
        does
      - a README

      An implementation's private helpers have names that start with the implementation's name
      (`slot_check_drawn_pose_lag.*`).
    - Each concept has one name in its folder, file, class and configuration: `4_smoothing\`,
      `smoothing.h`, `Smoothing`, `PipelineConfig::smoothing`, `SmoothingKind`, and
      `lookahead_smoothing.h`, `LookaheadSmoothing`.
    - No stage includes a different stage or an implementation. Stateless helpers adjacent to the
      stages are permitted (the smoothings call `image_room\image_room.h`). Only the glue
      (`pipeline.*`) and the builder (`pipeline_builder.*`) know about more than one stage. Only the
      builder knows about the implementations.
    - The `.cpp` files' basenames are unique across core, the frame sources and each host.
      The cause is that each build writes its object files into one flat `obj\` folder (`/Fo:obj\`).
    - **The build lists.** The three build scripts (`vr_mirror\obs_plugin\build.bat`,
      `vr_mirror\mirror_app\build.bat`, `vr_mirror\e2e\build.bat`) each run in a folder adjacent to
      core. Thus the response files' paths (`..\core\...` and `..\..\shared\log.cpp`) are correct
      for all three. Add a new `.cpp` file to the applicable `vr_mirror\core\build\*.rsp`.
      `pipeline.rsp` contains only pure logic. Thus `pipeline_replay` can link it without the PVR or
      D3D libraries.
  - The hosts (`vr_mirror\obs_plugin\`, `vr_mirror\mirror_app\`) are thin glue. They supply the D3D
    device, the render target, the settings storage, the UI, and the time to draw.
  - Telemetry (`shared\telemetry\`): game adapters (`shared\telemetry\games\`) send data to one
    reader in each OBS process. The reader sends data to:
    - the overlays (`overlays\gmeter\`, with `overlays\obs_plugin\` as their OBS module)
    - race auto-record (`vr_mirror\obs_plugin\race_auto_record\`)
    - the lap recorder for the demo (`vr_mirror\obs_plugin\lap_recorder\`)
  - These are standalone programs: `vr_mirror\e2e\`, `vr_mirror\recording_analysis\`, the fake LMU,
    the OpenXR layer's check program, the test game (`game\`) and SimOptix Setup (`setup\`). The
    test game includes only the layer's OpenXR declarations for Direct3D 11 (`openxr_d3d11.h`).
    Setup contains the plugins' and the layer's built DLLs, and includes none of their code.
  - The hosts include `vr_mirror\core\`, and core includes no host. A host includes no other host,
    and no includes are cyclic.
- **Logic apart from I/O.**
  - Logic is maths, filters, state machines, layout, formatting and decisions. It makes no D3D, OBS,
    PVR, Win32 or shared-memory calls. Time and inputs come in as parameters (no
    `QueryPerformanceCounter` in the logic). Thus the logic is deterministic and reusable, and
    `vr_mirror\e2e\` can drive it directly, most of all `pipeline_replay`.
  - Adapters are thin and make no decisions. Examples are the PVR session, the reader of LMU's
    shared memory, OBS callbacks, D3D drawing and GDI+ text.
  - For example, the G-meter's smoothing, its highest values and its session detection are logic.
    The reader thread and the OBS source are adapters.
- **One responsibility per file.**
  - A header's first comment describes what the file is, and what it does not know about, by design
    (code-style skill, "Comments").
  - Split a file when it mixes responsibilities, or when it becomes longer than about 500 lines.
- **Small interfaces.**
  - Use plain structs for data. Use classes only where they hold state with rules.
  - The only globals are file-local statics in an anonymous namespace.
- **Threads.** Each member that one thread owns has a comment that states which thread owns it.
  Threads share data only through `std::atomic` or a mutex that a thread holds for a short time. No
  exception crosses a C API or a thread (code-practices skill, "Threads" and "Error handling across
  C APIs").
- **Settings.**
  - VR Mirror's settings are in `vr_mirror\core\common\settings.h`, and `VisitSettings` goes
    through them.
  - A setting that only one host uses stays in that host.
  - The setting keys are saved in the users' scenes and configuration. When a key breaks the rules
    of "Consistency comes first" (below), rename it all the same. No code reads the old key. A scene
    that was saved before the change keeps the default value for that setting.
- **Logging.** SimOptix's logs are debug output, as the frame trace is. Code logs through `CoreLog`
  and `CoreLogError` (`shared\log.h`), never through `blog` directly. When OBS loads a plugin, the
  plugin passes two functions to `shared\log.h`, and these functions write to OBS's log. One function
  writes `CoreLog`'s lines as info. The other function writes `CoreLogError`'s lines as warnings.
  - `CoreLog` writes a line only while the source that the code works for has Debug on. Each thread
    can have a log gate flag. While the flag is false, `CoreLog` discards the thread's lines. Threads
    without a flag log all lines, for example the mirror app's, e2e's and the tools' threads.
  - At its start, each of a source's OBS callbacks sets the source's Debug setting as the thread's
    flag, with `ScopedLogGate`. The cause is that OBS calls all sources' callbacks on the same
    threads.
  - Code that starts a thread reads `CurrentLogGate()` before it starts the thread. At the start of
    its function, the thread sets the same flag with `ScopedLogGate`.
  - Code that works for more than one source logs while at least one of them has Debug on. The
    telemetry reader counts its users that have Debug on (`Telemetry::SetDebug`, called before
    `Telemetry::Acquire` and before `Telemetry::Release`). Audio sync calls `MirrorView::AnyDebug`.
    The OpenXR layer's log follows the `readerDebug` value that each reader writes into the layer's
    shared memory.
  - A failure goes through `CoreLogError`, which writes it also while the flag is false. Thus a user
    without Debug still has a log line to report. A failure is a call that failed, or a file that
    the code could not read or write. A thread that an unexpected error stopped is also a failure
    (code-practices skill, "Error handling across C APIs").
  - Log a state change one time, never on each frame. Numbers that the code collects over time go
    into the frame trace's 10 s stats as `#stats,` lines, not into OBS's log.
  - A change to the logged lines gets a case or a check in the local files test, with Debug on and
    with Debug off ("Tests").
- **Overlay size.** An overlay covers the same fraction of the canvas on each canvas size. Thus,
  when the canvas changes, its size relative to the canvas stays the same. Each overlay sets its size
  as the G-meter does:
  - Its size in OBS is its size on a 1920x1080 canvas. This is the source's width and height before
    the scene item's scale. The G-meter's size is 300 x 300. The overlay scales its own design to
    that size (the G-meter's 480 px design board to 300 px).
  - A new overlay's scene item gets only the canvas's scale, canvas height / 1080. Its position is
    its position on a 1080-pixel canvas, scaled by the same factor (`overlays\common\overlay_box.*`). A
    smaller or larger default size is a smaller or larger size in OBS, never a different item scale.
  - When the canvas changes, OBS scales the scene item with it. The overlay never sets its own size
    from the canvas size.
  - The overlay draws itself at the size that the canvas shows it at. It reads this size from the
    scene item's scale while it draws. Thus it stays sharp at all sizes.
- **libobs pitfalls (OBS 32).**
  - `gs_color4v` is an empty stub. Use `gs_color` or effect parameters.
  - Immediate mode (`gs_render_start`) with vertex colours crashed OBS. Use the plugin's own vertex
    buffer, and unbind it after you draw.
  - Do graphics work only on the graphics thread, or in `obs_enter_graphics`.
  - The plugins can link only the functions in `shared\obs_lib\obs.def`. Add each new function
    there.
- **Style.** The code is C++17 on MSVC 2019 or newer, with no warnings at `/W3`. clang-format and
  ruff set the layout (step 3). The code-style skill describes how the code looks, and the
  code-practices skill describes how to write it.

### Tests

The tests and what each checks are in `vr_mirror\e2e\README.md`. `reference\e2e.md` describes how to
run them.

- **End-to-end tests, not unit tests.** The automated tests are the end-to-end suite in
  `vr_mirror\e2e\`. New tests are scenarios in this suite, not a unit-test layer. The suite runs the
  real `simoptix_vr_mirror.exe`, with no changes, against the fake PVR runtime, and covers the
  `vr_mirror\core\` pipeline.
- **The e2e suite** (`vr_mirror\e2e\bin\e2e_runner.exe`):
  - Run it one time, at the end of a change to `vr_mirror\core\` or `vr_mirror\mirror_app\`.
  - Its 40 runs take about 10 minutes. LMU and the mirror app must be closed, and nobody may use the
    PC during the runs, so ask the user before you start it.
  - Only one test of the OpenXR layer may run on the PC at a time, across all sessions and
    worktrees, because two fake OpenXR games write to the same shared memory.
  - For runs whose numbers you compare, also close Pimax Play. Its compositor changes the timing.
  - Compare the results with the numbers in `reference\e2e_results.md`. When the numbers change for
    a known cause, update them in that file.
- **The local files test** (`vr_mirror\e2e\bin\local_files_e2e.exe`) checks the files that the
  plugins and the OpenXR layer write in `%LOCALAPPDATA%\simoptix`, and the lines that they log.
  - Run it at the end of a change to one of these items:
    - `shared\local_files.*`, the crash dump, the frame trace's files or the layer's log
    - the lines that a plugin logs with Debug on or off
    - the lines that log a source's settings and the game's eye
    - the file adjacent to a recording
  - For such a change, add a case or a check to the test.
- **The auto sync test** (`vr_mirror\e2e\bin\auto_sync_e2e.exe`) checks the value that auto sync
  settles at, on a clip of a real recording of LMU's menus.
  - Run it at the end of a change to `vr_mirror\obs_plugin\auto_sync\`, or to the fakes that it uses.
  - The speakers play its sound, no other sound may play, and nobody may use the PC, so ask the user
    before you start it.
- **What gets a scenario:**
  - New behaviour in the pipeline gets a scenario, or a new measurement in a scenario that exists.
  - A pipeline bug gets a scenario that reproduces it before the fix, if the fake runtime can make
    its conditions. If it cannot, extend the fake: fake the boundary. Do not add test hooks to the
    mirror app.
- **What e2e does not cover:** the OBS plugins (their sources, the G-meter, LMU's telemetry), except
  the files that they write, and real hardware timing. To check these, build, install, read
  the logs and measure. Then tell the user exactly what to look at.
- **Visual output** (overlays, labels, layout): check it as step 5 describes ("Visual changes").
- **Copies that change together.**
  - `vr_mirror\recording_analysis\replica.py` is a Python copy of the slot check's helpers
    (`vr_mirror\core\pipeline\2_drawn_pose\slot_check_drawn_pose_lag.cpp`). Change both at the same
    time.
  - The G-meter's live parts in `overlays\gmeter\meter_chrono.cpp`, `meter_oled.cpp` and
    `meter_dot.cpp`, and the tables in `overlays\gmeter\design\README.md`, contain the same numbers.
    Change both at the same time.
- **Thresholds.** Before you make a scenario's limits less strict to get a pass, ask the user. Also
  ask the user before you remove a scenario to get a pass. Report each failure with its numbers.
- **The pipeline's expected output.** `vr_mirror\e2e\pipeline_replay\golden_expected.txt` contains
  each run's SHA-256 from `pipeline_replay --golden`, as GitHub's runners build it. The Pipeline
  output check fails on each run that is different from this file, so no change in the pipeline's
  output passes without a report.
  - A different compiler rounds some values differently in the last bits. So compare a local build
    with the build before it, as the refactor guard does, not with this file (`reference\e2e.md`,
    "Every output: `--golden` and the refactor guard").
  - When the output is meant to change, take the `golden_expected.txt` that the failed Pipeline
    output run uploads. Commit it in the same pull request. The commit message and the pull request
    list the runs that changed, and state the reason.
  - When GitHub's compiler changes, Pipeline output fails with no change in the code. Commit the new
    file in a separate commit, and state the reason in its message.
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
  same names. For example, both overlays select their theme with the same setting, the same choices
  and the same names in the code.
- **A new name follows the names that exist.** When a name that exists breaks the pattern, do not
  copy it. Rename it everywhere, in the same change.
- **A rename is complete.** Search the whole repo for the old word and each of its forms. The forms
  are in types, files, members, comments, docs and the build lists. Do not leave one, except where
  the word has a different meaning.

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
- Decide where the change goes:
  - Logic goes in its own module, and gets the time and the inputs as parameters.
  - Adapters (OBS, D3D, PVR, shared memory, GDI+) stay thin.
- If the file has more than about 500 lines, or mixes responsibilities, first split out the part
  that you change, in a separate commit (Rules, "One responsibility per file").

## 1a. Keep every stage swappable

It must be possible to replace each stage of the pipeline (`vr_mirror\core\pipeline\`) with a
different implementation, try the two side by side, and measure them. The same applies to each
other part that has more than one method for its job. The structure of the code keeps this possible.
Check each change against these rules.

- **A stage answers one question, in its most general form.** The drawn pose stage answers which
  pose a frame was drawn with. How it found the answer (a judged slot, a measured correction or a
  prediction) is internal to the stage. Name the stage for its answer, not its method.
- **No data that is specific to one method crosses an interface.** A stage passes on no
  data that only one method has, for example a lag, a correction or a confidence. If it does,
  the interface is incorrect. Make the answer more general, and do not add a field. The later stages
  must not be able to tell which method ran.
- **One or two calls for each stage.** A stage gets its inputs and returns its answer. There are no
  call protocols between two stages, and no glue that interleaves them step by step. If two stages
  must exchange data in two directions, one of them is really a service. Make it stateless (for
  example, "how much room does this view have in this frame's image?"), and pass it to the other
  stage.
- **Each implementation has its own tuning,** as constants in its own files. The builder
  (`pipeline_builder.*`) makes each implementation without settings. Do not pass the shared settings
  struct (`MirrorSettings`) into stages, and do not add one method's parameters to it.
- **Stats go through one shared report.** A stage reports its numbers as name/value pairs. The hosts
  log them without knowledge of the method. Do not add stats calls for one method to an interface.
- **A new method changes only its own files,** one line in the builder and one value in
  `pipeline_config.h`. `reference\pipeline.md` has the steps for each stage. If more must change,
  first fix the interface in a separate commit with identical output. Check this with
  `vr_mirror\e2e\pipeline_replay --golden`, byte for byte (`reference\e2e.md`, "Refactor guard").
  Then add the method.
- **Try new methods before they become defaults.** Select them by configuration in
  `pipeline_replay` and e2e (never with test hooks), and measure them against the default. Change a
  default only when measurements show that the new method is better. Record the numbers. Record a
  method that lost as "Tried and dropped" in `findings\pipeline.md`, or in the part's findings file.
- **When a change affects a stage that breaks these rules,** tell the user. If the change depends on
  the stage's interface, first fix the interface.

## 1b. Names

The repo has one naming convention, everywhere. Check each new name against it, and rename each name
that breaks it.

- **A part's name is its folder's name,** and its files, types and logs use this name. The Pimax
  frame source is `frame_sources\pimax\`, `pimax_source.*`, `PimaxSource`. The OpenXR frame source is
  `frame_sources\openxr\`, `openxr_source.*`, `OpenXrSource`.
- **File names are "which, then what",** in lower case with underscores (`pimax_source`, as the
  pipeline's `grid_arrival_timing`).
  - Some files belong to one of several parts of the same kind: the frame sources, the e2e
    fakes, a stage's implementations. The name of such a file starts with that part's name
    (`openxr_publisher`, `fake_pvr_replay.h`, `slot_check_drawn_pose_lag`). The name of a file that
    wraps a vendor's interface starts with the interface's name (next rule).
  - The name of a file that is the only one of its type describes what it is (`runner\analysis.cpp`,
    `common\rot.h`).
  - The type names are the same words in PascalCase (`OpenXrPublisher`, `GridArrivalTiming`).
  - This convention also keeps the `.cpp` names unique across the builds.
- **"PVR" for the code that wraps Pimax's client interface, "Pimax" for the rest.**
  - The project's code that wraps the interface's own items has the interface's name
    (`libPVRClient64.dll`):
    - its declarations (`pvr_interface.h`, `PvrInterface`) and their layout check
      (`pvr_layout_check`)
    - the session and its calls (`pvr_session.*`, `PvrSession`, `PvrCall`)
    - the client mirror (`pvr_mirror.*`, `PvrMirror`)
    - the head poses that the project reads through it (`pvr_poses.h`, `PvrPoses`)
    - the fake of its client library (`e2e\fake_pvr\`)
  - The Pimax frame source as a whole, the headset and Pimax's own software use the name Pimax
    (`PimaxSource`, Pimax Play, the Pimax runtime). The same applies to each vendor.
- **Names that programs and files use start with `simoptix_` and are in snake_case, with no
  hyphens.** This applies to DLLs (`simoptix_vr_mirror.dll`), folders, the exe, log tags
  (`[simoptix_vr_mirror]`), and shared memory and event names. Environment variables are the same in
  capitals (`SIMOPTIX_VR_MIRROR_TRACE`). Each file that a plugin or the layer writes goes into
  `%LOCALAPPDATA%\simoptix\` (traces go into its `traces\`). `shared\local_files.*` sets each such
  file's name to `<kind>_<date>_<time>...`, and keeps the newest 10 files of each kind. Add a new kind
  of file in `shared\local_files.*`.
  - The only exception is the files on a GitHub Release: `SimOptixSetup-<version>.exe`,
    `SimOptixOBSPlugins-<version>.zip` and `SimOptixOpenXRLayer-<version>.zip`. Their names have the
    usual form of the downloads of Windows programs (`OculusSetup.exe`, `SimHubSetup_<version>.exe`).
    Thus, people who download them know what each file is. The files in them keep their names
    (`simoptix_setup.exe`, the plugins' DLLs, the layer's DLL).
- **The name that OBS shows is "SimOptix: <what>", and it agrees with the id.**
  `simoptix_pimax_mirror` is "SimOptix: Pimax Mirror", `simoptix_openxr_mirror` is "SimOptix: OpenXR
  Mirror", and `simoptix_gmeter_overlay` is "SimOptix: G-Meter Overlay".
- **Words:**
  - "Frame" is a game frame and its record. "Image" is the image in it, in the docs and in the code
    (`image_room\`, `ImageNeeds`, `FrameSource::CopyImage`, `FakeGameImage`). "View" is what VR
    Mirror shows, and "video" is what OBS outputs. Nothing uses the word "picture". Older builds used
    it (`picture_room`, `FakeGamePicture`, the log's "frames judged by picture"). The findings,
    traces and logs from before keep the old word.
  - "Drawn pose" is the head pose that a frame was drawn with: the stage (`2_drawn_pose\`,
    `DrawnPose`), the setting `drawn_pose`, and the trace's `drawn_pose` column. In older builds, its
    name was the picture pose, and the setting's name was `picture_matching`.
  - "Look-ahead" is the smoothing that runs half a second behind the game. It is the choice (2) of
    the Stabilization Method setting, `SmoothingKind::kLookahead`, `LookaheadSmoothing`, and the e2e
    runs `<name>_lookahead`. Until #22, its name was Smooth (`_smooth`). There was also Smoothest
    (a second behind, 3, `_smoothest`), which #22 removed (`findings\obs_plugin.md`, "Smoothing and
    zoom"). The findings and e2e results from before keep the old names.
  - "Pipeline replay" is the tool that runs the pipeline offline (`vr_mirror\e2e\pipeline_replay\`,
    `pipeline_replay.exe`). Until #47, its name was stage replay (`stage_replay`). The findings and
    e2e results from before keep the old name.
  - The OBS settings Stabilization Method (`stabilization_method`) and Stabilization Strength
    (`stabilization_strength`) had the names Smoothing (`smoothing`) and Strength
    (`smoothing_strength`) before. The plugin moves a scene's old method key to the new key.
    Stabilization Strength is a level from 0 to 10, 3 by default.
    `vr_mirror\obs_plugin\source_settings.cpp` converts it to the core's strength: 0 at 0 (no
    smoothing), 0.25 at 1, 1 at 5 and 2 at 10. In older builds, the OBS setting was the strength
    itself (0.25 to 2), and the findings from those builds quote it ("Strength 2"). The core's own
    settings, `pipeline_replay --strength` and the mirror app's ini file keep the strength itself, as
    `smoothing` and `smoothing_strength`.
  - "Mirror" in a name ("VR Mirror", "Pimax Mirror", `MirrorView`, `vr_mirror\`) is the project's
    plugin and its sources. "The mirror" or "client mirror" in a sentence is only Pimax's client
    mirror (`PvrMirror`). A sentence about the plugin uses "VR Mirror".
  - "Source time" is the frame source's clock that the pipeline runs on.
- **Exceptions that external rules set:**
  - the OpenXR layer's name (`XR_APILAYER_SIMOPTIX_frame_source`). OpenXR requires the
    `XR_APILAYER_<VENDOR>_` form.
  - OBS's own names (`obs-studio`, `obs64.exe`)
  - the skills' folders and names (`code-style`). The Agent Skills format requires lower case and
    hyphens.
  - the names that the layer and VR Mirror both open (`openxr_share.h`). An installed layer and a
    newer VR Mirror must find each other. Thus, the event for a new image keeps its name
    (`SimOptix.OpenXR.FrameSource.NewPicture`).

## 2. Edit

- Edit code with your agent's file-editing tools, not with shell commands.
- **Do not write files with PowerShell's `Set-Content`, `Out-File` or `Get-Content -Raw`.** Windows
  PowerShell 5.1 adds a byte-order mark, and changes non-ASCII text (an en dash becomes `â€“`).
- **Quote a heredoc's end marker, and write the paths in code with forward slashes.** This
  applies to each script or text that the shell runs, a two-line check or a commit message.
  - Bash changes two backslashes into one in a heredoc whose end marker has no quotes (`<<EOF`). When
    the marker has quotes (`<<'EOF'`), bash passes the text with no change.
  - Python reads a backslash in a string as an escape: in front of `auto_sync`, it makes a control
    character. Windows and Python accept forward slashes (`vr_mirror/obs_plugin`).
  - Do not pass code that contains a backslash with `python -c`. Bash changes the backslashes in
    double quotes. Windows PowerShell 5.1 splits a quoted argument that contains double quotes. Pass
    the code in a heredoc with a quoted end marker (`python - <<'EOF'`).
  - Put code that needs backslashes in a script file, and write the file with a file-editing tool.
- In Claude Code, a hook blocks the commands that break these rules (`reference\hooks.md`).
- The files in the working copy have LF line endings. `.gitattributes` checks out each text file
  with LF, also on Windows. Keep the LF line endings.

## 3. Build (each change)

The automated tests are the e2e suite (step 5).

**Necessary to build** (also in `CONTRIBUTING.md`, "What you need"):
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

**The version.** `version.txt` in the repo's root contains SimOptix's version, one number for all
parts (`0.1.0`). Each build of a shipped file adds the commits since the release tag
(`0.1.0+12.gabc1234`). The version identifies a build for persons, and decides nothing at run time.
`reference\release.md` describes the files that contain the version, when to increase it, and how
to make a release.

| Changed | Build | e2e at the end |
|---|---|---|
| `vr_mirror\core\`, `vr_mirror\frame_sources\pimax\` | Both plugins (step 4), `vr_mirror\mirror_app\build.bat`, `vr_mirror\e2e\build.bat` | Yes |
| `shared\` | The same items. Also `shared\telemetry\games\lmu\fake\build.bat` for a telemetry change, and `vr_mirror\frame_sources\openxr\build.bat` for `shared\log.*` and `shared\local_files.*` | If the mirror app or e2e use the file. The local files test for `shared\local_files.*` and the crash dump |
| `vr_mirror\obs_plugin\`, `overlays\` | Both plugins (step 4) | The local files test for the frame trace's files, and for the lines that a plugin logs with Debug on or off. The same test for the lines that log a source's settings and the game's eye, and for the file adjacent to a recording. The auto sync test for `vr_mirror\obs_plugin\auto_sync\`. If not, no. Verify as step 5 describes |
| `vr_mirror\mirror_app\` | `vr_mirror\mirror_app\build.bat`. If `simoptix_vr_mirror.exe` runs, build `simoptix_vr_mirror_dev.exe` | Yes, for changes of behaviour |
| `vr_mirror\e2e\` | `vr_mirror\e2e\build.bat` | The scenarios that changed |
| `vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `vr_mirror\frame_sources\pimax\`, then `vr_mirror\frame_sources\pimax\check\build.bat`: the layout check. It needs a PC with Pimax's public PC SDK 1.26.1 (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`. `PVR_SDK` sets a different `Include` folder. Without the SDK, the check is skipped, with a message | Yes |
| `vr_mirror\frame_sources\openxr\` | `vr_mirror\frame_sources\openxr\build.bat`, then its check program. If the layer goes into the game, sign it (`reference\openxr.md`) | The local files test for the layer's log. If not, no |
| `vr_mirror\recording_analysis\` | `build.bat` in that folder, for `patch_shift.exe` and `grid_shift.exe` | No |
| `game\`, `vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `game\build.bat`, for `simoptix_game.exe` | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup\build.bat`, after `vr_mirror\frame_sources\openxr\build.bat` and the signature. Setup uses the layer with no change, because a new build of the layer replaces a signed DLL with an unsigned DLL. Setup builds both plugins itself, and puts all three in `simoptix_setup.exe`. A new worktree has no layer build, so first build and sign the layer there. The build ends with a warning when the layer in it has no valid signature, or has a different version from the plugins | No. Run it (Windows asks for administrator rights). Check its buttons, and the items that Install, Update and Uninstall leave on the PC |

- From PowerShell, run the build scripts through `cmd /c "<full path>\build.bat"`. PowerShell does
  not find a `build.bat` with no path from a different folder.
- A build must end with no new warnings.
- `shared\build\build_all.ps1` builds all parts in the table's sequence, the layer before setup. It
  fails when a build fails, or when the compiler, the linker or the resource compiler shows a
  warning. The checks on GitHub run it (step 7). Each build's output goes to
  `shared\build\obj\logs\`.

  ```
  powershell -NoProfile -ExecutionPolicy Bypass -File shared\build\build_all.ps1
  ```

  It builds the layer and setup without a signature. Thus, run it before you sign, never after.
  Without LMU's headers, the plugins build without LMU, and the fake LMU does not build. Each build
  states this in its log.
- Before you commit code, run the formatters on the files that the change affects, as the
  code-style skill describes ("The formatters").

## 4. Install the OBS plugins

Install both plugins from one build with `build.bat install`, because the telemetry that both
plugins read checks that they agree. Build both first, and touch OBS only when both builds pass. If
OBS runs, close it as its close button does, never by force, and do not ask the user to close it.
Start it again afterwards, and read its new log for the plugins' errors. `reference\install.md` has
the steps, and what to do when SimOptix Setup installed the plugins.

## 4a. Take a design into the plugin

The overlays' designs are in `overlays\gmeter\design\` and `overlays\performance\design\`. Change
the design folder first, then the plugin. `reference\overlays.md` has the steps: how to render the
static layers, how the plugin embeds them, and how to keep the live parts' constants and the design
README the same.

## 5. Verify

- **Behaviour in `vr_mirror\core\` or `vr_mirror\mirror_app\`:** run
  `vr_mirror\e2e\bin\e2e_runner.exe` one time, at the end (Tests, "End-to-end").
  `reference\e2e.md` describes how to run it, its options and `pipeline_replay`.
- **Visual changes (overlays, layout):**
  - Take a screenshot of the OBS preview with .NET `Graphics.CopyFromScreen`.
  - Crop it, and measure the positions and the gaps with a script, so that you know where the items
    really are.
  - The preview is scaled down, so judge sharpness only at 1:1. The user can set **Preview Scaling →
    Canvas**, or you can check a recording.
  - Correct the centring and the spacing until they look correct to the user at 1:1, not until they
    measure correct (`reference\overlays.md`, "Centring and spacing are optical").
- **Smoothness and timing:** use the plugin's 10 s stats, or an analysis of a recording frame by
  frame with `vr_mirror\recording_analysis\analyse_recording.py`. Use the scripts in
  `vr_mirror\recording_analysis\` and extend them. Do not copy scripts from an earlier investigation.
  `reference\recording_analysis.md` describes how to run them, how to measure by hand, and how to see
  what a different setting would show.
- **The data folder.** The data and the scripts of analyses (frame traces, clips, scripts that align a
  video with a trace) stay outside the repo, in the data folder. This is the folder that
  `SIMOPTIX_DATA` is set to, where `analyse_recording.py` writes by default. If `SIMOPTIX_DATA` is not
  set, it writes adjacent to the recording. The data folder has one folder for each investigation,
  with a README. Other files of the repo use the name "the data folder" for it.
- Report numbers, and state what you did not check (headset, live telemetry, a real recording).

## 5a. Replay tests from real sessions

A replay (`vr_mirror\e2e\replay\*.csv`, scenario `replay_<name>`) plays a real session back through
the fake runtime. Make a replay each time that a problem shows in a real recording. Make the replay,
see it fail on the current build for the correct reason, and then fix the problem. If the fake cannot
make the failure, extend the fake, and do not add hooks to the mirror app. The video decides each
frame's lag, never the trace's own slots. The replay is public, and its sources stay in the data
folder. `reference\e2e.md`, "Adding a replay of a real session", has the steps, the file format and
the scripts that do them.

## 5b. Check the overlays and race auto-record without the game

`shared\telemetry\games\lmu\fake\lmu_fake.exe` publishes data on LMU's telemetry interface, only
while LMU is closed. Thus, the plugins read it exactly as they read LMU (through the shared reader,
`shared\telemetry\`).

- **The demo lap:** `lmu_fake.exe` plays the G-meter's 12 s demo lap for 60 s. This checks the
  meter's real telemetry path. To only watch the meter, use **Start demo** in its properties.
- **A race:** `lmu_fake.exe --race` also plays a race's start and finish, for VR Mirror's
  race auto-record. Select **Record races automatically** in the Pimax source, and read the
  "LMU race auto-record:" lines in OBS's log.

## 5c. Add a game to the telemetry

Add a folder in `shared\telemetry\games\` with code that implements `GameAdapter`
(`game_adapter.h`). Add one entry in `game_registry.cpp` (and its include), and add its source file
to `shared\telemetry\sources.bat`. Nothing else changes. When the game's SDK cannot be shipped, the
build compiles the game's code only when it finds the SDK, and then defines `HAVE_<GAME>`. Before its
support ships, read the game's terms about external tools (Rules, "Other games").

## 5d. The OpenXR layer

Build the layer, run its check program, sign it, install it and test it with Easy Anti-Cheat, as
`reference\openxr.md` describes. A new build of the DLL is unsigned, so sign the layer again after
each change, before it goes into the game. Install it with `install.ps1`, because `install.bat` first
builds an unsigned layer. Record what each start of the game showed in `findings\openxr.md`.

## 6. Commit

- Commit each finished change separately. Do not wait until the user tells you to commit.
- The subject is `type(scope): summary`, with the summary in the imperative mood. The body states the
  reason for the change. An AI agent ends the message with the attribution line from its own
  instructions, if they have one. Write the message by the pull-requests skill ("Commit messages").
  Before you push a branch, check its messages.
- Each contributor and each AI agent commits with `git commit -s`. This adds a `Signed-off-by:` line
  with the name and the email from the git configuration. The line certifies the Developer
  Certificate of Origin (`CONTRIBUTING.md`, "Sign-off"). An amend or a rebase keeps the line. To add
  the line to the last commit, run `git commit --amend -s`. To add it to all commits of the branch,
  run `git rebase --signoff main`.
- Stage only the files that the change affects, by their paths. Never stage or commit build output,
  captures, local `.ini` files, or binaries that the build can make. For example, the build makes
  OBS's import library from `shared\obs_lib\obs.def`.
- In the same commit, update the docs and the findings file (Rules, "Docs move with the code" and
  "Record dead ends").
- The commit subjects are for developers. A change that users notice puts its text for users in its
  pull request's Changelog section (step 7). Never put this text in `CHANGELOG.md`, which changes
  only at a release.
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

- **Each change goes through a pull request on GitHub.** Push the worktree's branch, open a pull
  request against `main`, and merge it on GitHub after its checks. Never push to `main` directly.
  Write the pull request by the pull-requests skill: its title, its description, its type label, and
  the issues that it closes or works on.
- **The docs review, before each push.** Before you push changes to docs, two separate AI agents
  review all the changes to docs since the last push, one for the facts and one for the language
  (`.agents\skills\docs-review\SKILL.md`). They also review the Changelog section of a pull request
  before you post that section. Do not start a review for each commit. Answer the findings in order
  of rank (docs-review skill), and show the user the findings and your answers.
- **Answer Copilot's review.** GitHub Copilot reviews each pull request that is not a draft. Do not
  wait for Auto-fix. After you open the pull request, and after each push, look for the review of the
  head commit every minute, for a maximum of 20 minutes. Answer each comment: correct the problem, or
  write the reason. The rules of the repo decide each comment (`reference\github.md`, "Copilot's
  review").
- **Merge only when all checks pass.** The checks on GitHub build all parts and check the format,
  the docs, the hooks, the public text, the pipeline's output and the description
  (`reference\github.md`, "The checks on GitHub"). GitHub's runners have no LMU, no Pimax SDK, no
  headset and no graphics card, and the checks never sign. Do these items by hand, as steps 3 to 5
  describe:
  - the builds with LMU, the fake LMU and the PVR layout check
  - the signature
  - the e2e suite and the local files test
  - the checks in OBS and in the headset
- **After the merge, the AI agent that opened the pull request cleans up.** It removes the worktree
  and the branch, prunes the remote-tracking branch, and brings the local `main` up
  (`reference\github.md`, "After the merge"). It starts when the user says that the pull request is
  merged, or when it sees `MERGED` during the wait for Copilot's review or at the start of a later
  turn. It merges a pull request only when the user tells it to, and only when all checks pass.
