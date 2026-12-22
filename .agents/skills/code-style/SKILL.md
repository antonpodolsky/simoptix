---
name: code-style
description: How SimOptix's code looks (C++, HLSL, Python, CMake, batch and PowerShell). The formatters that set the layout (clang-format, ruff), and the rules that the formatters cannot apply: paragraphs, names (also of the parts, the files and the programs), comments and tests. With examples from the repo. Use this skill when you write, change or review code.
---

# How SimOptix's code looks

Use this skill when you write, change or review code. `.agents\skills\dev\reference\terms.md`
contains the repo's terms.

The goal is code with the structure of a document. A reader sees the shape first: paragraphs,
descriptive names, and comments only where the code is not clear without them.

## The formatters

Two standard formatters set the layout. Before you commit, run them on each file that you change.
Do not change by hand the layout that the formatters set.
`.agents\skills\dev\reference\build.md` explains how to install them.

| Language | Formatter | Settings | Format | Check |
|---|---|---|---|---|
| C++, HLSL | clang-format | `.clang-format` | `clang-format -i <files>` | `clang-format --dry-run --Werror <files>` |
| Python | ruff | `ruff.toml` | `ruff format <files>` | `ruff format --check` |

The formatters run only on the project's files, not on `third_party\`. This PowerShell command lists
all of the project's C++ and HLSL files: `git ls-files -- '*.cpp' '*.h' '*.hlsli' ':!third_party'`.

The formatters set:
- 110 columns, and four spaces for each level of indent
- attached braces, and braces on each control statement
- an indent for namespace bodies, and no comment after the closing brace
- one argument on each line when a call does not fit on one line
- the `*` and the `&` attached to the type (`const Quat& q`)
- the include order:
  1. the header with the same name as the file
  2. `<windows.h>`
  3. other `.h` headers in angle brackets
  4. the standard library
  5. the project's headers
- the layout of Python, with the defaults of ruff (double quotes)

Do these items by hand, because the formatters do not do them:
- **A braced list that does not fit on one line** gets a comma after its last item. Then
  clang-format puts one item on each line.
- **A checked call that does not fit on one line with its check** goes into its own statement
  (refer to the `D3D11CreateDevice` example in "Paragraphs").
- **The formatters do not format HLSL in a C++ raw string.** Format it as in `warp.hlsli`.
- **CMake files, batch files and PowerShell files** have no formatter (refer to "CMake, batch
  and PowerShell files").

## Paragraphs

The formatter cannot see which statements belong together. Write code in paragraphs.

- **Group statements by step.** A paragraph is one step of the function. Examples are the step that
  reads the settings, the step that makes the device and the step that writes one line of the log.
  Select the statements that belong together. Do not put unrelated kinds of statement into one
  paragraph only because they are adjacent.
- **A blank line before and after each multi-line statement:** a control statement with its block,
  a wrapped call, a lambda, a braced list. Do not put a blank line at the start or the end of a
  block. Do not put a blank line before the part that continues the statement (`else`, `catch`).
- **Each guard clause is its own block.** A guard clause is a condition that exits the function
  early. Its braces and its body are on their own lines, with a blank line after them. The next
  step starts its own paragraph.
- **A comment that starts a paragraph** is immediately above the first statement of the paragraph.
  The blank line is above the comment. In a list of declarations, a comment on one declaration
  needs no blank line above it. Put the blank line between the groups of declarations.
- **A `return` after other steps** is its own paragraph.
- The same rules apply to Python, CMake, batch and PowerShell.

Good (`PimaxSource::Start`):

```cpp
    if (!arrival_) {
        *error = "no arrival timing set (PimaxSource::SetArrivalTiming)";
        return false;
    }

    if (!session_.Open(error)) {
        return false;
    }

    poses_.SetPeriod(session_.Period());
```

Bad: the declarations, the guards and a loop of three different steps are together in one
paragraph, with names of one letter.

```cpp
    char path[MAX_PATH] = {};
    if (!GetEnvironmentVariableA("SIMOPTIX_FAKE_PVR_SCENARIO", path, MAX_PATH)) return;
    FILE* f = nullptr;
    if (fopen_s(&f, path, "r") != 0 || !f) return;
    char line[512];
    std::map<std::string, std::string> kv;
    while (fgets(line, sizeof(line), f)) {
```

Good (`fake_pvr::Config::Load`):

```cpp
    char path[MAX_PATH] = {};

    if (!GetEnvironmentVariableA("SIMOPTIX_FAKE_PVR_SCENARIO", path, MAX_PATH)) {
        return;
    }

    FILE* file = nullptr;

    if (fopen_s(&file, path, "r") != 0 || !file) {
        return;
    }

    std::map<std::string, std::string> values;
    char line[512];

    while (fgets(line, sizeof(line), file)) {
```

Bad: the call that does the work is in a wrapped condition, where it is not easy to see. The
`return` does two tasks at the same time.

```cpp
    if (FAILED(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0,
                                 D3D11_SDK_VERSION, &device_, nullptr, &context_))) {
        return false;
    }
    ...
    D3D11_QUERY_DESC queryDesc = {D3D11_QUERY_EVENT, 0};
    return image_.Init(device_.Get(), thumbTiles_ > 0) && SUCCEEDED(device_->CreateQuery(&queryDesc, &done_));
```

Good (`fake_pvr::Headset::CreateDevice`):

```cpp
    const HRESULT hr = D3D11CreateDevice(
        adapter.Get(),
        D3D_DRIVER_TYPE_UNKNOWN,
        nullptr,
        0,
        nullptr,
        0,
        D3D11_SDK_VERSION,
        &device_,
        nullptr,
        &context_
    );

    if (FAILED(hr)) {
        return false;
    }
    ...
    if (!image_.Init(device_.Get(), thumbTiles_ > 0)) {
        return false;
    }

    const D3D11_QUERY_DESC queryDesc = {D3D11_QUERY_EVENT, 0};

    if (FAILED(device_->CreateQuery(&queryDesc, &done_))) {
        return false;
    }

    return true;
```

## Names

Names in the code have these forms.

| Item | Form | Example |
|---|---|---|
| Types, functions, methods | `PascalCase` | `PimaxSource`, `Report()` |
| GoogleTest tests ("Tests", below) | `PascalCase`, with underscores between the parts | `ShouldLogRefusedHandshake_WhenDebugIsOff` |
| Variables, parameters, struct fields | `camelCase` | `lastPoseSample`, `frame.serial` |
| Private and protected data members | `camelCase_` | `running_`, `stages_` |
| Constants and enumerators | `kName` | `kIdleAfter`, `kStopped` |
| Mutable variable in the anonymous namespace of a file | `g_camelCase` | `g_headset` |
| Namespaces, files, folders | `lower_snake_case` | `pipeline_replay`, `pimax_source.cpp` |

- **The name of a variable or a type describes what it is. The name of a function describes what
  it does.** The name of a function that changes something starts with a verb
  (`Reset`, `Publish`). The name of a predicate is a question (`IsOpen`, `HasSignal`).
- **A number with a unit has the unit in its name,** for example `kIdleWaitMs`, `maxPoseErrorRmsDeg`
  and `slowestLowerKmh`. The unit is optional for a time in seconds, a distance in metres and a speed
  in metres per second, and when the type defines the unit. Thus a name without a unit means one of
  these.
- **Use short names only where they are a convention:**
  - `t` for a time, and `dt`
  - `q` for a quaternion, `v` and `w` for vectors, and `x`, `y` and `z`
  - `i`, `j`, `k` and `n` for loops and indexes
  - `hr` for an `HRESULT`, and `r` for an `XrResult`
  - `a` and `b` for the two operands of a sort's comparison, or of a function whose result stays the
    same when they change places
  - other short names that are a convention
- **Do not use other short names, or abbreviations that a new contributor does not know.** Use a
  readable name. For example, the two keys that a value is interpolated between are `fromKey` and
  `toKey`, not `a` and `b`. A fraction is `fraction`, not `u`.
- **Do not use prefixes for types or scope** (`m_`, `s_`, `p`), except `g_` (refer to the table).
- **Do not change the names that an external API or standard sets:**
  - an export that OBS or OpenXR looks for (`obs_module_load`)
  - the types and callbacks of an SDK
  - HLSL entry points
  - a container that has the interface of a standard container (`Trail` in
    `src\overlays\gmeter\meter_view.h`: `push_back`, `pop_front`, `size`)
- **When you rename an item, change each use of the name.** Also change the build lists.

The repo has one naming convention, everywhere. Check each new name against it, and rename each name
that breaks it (dev skill, "Consistency comes first").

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
  capitals (`SIMOPTIX_VR_MIRROR_TRACE`).
  - The names of the files and folders that the plugins and the layer write under
    `%LOCALAPPDATA%\simoptix\` are an exception: they have no `simoptix_`, and a hyphen can come
    before a number. `src\shared\local_files.*` sets the name of each file that is kept to
    `<kind>_<date>_<time>`, then the writer's own ending (`trace_<date>_<time>_ticks.csv`). A trace
    or a recorded lap is several files with one such name, and they count as one. When an earlier
    name of the same kind has the same date and time, to the second, the new name has `-<number>`
    after the time: `-2` for the second such name, `-3` for the third, and so on. The crash dumps
    and the layer's logs go into `%LOCALAPPDATA%\simoptix\` itself, the traces and the full
    telemetry into its `traces\` folder, the recorded laps into
    `%LOCALAPPDATA%\simoptix\recorded_laps\` and the corner references into
    `%LOCALAPPDATA%\simoptix\references\`. `src\shared\local_files.*` deletes the oldest of each of
    these kinds and keeps the newest 10, or only the newest recorded lap. Corner references are
    different: the name has the car and the track in place of the date and the time, and no corner
    reference is deleted (`src\shared\telemetry\README.md`, "The data that each user reads", "The corner
    reference"). To add a new kind of file, add it to `src\shared\local_files.*`.
  - The voice model's files are also an exception. The speech program downloads them into
    `%LOCALAPPDATA%\simoptix\speech\kokoro_v1_0\`, and they keep the model's own names (`model.onnx`,
    `voices.bin`), also on their GitHub release. The folder has the model's name and version, so that a
    new model goes into a new folder.
  - The notes file beside a recording is also an exception: its name is the recording's name with
    `.simoptix.txt` in place of the extension.
  - The files on a GitHub Release of SimOptix are also an exception: `SimOptixSetup-<version>.exe`,
    `SimOptixOBSPlugins-<version>.zip` and `SimOptixOpenXRLayer-<version>.zip`. Their names have the
    usual form of the downloads of Windows programs (`OculusSetup.exe`, `SimHubSetup_<version>.exe`),
    so people who download them know what each file is. The files in them keep their names
    (`simoptix_setup.exe`, the plugins' DLLs, the layer's DLL, the speech program and its files).
  - The DLLs of sherpa-onnx and ONNX Runtime, which the speech program loads, keep their own names
    (`sherpa-onnx-c-api.dll`, `onnxruntime.dll`).
- **The name that OBS shows is "SimOptix: <what>", and it agrees with the id.**
  `simoptix_pimax_mirror` is "SimOptix: Pimax Mirror", `simoptix_openxr_mirror` is "SimOptix: OpenXR
  Mirror", and `simoptix_gmeter_overlay` is "SimOptix: G-Meter Overlay".
- **The words for the items** are in the dev skill ("Words"): frame, image, view, drawn pose,
  Look-ahead, pipeline replay, the stabilization settings and "mirror".
- **Exceptions that external rules set:**
  - the OpenXR layer's name (`XR_APILAYER_SIMOPTIX_frame_source`). OpenXR requires the
    `XR_APILAYER_<VENDOR>_` form.
  - OBS's own names (`obs-studio`, `obs64.exe`)
  - the skills' folders and names (`code-style`). The Agent Skills format requires lower case and
    hyphens.
  - the names that the layer and VR Mirror both open (`openxr_share.h`). An installed layer and a
    newer VR Mirror must find each other, so the event for a new image keeps its name
    (`SimOptix.OpenXR.FrameSource.NewPicture`).

## Comments

- **A comment contains the information that the code cannot show.** This information is the reason
  for the code, a unit or a convention (m/s², degrees, performance-counter seconds, axis
  directions), a measured reason, or a trap.
- **No boilerplate.** Do not write a comment that labels a group of statements. Do not write a
  comment that only repeats the name of a function, or that describes the next lines. The name and
  the parameters of a function explain it. If a reader can understand a function only with a
  comment, correct the function.
- **Each header starts with a comment** after its copyright lines. The comment describes what the
  file is, and what the file does not know about, by design (refer to
  `src\vr_mirror\core\pipeline\pipeline.h`). A `.cpp` file with a header of the same name has no such
  comment. The main file of a program, and a `.cpp` file with no header, have the full comment.
- **A comment on a member that belongs to one thread states the thread:** `// graphics thread`.
- **Full sentences above code** start with a capital letter and end with a full stop. A trailing
  comment is a phrase in lowercase.
- **Use only line comments.** Use a block comment only for the name of an unused parameter
  (`/*prefix*/`).
- **No commented-out code.** Git keeps it.
- **A comment uses the exact verb** (writing skill, "Exact verbs"): "returns the path", not "gives
  the path".
- **Comments, help text and test data are public text** (public-text skill,
  `.agents\skills\public-text\SKILL.md`).
- **When you move code, do not change the words of its comments.** When you change code, update the
  comment above it in the same commit.

## Tests

A reader must find the tests at once, and see from a test alone what it checks. These rules are for
the GoogleTest tests. The rules for bodies and comments also apply to the pytest tests, whose names have
a form of their own (below).

- **A test's name starts with `Should` and states what must be true:**
  `ShouldLogRefusedHandshake_WhenDebugIsOff`, not `Layer` or `NoDebug`.
  - Underscores separate the parts of the name, where that makes it easier to read. Each part is a short
    phrase in `PascalCase`. A name can also have one part (`ShouldCorrectSoundLag`).
  - Do not start or end a name with an underscore, and do not write two in a row. GoogleTest's
    documentation advises against underscores in names, because some names then clash. With this rule and
    the next one, they don't.
- **A fixture's name is the subject,** and ends with `Test` (`LayerLogTest`). It has no underscore,
  because GoogleTest joins the fixture's name and the test's name with an underscore.
- **A pytest test's name is in `snake_case`, with the subject first:** `test_<subject>_should_<behaviour>`,
  for example `test_check_shell_command_should_block`.
- **A test has no comment that describes what it checks.** Its name and its body show it. A comment in
  a test contains only a reason that the code cannot show, for example why a limit has its value. Only
  the file's first comment describes the tests: a few lines about all of them, and how to run them or
  which doc describes it.
- **A file whose name ends with `_test.cpp` contains only tests** and their limits. There are two
  exceptions. `openxr_headset_test.cpp` is a part of the OpenXR source and not a test program.
  `pvr_layout_test.cpp` also has the checks that the compiler makes (`static_assert`). A fixture that
  adds nothing to its base class can also be in the file
  (`class OpenXrScenarioTest : public ScenarioTest {};`). The other code of a test program is in files with
  these names:
  - `<subject>_fixture.*`: the setup and the run
  - `<subject>_expect.*`: the `Expect` functions
  - `<subject>_<part>.*`: each other part, for example `auto_sync_log.*`
  - `main` has a file of its own, for example `obs_test_main.cpp`. A program without options of its own
    uses GoogleTest's `main` instead (`gtest_main.cc`, in its `add_executable`).
- **A test's body has three parts, in this order:** the setup, the run, and the expectations. A long
  setup can have more than one paragraph. The test sets each setting by name, in a struct
  (`setup.debug = false;`), not as a row of unnamed arguments.
- **Only the test and the functions with a name that starts with `Expect` check a result.** Such a
  function checks one behaviour, which its name states, and the test calls it directly. An `Expect`
  function does not call another `Expect` function from a header. It can call a helper in its own `.cpp`
  file.
- **An `Expect` function only reads the results of the run:** what the run returned, and the files
  that it left. It does not change a file, an environment variable or a setting, because the
  expectations after it would then check something else. A step that the check needs first, for
  example loading a file with the plugin's own code, belongs to the run.
- **The tests have their own copy of each log text that they look for.** A test must fail when the
  plugin's text changes by mistake, and it cannot if it uses the plugin's constant. Each text has
  one copy for all the tests that look for it, in a header, for example `src\shared\e2e\obs_names.h` or
  `coach_log.h`. Code that writes a log in place of the plugin, as the coach scripts test does,
  calls the plugin's function for the text (`CornerText`).
- **A run returns its results, and an error when one of its steps failed.** The test fails at that error
  (`ASSERT_EQ(files.error, "");`). `SetUp` can also stop a test, when the PC is not ready for it.
- **A test has no `if` that selects what it checks.** Write two tests instead. The exception is a
  `GTEST_SKIP()` when the PC does not have what the test needs.
- **Use a `TEST_P` only for tests that differ in nothing but their data,** for example the replays.
  Their setup and their expectations are the same. Each test's name ends with the name of its data.
- **A test checks one behaviour.** Write two tests for two behaviours that don't depend on each other.
  One slow run can have more than one expectation, when all of them are about the behaviour in the
  test's name.

Bad: the test's name does not state what must be true. The checks are in a function whose name does
not show that it checks, and unnamed arguments select them.

```cpp
    TEST_F(LocalFilesTest, OpenXrNoDebug) {
        OpenXrCase(obs_, repo_, out_, "openxr_no_debug", 0, false, false);
    }
```

Good (`local_files_test.cpp`):

```cpp
    TEST_F(LocalFilesTest, ShouldLogOnlyVersions_WithOpenXrGame_WhenDebugIsOff) {
        ObsRun setup;
        setup.sources = {kOpenXrMirror, kPerformanceOverlay};
        setup.debug = false;
        setup.holdMs = 8000;  // long enough for both sources to read the layer

        const RunFiles files = RunObsWithOpenXrGame(setup);

        ASSERT_EQ(files.error, "");
        ExpectBothSourcesReadTheLayer(files);
        ExpectOnlyVersionLogged(files, kVrMirror);
        ExpectOnlyVersionLogged(files, kOverlays);
        ExpectNoTrace(files);
        ExpectNoLayerLog(files);
    }
```

## Other rules for C++

- **`#pragma once`** in each header. A header includes the header of each type and function
  that it uses. It forward-declares a type that it uses only through a pointer or a reference.
- **The path in a project include:**
  - Include a header of a different folder with a path from `src\` (`#include "shared/log.h"`,
    `#include "vr_mirror/frame_sources/pimax/pimax_source.h"`).
  - In core and its hosts, include core's headers with a path from `src\vr_mirror\core\`
    (`#include "common/rot.h"`, `#include "pipeline/4_smoothing/smoothing.h"`).
  - In `src\shared\`, in core, and in the Pimax and the demo source, include a header of the same
    folder with its path too, as the two items above describe. In all other folders (the OpenXR layer,
    the plugins, the mirror app and the tests), include it with only its file name.
  - Only the `.rc` files include a file with a path from the repo's root: the version's resource
    (`#include "tools/build/version_info.rc"`).

  Each target that uses core adds `src\` (`SIMOPTIX_SRC` in CMake) and `src\vr_mirror\core\` to its
  include folders (its `CMakeLists.txt`). If the order of an include is important, a comment above it
  explains the reason.
- **`using namespace`** only in a `.cpp` file, and only for the namespace of its own part.
- **`#define`** only where an SDK requires it (`XR_NO_PROTOTYPES`, `NOMINMAX`).
- **Casts:** use the named casts. Use `static_cast` for numbers and enums
  (`static_cast<double>(f.QuadPart)`), and `reinterpret_cast` for pointers. Do not use C-style casts
  (`(int)x`) or functional casts (`int(x)`).
- **Literals:** use `nullptr`, not `NULL`. Use `0.5f` for a float.
- **One declaration of a pointer or a reference on each line.** Variables of one type that are not
  pointers or references can share a line when they belong together
  (`double lastStep_ = 0, lastUpdate_ = 0;`).

## Python

These rules are for the scripts in `src\vr_mirror\recording_analysis\`, in `.agents\skills\` and in all
other tools. The scripts run as `python -I script.py`.

- **Names follow PEP 8:** functions, methods, variables and parameters in `snake_case`, classes in
  `PascalCase`, constants in `UPPER_SNAKE_CASE`. The rules for short names (refer to "Names") also
  apply.
- **Each file** starts with the two copyright lines as `#` comments, and a module docstring. The
  docstring describes the script and explains how to run it.
- **Imports** are in three groups, with a blank line between the groups: the standard library, third
  party (`numpy`), the repo's modules. A script that imports modules from its own folder puts
  the `sys.path.insert` immediately above these imports.

## CMake, batch and PowerShell files

- **CMake files** (`CMakeLists.txt`, `*.cmake`) start with the copyright lines as `#` comments, and
  a comment that describes what the file builds or does.
  - Commands, functions, targets and the variables of one file are in `snake_case`
    (`add_library`, `simoptix_resource`, `core_common`). The repo's own functions start with
    `simoptix_`. Cache variables, the variables of a `-D` option, the variables that other files
    read and the keywords of a command are in `UPPER_SNAKE_CASE` (`LMU_SDK`, `SIMOPTIX_ROOT`,
    `PRIVATE`).
  - Each target sets its own flags with the `target_*` commands, in the `CMakeLists.txt` of its
    part. Only the root `CMakeLists.txt` sets flags for all targets.
  - Indent by four spaces. When a call does not fit on one line, put its arguments on the next
    lines. Put the `)` on a line of its own. Keep each line shorter than 110 columns.
  - Put a blank line before and after each call that takes more than one line ("Paragraphs", above).
- **Batch files** (`install.bat`) start with `@echo off`, the copyright lines as `rem`, and a `rem`
  paragraph that describes what the file does. A command that can fail ends with `|| exit /b 1`.
  Break a long command with `^`. Indent each continuation line by three spaces. Keep each line
  shorter than 110 columns.
- **PowerShell scripts** start with the copyright lines as `#` comments, and a comment that describes
  the script. A script that changes a system sets `$ErrorActionPreference = 'Stop'`. Variables are
  `camelCase`. Put the body of `if`, `foreach`, `try` and `catch` on its own lines, indented by four
  spaces. Keep each line shorter than 110 columns.
