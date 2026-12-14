---
name: code-style
description: How SimOptix's code looks (C++, HLSL, Python, CMake, batch and PowerShell). The formatters that set the layout (clang-format, ruff), and the rules that the formatters cannot apply: paragraphs, names and comments. With examples from the repo. Use this skill when you write, change or review code.
---

# How SimOptix's code looks

Use this skill when you write, change or review code. `.agents\skills\dev\reference\terms.md`
contains the repo's terms.

The goal is code with the structure of a document. A reader sees the shape first: paragraphs,
descriptive names, and comments only where the code is not clear without them.

## The formatters

Two standard formatters set the layout. Before you commit, run them on each file that you change.
Do not change by hand the layout that the formatters set. Step 3 of the dev skill explains how
to install them.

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
  The blank line is above the comment.
- **A `return` after other steps** is its own paragraph.
- The same rules apply to Python.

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

Names in the code have these forms. For the names of parts, files and concepts, refer to the dev
skill ("1b. Names").

| Item | Form | Example |
|---|---|---|
| Types, functions, methods | `PascalCase` | `PimaxSource`, `Report()` |
| Variables, parameters, struct fields | `camelCase` | `lastPoseSample`, `frame.serial` |
| Private and protected data members | `camelCase_` | `running_`, `stages_` |
| Constants and enumerators | `kName` | `kIdleAfter`, `kStopped` |
| Mutable variable in the anonymous namespace of a file | `g_camelCase` | `g_headset` |
| Namespaces, files, folders | `lower_snake_case` | `pipeline_replay`, `pimax_source.cpp` |

- **The name of a variable or a type describes what it is. The name of a function describes what
  it does.** The name of a function that changes something starts with a verb
  (`Reset`, `Publish`). The name of a predicate is a question (`IsOpen`, `HasSignal`).
- **A number with a unit has the unit in its name,** unless the type defines the unit: `delayS`,
  `kIdleWaitMs`, `maxPoseErrorRmsDeg`. Times are in seconds, unless the name contains a different unit.
- **Use short names only where they are a convention:**
  - `t` for a time, and `dt`
  - `q` for a quaternion, `v` and `w` for vectors, and `x`, `y` and `z`
  - `i`, `j`, `k` and `n` for loops and indexes
  - `hr` for an `HRESULT`, and `r` for an `XrResult`
  - other short names that are a convention
- **Do not use other short names, or abbreviations that a new contributor does not know.** Use a
  readable name. For example, two keys are `fromKey` and `toKey`, not `a` and `b`. A
  fraction is `fraction`, not `u`.
- **Do not use prefixes for types or scope** (`m_`, `s_`, `p`), except `g_` (refer to the table).
- **Do not change the names that an external API or standard sets:**
  - an export that OBS or OpenXR looks for (`obs_module_load`)
  - the types and callbacks of an SDK
  - HLSL entry points
  - a container that has the interface of a standard container (`Trail` in
    `overlays\gmeter\meter_view.h`: `push_back`, `pop_front`, `size`)
- **When you rename an item, change each use of the name.** Also change the build lists.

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
  `vr_mirror\core\pipeline\pipeline.h`). A `.cpp` file with a header of the same name has no such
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

## Other rules for C++

- **`#pragma once`** in each header. A header includes the header of each type and function
  that it uses. It forward-declares a type that it uses only through a pointer or a reference.
- **Project includes follow the dev skill.** Include `shared\` and the frame sources with a path from
  the repo root. In core and its hosts, include with a path from `vr_mirror\core\`. In the same
  folder, include only the file name. If the order of an include is important, a comment above it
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

These rules are for the scripts in `vr_mirror\recording_analysis\`, in `.agents\skills\` and in all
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
- **Batch files** (`install.bat`) start with `@echo off`, the copyright lines as `rem`, and a `rem`
  paragraph that describes what the file does. A command that can fail ends with `|| exit /b 1`.
  Break a long command with `^`. Indent each continuation line by three spaces. Keep each line
  shorter than 110 columns.
- **PowerShell scripts** start with the copyright lines as `#` comments, and a comment that describes
  the script. A script that changes a system sets `$ErrorActionPreference = 'Stop'`. Variables are
  `camelCase`.
