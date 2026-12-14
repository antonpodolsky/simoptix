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
| `reference\e2e.md` | How to run the e2e suite and `pipeline_replay`, their options, how to add a replay of a real session, how to tune the fake |
| `reference\e2e_results.md` | The numbers to compare an e2e run with |
| `reference\recording_analysis.md` | How to analyse a recording frame by frame, and how to read the traces of older builds |
| `reference\pipeline.md` | How to add an implementation of a pipeline stage |
| `reference\mirror_app.md` | The build of the mirror app, and its use in the tests |
| `reference\openxr.md` | The OpenXR layer: build, check, sign, install, the Easy Anti-Cheat test |
| `reference\release.md` | The version and the files that contain it, when to increase it, the changelog from each pull request, and how to make a release |
| `reference\hooks.md` | Claude Code's hooks, which block commands that break these rules, and how to add a rule to them |
| `findings\<part>.md` | For each part, the measurements, the fixes, and the methods that were tried and then dropped: `obs_plugin`, `frame_sources`, `openxr`, `overlays`, `telemetry`, `mirror_app`, `pipeline`, `e2e`, `recording_analysis` |

Read `.agents\skills\thorough-work\SKILL.md` when a task starts, after each correction from the user,
and before you show the user a result. It explains how to complete a task fully the first time.

Read `.agents\skills\writing\SKILL.md` before you write or change a doc.

The STE check (docs skill, "The check before you commit a doc", step 4) can find a word that STE
does not approve. If that word is the precise, natural word, keep it and add it to
`.agents\skills\writing\terms.txt`. Do not replace it with a different word, because a different
word can change the meaning of the sentence. When you correct a sentence, keep its meaning. Use
these rules in your own check of a doc (docs skill) and when you answer a review (docs-review
skill).

The rules for docs are in `.agents\skills\docs\SKILL.md`. Read that skill when you write or change a
README, `CONTRIBUTING.md` or a file in `.agents\skills\`. Before you push a change to a doc, a
separate AI agent reviews it, as `.agents\skills\docs-review\SKILL.md` describes.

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
      trusts. Easy Anti-Cheat blocks an unsigned layer, and online play is disabled while an unsigned
      layer is installed. An unsigned layer runs only when LMU starts without Easy Anti-Cheat.
    - The repo contains no signing tools and no information about the certificate. The user signs the
      layer with a personal skill outside the repo. That skill's description states that it signs
      the OpenXR layer. If you have this skill, use it. If you do not have it, state that the layer is
      unsigned (`reference\openxr.md`, "Signing").
    - Test the signed layer in LMU with Easy Anti-Cheat. Test it first outside online sessions, then in
      an online session (`reference\openxr.md`, "The Easy Anti-Cheat test").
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
    (`pimax\CMakeLists.txt`). The OpenXR layer is a separate DLL in the game, and it includes no code
    of core.
  - In `vr_mirror\core\`:
    - Includes are relative to core's root, which each target that uses core adds to its include
      folders: `#include "common/rot.h"` and `#include "pipeline/4_smoothing/smoothing.h"`.
      `shared\` is included from the repo root, which each target also adds:
      `#include "shared/log.h"`.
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
    - **The build lists.** `vr_mirror\core\CMakeLists.txt` lists core's `.cpp` files. Add a new
      `.cpp` file to the applicable list there. The `pipeline_sources` list makes the static library
      `pipeline`. It also makes `pipeline_md` for the OBS plugin, which links the C runtime as a DLL
      (`/MD`). `core_common` and `core_adapters` are source lists that each host compiles with its
      own flags. The pipeline contains only pure logic. Thus `pipeline_replay` can link it without
      the PVR or D3D libraries.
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

- **End-to-end tests, not unit tests.** The automated tests are the end-to-end suite in
  `vr_mirror\e2e\`. New tests are scenarios in this suite, not a unit-test layer.
- **End-to-end (`vr_mirror\e2e\`):** the real `simoptix_vr_mirror.exe`, with no changes, runs
  against the fake PVR runtime (`vr_mirror\e2e\fake_pvr`). The suite captures its window, as OBS
  does. The suite covers the `vr_mirror\core\` pipeline: frames, smoothing, lag, horizon and black
  borders.
  - Run it one time, at the end of a change to `vr_mirror\core\` or `vr_mirror\mirror_app\`.
  - Its 40 runs take about 10 minutes (594 s in run 17, `reference\e2e_results.md`). LMU and the
    mirror app must be closed, and nobody may use the PC during the runs. Thus, ask the user before
    you start it.
  - Only one test of the OpenXR layer may run on the PC at a time, across all sessions and
    worktrees. Otherwise, two fake OpenXR games write to the same shared memory.
  - For runs whose numbers you compare, also close Pimax Play. Its compositor changes the timing.
  - Compare the results with the numbers in `reference\e2e_results.md`. When the numbers change for
    a known cause, update them in that file.
- **The local files test (`vr_mirror\e2e\bin\local_files_e2e.exe`):** the real, built OBS plugins
  run in a private copy of OBS. The real OpenXR layer runs in a fake game. The test checks the files
  that they write in `%LOCALAPPDATA%\simoptix`: when each file is made, and its name. It also checks
  that only the newest files of each kind stay, and these items:
  - the settings and the game's eye in OBS's log and in the frame trace
  - the lines in OBS's log with Debug on and with Debug off
  - the file adjacent to a recording

  `vr_mirror\e2e\README.md`, "The local files test", describes it.
  - Run it at the end of a change to one of these items:
    - `shared\local_files.*`, the crash dump, the frame trace's files or the layer's log
    - the lines that a plugin logs with Debug on or off
    - the lines that log a source's settings and the game's eye
    - the file adjacent to a recording

    For such a change, add a case or a check to the test.
  - It takes about one minute. OBS and LMU must be closed. Its first run copies OBS (466 MB).
- **The auto sync test (`vr_mirror\e2e\bin\auto_sync_e2e.exe`):** the real, built OBS plugin runs in
  a private copy of OBS. A fake game plays a clip of a real recording of LMU's menus, from the data
  folder. The test checks the value that auto sync settles at (`vr_mirror\e2e\README.md`, "The
  auto sync test").
  - Run it at the end of a change to `vr_mirror\obs_plugin\auto_sync\`, or to the fakes that it uses.
  - It takes about half a minute, and the speakers play its sound. OBS and LMU must be closed.
    During the test, no other sound may play, because it drowns the ticks, and nobody may use the
    PC. Thus, ask the user before you start it.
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
  each run's SHA-256 from `pipeline_replay --golden`. The Pipeline output check fails on each run
  that is different from this file. Thus, no change in the pipeline's output passes without a
  report.
  - The file contains the output of `pipeline_replay` as GitHub's runners build it. A different
    compiler rounds some values differently in the last bits. With no change, Visual Studio 2019's
    build was different in 18 of the 52 runs that the file had then. The largest difference was
    8.6e-7. Thus, compare a local build with the build before it, as the refactor guard does
    (`reference\e2e.md`). Do not compare it with this file.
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
- Visual Studio 2019 or later, or its Build Tools, with the C++ tools. `shared\build\build.ps1` finds
  the newest version through `shared\build\vs_env.bat`. Only 2019 was tried.
- CMake 3.21 or later and Ninja. Versions 4.5.1 and 1.13.2 were tried, and the checks on GitHub use
  them. The CMake of Visual Studio 2019 is too old.
- LMU's headers. `shared\telemetry\CMakeLists.txt` finds them in `Support\SharedMemoryInterface` in
  the game's folder, in any Steam library. `LMU_SDK` overrides this search. Without the headers, the
  configure step states this. Both plugins build and read no game (the G-meter's demo lap still
  plays).
- The formatters, clang-format and ruff. Versions 23.1.5 and 0.17.4 were tried.

Install CMake, Ninja and the formatters from PyPI for the current user. Nothing goes into the repo.

```
python -m pip install --user cmake==4.5.1 ninja==1.13.2 clang-format ruff
```

pip puts `cmake.exe`, `ninja.exe`, `clang-format.exe` and `ruff.exe` in the user's Python `Scripts`
folder. It shows a warning when that folder is not on `PATH`. Add the folder to `PATH`.

One CMake project in the repo's root builds all parts. The `CMakeLists.txt` in each part's folder
contains the part's files and flags. `CMakePresets.json` contains the settings: Ninja, Release and
the `build\` folder. `shared\build\build.ps1` runs `vs_env.bat` and copies the compiler's
environment from it. Then it configures and builds the project with the preset:

```
powershell -NoProfile -ExecutionPolicy Bypass -File shared\build\build.ps1
```

- With no option, it builds all parts. `-Target` builds only the given targets and the items that
  they need, for example `-Target openxr_layer` or `-Target mirror_app,e2e_runner`. The table below
  shows the targets. Each e2e test needs the programs that it runs, thus its target builds them too.
- The build writes its object files, and the files that it makes from the sources, into `build\`
  in the repo's root. Each part's programs and DLLs go to its own `bin\` folder or adjacent to its
  sources. Thus, use only one build folder in each working copy. A build in a second build folder
  writes the same programs and DLLs.
- The build stops when the compiler, the linker or the resource compiler shows a warning. A build
  must end with no warnings. The checks on GitHub run `build.ps1` (step 7).
- Ninja builds again only the items that changed. To build all again, delete `build\`.

The plugin builds make OBS's import library from `shared\obs_lib\obs.def`.

**The version.** `version.txt` in the repo's root contains SimOptix's version, one number for all
parts (`0.1.0`). `shared\build\version.cmake` reads it, and adds the number of commits since the
release tag and the commit, as `git describe --tags` shows them (`0.1.0+12.gabc1234`). A build
exactly on the release tag gets the plain number.

Each build runs `version.cmake`. It writes the version into `simoptix_version.h` in
`build\generated\`, but only when the version changed. Both plugins, the OpenXR layer and setup
include this header. This file is never committed.
- Each of the three DLLs contains the version in its version resource (VERSIONINFO). Windows shows
  it in the file's Properties. `shared\build\version_info.rc` is that resource. Each DLL's own `.rc`
  contains the file name and includes `version_info.rc`. The file version is
  `major.minor.patch.<commits since the tag>`, and the product version is the full string.
- The version identifies a build for persons. It decides nothing at run time.
- The checks that parts agree are separate from the version, and change only with the items that
  they check. These checks are the layout versions of two areas of shared memory. One is the memory
  that the layer shares with VR Mirror (`openxr_share::kVersion`). The other is the telemetry area
  that both plugins share (`TelemetryArea::kVersion`).
- `reference\release.md` describes the files that contain the version, when to increase it, and how
  to make a release.

| Changed | Build (targets) | e2e at the end |
|---|---|---|
| `vr_mirror\core\`, `vr_mirror\frame_sources\pimax\` | Both plugins (step 4), `mirror_app` and the e2e targets: `e2e_runner`, `fake_pvr`, `fake_openxr`, `fake_layer_game`, `local_files_e2e`, `auto_sync_e2e` and `pipeline_replay` | Yes |
| `shared\` | The same items. Also `lmu_fake` for a telemetry change, and `openxr_layer` for `shared\log.*` and `shared\local_files.*` | If the mirror app or e2e use the file. The local files test for `shared\local_files.*` and the crash dump |
| `vr_mirror\obs_plugin\`, `overlays\` | Both plugins (step 4): `vr_mirror_obs_plugin` and `overlays_obs_plugin` | The local files test for the frame trace's files, and for the lines that a plugin logs with Debug on or off. The same test for the lines that log a source's settings and the game's eye, and for the file adjacent to a recording. The auto sync test for `vr_mirror\obs_plugin\auto_sync\`. If not, no. Verify as step 5 describes |
| `vr_mirror\mirror_app\` | `mirror_app`. If `simoptix_vr_mirror.exe` runs, build `mirror_app_dev` (`simoptix_vr_mirror_dev.exe`), which a build of all parts does not build | Yes, for changes of behaviour |
| `vr_mirror\e2e\` | The e2e targets | The scenarios that changed |
| `vr_mirror\frame_sources\pimax\pvr_interface.h` | As for `vr_mirror\frame_sources\pimax\`. A build of all parts also builds and runs `pvr_layout_check`: the layout check. It needs a PC with Pimax's public PC SDK 1.26.1 (`pvr_windows_sdk_setup.exe` from developer.pimax.com) in `C:\Program Files\Pimax\Sdk`. `PVR_SDK` sets a different `Include` folder. Without the SDK, there is no `pvr_layout_check` target, and the configure step shows a message | Yes |
| `vr_mirror\frame_sources\openxr\` | `openxr_layer` and `openxr_check`, then run the check program. If the layer goes into the game, sign it (`reference\openxr.md`) | The local files test for the layer's log. If not, no |
| `vr_mirror\recording_analysis\` | `patch_shift` and `grid_shift` | No |
| `game\`, `vr_mirror\frame_sources\openxr\openxr_d3d11.h` | `game`, for `simoptix_game.exe` | No. Run it with the headset on, and look at the grid in each eye |
| `setup\` | `setup`, after `openxr_layer` and the signature. It also builds both plugins (refer to the text below the table) | No. Run it (Windows asks for administrator rights). Check its buttons, and the items that Install, Update and Uninstall leave on the PC |

- `setup` builds both plugins and the layer when their files changed, and puts all three in
  `simoptix_setup.exe`. The build never signs the layer. Ninja links the layer again only when one
  of its files changed. A new version changes the layer's files. Each commit makes a new version.
  The first change to a tracked file after a commit also makes a new version (`.dirty`).
- Thus, build all parts, then sign the layer, then build `setup`. Do not change a file between these
  steps. If the layer in setup has no valid signature, or has a different version from the plugins,
  the build ends with a warning. Then sign the layer and build `setup` again.
- Without LMU's headers, the plugins build without LMU, and the fake LMU does not build. The
  configure step shows this.
- Before you commit code, run the formatters on the files that the change affects, as the
  code-style skill describes ("The formatters").

## 4. Install the OBS plugins

`cmake --install build` in the repo's root copies each plugin's DLL to
`C:\ProgramData\obs-studio\plugins\<its name>\bin\64bit`. It does not build: build the plugins first
(step 3). It also copies these files to the plugin's `data` folder, adjacent to `bin`:
- the `manifest.json` that the build wrote into the plugin's own `bin` folder, with the version. OBS
  32 and later read it in the `data` folder.
- the sources' icons, from the plugin's own `data\icons` folder to `data\icons`

`--component simoptix_vr_mirror` or `--component simoptix_overlays` installs only one plugin.
`--prefix <folder>` installs to a different folder. OBS must be closed, because it holds the DLLs.
Install both plugins from one build, because the telemetry that both plugins read checks that they
agree.

When SimOptix Setup installed the plugins, the administrators own them, and the install stops with
"cannot install". Then run `cmake --install build` with administrator rights. Use a PowerShell
script that `Start-Process -Verb RunAs` starts, which Windows asks the user to permit. Then check
the version in the installed `manifest.json`.

1. Build both plugins first (`-Target vr_mirror_obs_plugin,overlays_obs_plugin`). If the build
   fails, do not touch OBS.
2. If OBS runs, close it as its close button does, never by force. In PowerShell, run
   `(Get-Process obs64).CloseMainWindow()`, then wait up to 20 s for the process to stop. If it does
   not stop, a recording or a dialog is possibly open. Tell the user and stop. Do not ask the user to
   close OBS.
3. Run `cmake --install build`.
4. If you closed OBS in step 2, start `C:\Program Files\obs-studio\bin\64bit\obs64.exe` again. Use
   its folder as the working directory.
   Then, in its new log, look for the plugins' lines with an error, a failure, a crash or an
   exception.

Crash dumps go to `%LOCALAPPDATA%\simoptix`, and the newest 10 stay. OBS's logs are in
`%APPDATA%\obs-studio\logs`.

## 4a. Take a design into the plugin

`overlays\gmeter\design\` contains the source files of the G-meter's themes. Its README has the
layers of each theme, and the size, position and colour of each live part.
`overlays\performance\design\` contains the performance overlay's source files in the same way. Its
`perf.html` draws the layers
(`#chrono-base`, `#chrono-glass`, `#oled-base`, rendered with `--window-size=312,164`), and its
README has the live parts. The steps below are for the G-meter, and they apply to the performance
overlay in the same way.

- **The static parts are images.** Each theme has an HTML file that draws its static parts:
  `meter.html` for Chrono (its base and its glass reflection) and `meter_oled.html` for OLED (its
  base). Open one with `#base`, `#glass` (Chrono), or `#preview` for its layers over a background.
  To change the static parts, change the HTML. The live parts are not in the HTML. Then render each
  layer at 2× with Edge, transparent outside the meter:

  ```
  msedge --headless=new --disable-gpu --hide-scrollbars --user-data-dir=<scratch folder>
    --default-background-color=00000000 --force-device-scale-factor=2 --window-size=480,480
    --screenshot=<overlays\gmeter\design\gmeter_<layer>.png>
    "file:///<repo>/overlays/gmeter/design/<meter.html or meter_oled.html>#<layer>"
  ```

  The OLED base is `gmeter_oled_base.png`.

  Edge is at `C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe`. Check each layer with a
  script:
  - alpha 0 outside the meter
  - the highest alpha as intended
  - each layer that must not change is identical to the committed file, pixel for pixel

  Then look at `#preview`.
- **The plugin embeds the images** by name. `overlays\gmeter\gmeter.rc` embeds them as RCDATA:
  `GMETER_BASE` is `gmeter_base.png`, `GMETER_GLASS` is `gmeter_glass.png` and `GMETER_OLED_BASE` is
  `gmeter_oled_base.png`. `overlays\common\meter_image.cpp` reads them. The build compiles the
  `.rc` (`overlays\obs_plugin\CMakeLists.txt`). It compiles the `.rc` again when an image in its
  `DEPENDS` list changes. Thus, after you render a layer again, build and install the plugin (steps
  3 and 4). A new layer (for example,
  a different reflection) needs its own RCDATA line, and its own `MeterImage` in its theme's header
  (`meter_chrono.h`, `meter_oled.h`). Add its image to the `.rc`'s `DEPENDS` list in
  `overlays\obs_plugin\CMakeLists.txt`. If the user selects it, it also needs a setting (and a
  change in `overlays\README.md`).
- **The live parts are code.** Each theme draws them (`meter_chrono.cpp`, `meter_oled.cpp`) from
  constants in design pixels. These constants are on the 480 px board, with its centre at
  (240, 240), and with angles clockwise from up (as in `meter_draw.h`). Keep those constants and the
  tables in `overlays\gmeter\design\README.md` the same, and change both at the same time.
- **A new theme** is a `MeterTheme` (`meter_theme.h`) in its own `meter_<theme>.h/.cpp`, with its
  layers in the design folder. It adds one choice to the Theme list, and one case in `MakeTheme`
  (`gmeter_source.cpp`). It also adds its `.cpp` to `overlays\obs_plugin\CMakeLists.txt`.
- **Text** is drawn live and is never in an image. In an image, the text becomes smaller with the
  image and becomes soft. DirectWrite (`shared\text_raster.cpp`) rasterises it at the size that the
  canvas shows. `meter_text.cpp` makes labels from it, and puts them by their ink to a fraction of a
  pixel. Numbers use the font's tabular figures. Measure a label change at 1:1 (sharpness, position)
  before you look in OBS.
- **Verify** as for each visual change (step 5). Take a screenshot of the OBS preview at 1:1. Measure
  it against the theme's `#preview`, rendered in the same way: positions, gaps, glare strength. Then
  correct the centring and the spacing until they look correct, not until they measure correct (step
  5, "Centring and spacing are optical").
- Change the design folder first, then the plugin. Record the designs that were tried and dropped,
  and the reasons for each specification, in `findings\overlays.md` ("The G-meter's design").

## 5. Verify

- **Behaviour in `vr_mirror\core\` or `vr_mirror\mirror_app\`:** run
  `vr_mirror\e2e\bin\e2e_runner.exe` one time, at the end (Tests, "End-to-end").
  `reference\e2e.md` describes how to run it, its options and `pipeline_replay`.
- **Visual changes (overlays, layout):**
  - Take a screenshot of the OBS preview with .NET `Graphics.CopyFromScreen`.
  - Crop it, and measure the positions and the gaps with a script. Thus you know where the items
    really are.
  - The preview is scaled down. Thus, judge sharpness only at 1:1. The user can set **Preview
    Scaling → Canvas**, or you can check a recording.
- **Centring and spacing are optical.** The goal is that an item *looks* centred, or *looks* equally
  spaced, not that it measures so. Geometric centring is only the start.
  - These items make a layout look incorrect, also when the measurements show that it is centred:
    - a box's inner shadow or highlight, which moves the box's visible edge
    - the shapes of the glyphs: an "A" leans away from its neighbour, a "1" is narrow in a tabular
      cell, and round letters overshoot
    - the position of the ink's weight
  - Measure first. Then correct the layout until it looks correct at 1:1. The user's eye decides.
    Thus, ask the user to look at 1:1, and to tell you in which direction it is incorrect.
  - Put the correction in design pixels, so that it scales with the meter. Put it in a named
    constant, with a comment that describes what it corrects and what was measured. Also put it in
    `overlays\gmeter\design\README.md`.
  - Move in small steps. When one step looks incorrect in one direction and the next step looks
    incorrect in the other, use the value halfway between them. The live G went halfway.
  - For example, the live G is 0.5 design px above its window's box (the inner shadow), and 0.8 px
    to the right of it.
- **Smoothness and timing:** use the plugin's 10 s stats, or an analysis of a recording frame by
  frame. A source with Debug on writes the 10 s stats into its frame trace as `#stats,` lines. Older
  builds wrote them into OBS's log.
  - **A full recording:** `python -I vr_mirror\recording_analysis\analyse_recording.py
    "<recording>.mp4"`. It finds the recording's OBS log and frame trace, and measures the cockpit's
    jumps. It aligns the video with the trace, and lists the timing events (`summary.txt` in its
    output folder). Use it and extend it (`reference\recording_analysis.md`). Do not copy scripts from
    an earlier investigation.
  - The recordings are in OBS's recording folder (Settings → Output). The recordings that were
    analysed are AV1, 1920x1080, 90 fps. In OBS's log, `==== Recording Start` shows when a recording
    started. The log time minus that time is the video time.
  - ffmpeg is necessary, with `ffprobe.exe` adjacent to it. The scripts use the `ffmpeg.exe` that
    `FFMPEG` contains (its full path). If `FFMPEG` is not set, they use the `ffmpeg.exe` on `PATH`. If
    there is no `ffmpeg.exe`, ask the user where it is before you download one.
  - Extract greyscale raw frames (`-ss <time> -t <s> -vf scale=960:540,format=gray -f rawvideo
    out.gray`). Measure them with numpy, which is installed (OpenCV is not installed). Where a search
    over many shifts is too slow in Python, write a small C++ program and build it with MSVC's `cl`.
  - The data and the scripts of analyses (frame traces, clips, scripts that align a video with a
    trace) stay outside the repo, in **the data folder**. This is the folder that `SIMOPTIX_DATA`
    is set to, where `analyse_recording.py` writes by default. If `SIMOPTIX_DATA` is not set, it writes
    adjacent to the recording. The data folder has one folder for each investigation, with a README.
    Other files of the repo use the name "the data folder" for it.
  - Image motion: compare patches of the cockpit between frames. The cockpit does not move in the
    headset's tracking space. A repeated game frame shows as scenery that moves exactly with the
    cockpit. The **frame trace** and **frame-number stamp** debug options match a recording to the
    poses, frame by frame (`vr_mirror\obs_plugin\README.md`, "Debug: stamp and frame trace").
  - **What a different setting would show:** export a part of the recording as a replay. Run the
    pipeline offline over it, first with the session's own settings, then with other settings
    (`reference\recording_analysis.md`, "A real moment through the pipeline"). The run with the
    session's own settings must agree with the frame trace before you compare the other runs with it.
- Report numbers, and state what you did not check (headset, live telemetry, a real recording).

## 5a. Replay tests from real sessions

A replay (`vr_mirror\e2e\replay\*.csv`, scenario `replay_<name>`) plays a real session back through
the fake runtime. It contains:
- the real head poses
- the runtime's real pose predictions and display slots
- each game frame at its real arrival time, and the slot that the game really rendered it for

Make a replay each time that a problem shows in a real recording. Make the replay, see it fail on the
current build, and then fix the problem. `reference\e2e.md` ("Adding a replay of a real session")
has the steps and the file format.

- **Record:** the user sets the source's **Debug** setting to on (frame-number stamp and frame
  trace), and records. Ask the user for the video time of the problem that they saw.
- **Use `vr_mirror\recording_analysis\`** (`reference\recording_analysis.md`). Do not write new
  scripts. `episodes.py` lists the frames that the plugin re-timed in a recording, from OBS's log and
  the trace, with video times and frame timing. `window.py` aligns a part of the video with the trace
  by the stamp, and shows which lag the cockpit motion supports. Extend these scripts, and do not
  start again.
- **Find the moment:** look at the 10 s stats (repeats, game fps) and the "game behind" lines. These
  lines show the frames that the slot check judged and re-timed. They are the frame trace's `#stats,`
  lines, and older builds wrote them into OBS's log. The video time is the log time minus
  `==== Recording Start`.
- **Align the video and the trace** (`window.py` does this). Decode the stamp from each video frame:
  top-left, 15 squares of 16x16 px, bit 0 first, white = 1. It is the `stamp` column of
  `_ticks.csv`, and it wraps every 32768 ticks (6 min). Thus, select the occurrence by time. Map the
  frames by their own stamp, because OBS sometimes shows a frame two times.
- **Find the truth (the `lag` column)** (`window.py` does this). Measure the cockpit's motion for
  each frame, with patches on the roof, the pillars and the fixed panels. Do not use the wheel, the
  screens, the mirrors or the OBS overlays. Select new patches for each car. Compare the motion
  with the motion that each candidate slot's pose predicts (lag 0, −1, −2, −3). The video decides,
  so do not assume. Frames that look normal are lag 0.
  - The lag is relative to the slot that the mirror app's arrival timing assigned at that time (the
    F rows' slot). Thus, lag 0 means that the replay trusts that decision. When the bug is in
    the slot decision, the exported slot is the bug's output, and the lag column must correct it. If
    not, the replay passes on the build that it must catch (`reference\e2e.md`, "Adding a replay of
    a real session", step 3).
- **Export:** the trace's P, S and F rows of about 12 s around the moment, and the lag for each
  frame. The times are relative to the file's start. Add a header that describes what the replay
  shows and what occurred. The replay is public. Thus, its header and its name contain no recording
  name, date, clock time, track or car (public-text skill). Put these items in the data folder's
  README.
- **Test first:** run the new scenario on the current build, where it must fail. Make sure that it
  fails for the correct reason (an analysis frame by frame of `vr_mirror\e2e\out\<scenario>\`). Also
  make sure that the older builds that it must catch also fail (`--tool <exe>`, built from that
  commit in a worktree). If the fake cannot make the failure, extend the fake. It can draw a detailed
  cockpit for this (`cockpit=1`). Do not add hooks to the mirror app. If the fake still cannot make
  the failure, tell the user.
- **Measurements:** a replay's grade is the number of **frames from the wrong pose**. This number
  is exact: the mirror app's pose against the pose that the fake rendered with, for each frame.
  Only the poses decide the grade, because the replays' real thumbnails cover almost all of the
  window. The synthetic scenarios also read the view on the screen. Their colour codes are dithered.
  Thus, that reading is accurate to about 0.05°.
- **Save the sources** in the data folder, as `<investigation>\` with a README:
  - the trace (zipped) and OBS's log
  - clips that `ffmpeg -c copy` cut around each analysed moment. They start at the keyframe before
    the moment, so align them by the stamp.
  - the analysis scripts and their results
  - for each session: the recording, the start time, the first drawn tick, the car, the patches and
    the finding

  Each replay in the repo has its sources in the data folder.
- **Pitfalls that occurred:**
  - For the angles between quaternions that are almost equal, use `2 atan2(|v|, |w|)` of the
    relative rotation, not `2 acos(dot)`. With 7-digit values, `2 acos(dot)` returns values that are
    0.05° apart.
  - The measurements and fakes in `vr_mirror\e2e\` use only `RotationAngleAtan2` and
    `DirectionAngle` (`vr_mirror\core\common\rot.h`) for each angle. The core's smoothings use
    `RotationAngleAcos`, and its image room uses `RotationAngleAxisAcos`. The pipeline's expected
    output is made with these functions (`findings\pipeline.md`, "One exact angle").
  - Never leave a shell's working directory in `vr_mirror\e2e\out\<scenario>\`. The runner deletes
    this folder, and then stops.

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
to `shared\telemetry\CMakeLists.txt`. Nothing else changes. When the game's SDK cannot be shipped, the
build compiles the game's code only when it finds the SDK, and then defines `HAVE_<GAME>`. Before its
support ships, read the game's terms about external tools (Rules, "Other games").

## 5d. The OpenXR layer

Build the layer, run its check program, sign it, install it and test it with Easy Anti-Cheat, as
`reference\openxr.md` describes. Sign the layer again after each change, before it goes into the
game, because a new build of the DLL is unsigned (Rules, "Access the game only through its official
interfaces"). Sign it with the user's own signing skill. Install it with `install.ps1`, because
`install.bat` first builds the layer, and a layer that the build links again is unsigned. Record
what each start of the game showed in `findings\openxr.md`.

## 6. Commit

- Commit each finished change separately. Do not wait until the user tells you to commit.
- The subject is `type(scope): what changed`. The body states the reason for the change. An AI agent
  ends the message with the attribution line from its own instructions, if they have one. Write the
  message by the pull-requests skill ("Commit messages"). Before you push a branch, check its
  messages.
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

- **Each change goes through a pull request on GitHub.** Push the worktree's branch, open a pull
  request against `main`, and merge it on GitHub after its checks. Never push to `main` directly.
- **The docs review, before each push.** Before you push changes to docs, a separate AI agent
  reviews all the changes to docs since the last push (`.agents\skills\docs-review\SKILL.md`). Do
  the same before you post the Changelog section of a pull request. Do not start a review for
  each commit. Answer each finding, and show the user the findings and your answers.
- **Copilot's review.** GitHub Copilot reviews each pull request that is not a draft. The repo's
  ruleset "Copilot review for default branch" asks for a review when the pull request opens, and
  again after a push. Each review is for one commit. The review comes some minutes after the
  request. On #105, it came 3 minutes after the pull request opened, and 4 minutes after a push.

  The ruleset does not ask for a review after each push. On #105, it asked for no review after the
  last two pushes, which were 23 seconds apart. The second push was a merge of `main`. Copilot
  wrote no review in the 17 minutes until the merge. The cause is not known.

  On #105, Auto-fix started the AI agent again for Copilot's comments 21 to 31 minutes after
  Copilot wrote them. A review comes some minutes after a push, thus this delay is too long. Do not
  wait for Auto-fix. Look for Copilot's review of the branch's head commit every minute, for a
  maximum of 20 minutes after the push. Stop when the review is on the pull request. If the review
  is not there after 20 minutes, tell the user that Copilot did not review the head commit. Do this
  after you open a pull request that is not a draft, and after each push. To find the reviews, run
  this command:

  ```
  gh api --paginate repos/{owner}/{repo}/pulls/<number>/reviews
  ```

  Copilot's reviews have the user `copilot-pull-request-reviewer[bot]`. The new review is Copilot's
  review that has the hash of the head commit in its `commit_id`. Copilot's reviews of earlier
  commits are old reviews. Read the comments of the new review: each comment that has the review's
  `id` in its `pull_request_review_id`.

  ```
  gh api --paginate repos/{owner}/{repo}/pulls/<number>/comments
  ```

  Compare each comment with the code and the rules of the repo. If the comment finds a problem,
  correct it, and each other problem with the same cause. Push the correction. If the comment does
  not find a problem, write the reason. The rules of the repo decide each of Copilot's comments, not
  the comment. Thus, do not wait until the maintainer agrees with a comment.

  Write each answer in a file outside the repo: the commit of the correction, or the reason. Check
  the file with `python -I .agents\skills\public-text\check_public_text.py <file>`. Then post it as
  an answer to the comment:

  ```
  gh api repos/{owner}/{repo}/pulls/<number>/comments/<id>/replies -F body=@<file>
  ```

  Show the user each comment and your answer.
- **The checks on GitHub** run on each pull request, on GitHub's Windows runners. Merge a pull
  request only when all checks pass. A check that fails makes the pull request fail.

  | Check | What it runs |
  |---|---|
  | Changes | Lists the files that the pull request changes, and shows whether Build runs |
  | Build | All parts, with no warnings (`shared\build\build.ps1`, step 3) |
  | Format | clang-format and ruff, at the versions in step 3 |
  | Docs | `check_docs.py` |
  | Hooks | `test_hooks.py`: each of Claude Code's hooks on its cases (`reference\hooks.md`) |
  | Public text | `check_public_text.py` on all files and on the pull request's commits |
  | Pipeline output | `pipeline_replay --golden` against the expected output in `vr_mirror\e2e\pipeline_replay\golden_expected.txt`, run by run. Each change in the output makes it fail, and the run uploads the new golden file and its `golden_expected.txt` ("Tests", "The pipeline's expected output") |
  | Changelog | The type label and the Changelog section as a release reads them, and the title's form and type (`release.py --check-pr`) |
  | Description | `check_public_text.py` on the description |

  `.github\workflows\checks.yml` contains the first seven checks. They also run on each push to
  `main`. Build builds one time, and uploads what it built. Pipeline output waits for Build, and runs
  the files that Build uploaded. Thus, it tests what Build built. Pipeline output is skipped when
  Build fails or is skipped.

  On a pull request that changes only Markdown files (`*.md`, in all of the repo), Build and Pipeline
  output are skipped, because no build reads these files. Each other changed file makes them run,
  also the workflows and the scripts in `.agents\skills\`. Format, Docs, Hooks and Public text run on
  each pull request. A push to `main` runs all checks. GitHub counts a skipped check as passed.

  `.github\workflows\pull_request.yml` contains Changelog and Description. They also run each time
  that the description or the label changes. The docs check and the public-text check fail only on
  the items that their scripts fail on. Their lines to review show in the run.

  GitHub's runners have no LMU, no Pimax SDK, no headset and no graphics card, and the checks never
  sign. Thus, on GitHub the plugins build without LMU, and the fake LMU and the PVR layout check do
  not build. The layer and setup are unsigned. The e2e suite is not one of the checks. On the
  runners, the mirror app draws at frame rates that are much lower than its scenarios' frame rates
  (`findings\e2e.md`, "The tests on GitHub's runners"). The local files test is also not one of the
  checks, because its OpenXR case gets almost no game frames there (#41). Do these items by hand, as
  steps 3 to 5 describe:
  - the builds with LMU, the fake LMU and the PVR layout check
  - the signature
  - the e2e suite and the local files test
  - the checks in OBS and in the headset
- **Write the pull request by the pull-requests skill** (`.agents\skills\pull-requests\SKILL.md`):
  - its title (`type(scope): what changed`)
  - its description from the template, about this change only
  - its one type label, which the changelog uses

  Issues use the same labels. The release script does not make a release while a pull request
  since the last release has no type label.
- **The pull request lists the issues that it closes, and the issues that it works on.**
  Before you write it, look through the open issues (`gh issue list --state open`). Read the "Done
  when" of each issue that the change affects. The description starts with one line for each issue:
  - `Fixes #<number>` for each issue whose "Done when" is complete when GitHub merges the pull
    request. GitHub closes that issue at the merge.
  - `Part of #<number>` for each issue that the pull request works on and leaves open.

  The pull-requests skill ("The issues that a pull request closes") has the form that GitHub needs,
  and the check after you post.
- **After the merge, the AI agent that opened the pull request cleans up.** Claude Code's desktop
  app sends the AI agent no message when GitHub merges a pull request. Auto-fix sends a message
  only for a failed check, a merge conflict or a review comment (pull-requests skill, "The procedure
  to open a pull request", step 11). The app turns off Auto-fix at the merge. Thus, the
  cleanup starts in one of two conditions:
  - The user says that the pull request is merged.
  - The user tells the AI agent to merge it. The AI agent merges it with
    `gh pr merge <number> --squash` when all checks pass, and only when the user tells it to.

  Then, in the same turn, the AI agent cleans up in this sequence:
  1. Make sure that GitHub merged the pull request: `gh pr view <number> --json state,headRefOid`
     shows `MERGED`. The branch's tip must be that `headRefOid`. If the branch has commits that the
     pull request does not have, stop and tell the user.
  2. Leave the worktree. The shell moves to the main folder. To leave a worktree that Claude Code
     made, use Claude Code's own tool.
  3. Remove the worktree: `git worktree remove .claude/worktrees/<name>`. Its build output goes
     with it. The installed plugins and the installed layer are copies, so they stay (steps 4 and
     5d). If git refuses because of changed or new files, do not remove the worktree. Tell the user
     which files.
  4. Delete the branch: `git branch -D <name>`. GitHub squashes each pull request into one commit
     on `main`. Thus, git does not count the branch as merged, and `git branch -d` refuses.
  5. Run `git fetch origin --prune`. The repo's GitHub setting "Automatically delete head branches"
     is on. Thus, GitHub deletes the pull request's branch at the merge. Each fetch keeps a local
     copy of the branch, the remote-tracking branch `origin/<name>`. The copy stays after GitHub
     deletes the branch, until a fetch with `--prune` deletes it.
  6. Bring the local `main` up. If `main` is checked out in the main folder, and that folder's
     tracked files have no changes, run `git -C <main folder> merge --ff-only origin/main`. If not,
     do not change it.

  Then tell the user what you removed, and each item that you did not remove, with the reason.
