---
name: code-practices
description: Rules for writing SimOptix's code, to keep the code correct. Code structure (the two plugins, the layers and their dependencies, logic apart from I/O), swappable pipeline stages, functions, parameters, const, ownership and RAII, error handling across C APIs, threads, logging, libobs and Python scripts, with examples from the repo. Use this skill when you write, change or review code.
---

# Writing SimOptix's code

Use this skill when you write, change or review code. `.agents\skills\dev\reference\terms.md`
contains the repo's terms (frame source, stage, host, core).

The goal is code in layers whose dependencies point inwards, with logic apart from input and output,
so that the tests can drive the logic and each method can be swapped. The goal is also code that does
one task at a time and owns the resources that it opens, and whose failures cannot crash OBS or the
game. The examples are from this repo.

## Code structure

- **Each part in its place.** The plugins, the OpenXR layer and the code that the plugins share are
  in `src\`. SimOptix Setup is in `setup\`, and the tools that belong to no single part are in
  `tools\`. The dev skill lists the folders and what belongs in each. Put a new tool or test for one
  part in that part's folder.
- **Two independent plugins.** VR Mirror (`src\vr_mirror\`) and Overlays (`src\overlays\`) each build,
  install and run alone.
  - Neither plugin includes the other's code. Neither loads or calls the other at run time.
  - The code that both need is in `src\shared\`, and each plugin compiles it in. This code includes the
    logging, the CPU counters, the crash dump, the thread that writes the frame trace and the full
    telemetry to disk (`src\shared\trace_writer.*`), the list of libobs functions and the game's
    telemetry.
  - At run time, the plugins share data only through two named memory blocks in the OBS process.
    The plugin that loads first creates each block, and the other plugin opens it. One block
    contains the output delay (`src\shared\shared_memory.h`, `src\shared\program_delay.h`). The other
    contains the game's telemetry (`src\shared\telemetry\telemetry_area.h`), which one reader reads for
    both plugins.
- **Layers, with dependencies that point inwards:**
  - `src\vr_mirror\core\` contains the logic that all VR Mirror hosts share. It does not know about OBS,
    windows, swap chains, the UI or where the frames come from. In core, the dependencies also point
    inwards:
    - `src\vr_mirror\core\common\` contains plain data and logic that all parts share. It includes only
      `common\`.
    - `src\vr_mirror\core\pipeline\` is the frame pipeline.
    - `src\vr_mirror\core\adapters\` is thin input and output glue (D3D, Windows). It can include the
      pipeline's interfaces. The pipeline never includes it.
  - The frame sources (`src\vr_mirror\frame_sources\`) supply the game's frames and head poses. They are
    thin input and output glue, as core's adapters are. They can include core, and core never
    includes them. The include path of each frame source starts at `src\`. Each frame source lists
    its own `.cpp` files (`pimax\CMakeLists.txt`). The OpenXR layer is a separate DLL in the game,
    and it includes no code of core.
  - The hosts (`src\vr_mirror\obs_plugin\`, `src\vr_mirror\mirror_app\`) are thin glue. They supply the D3D
    device, the render target, the settings storage, the UI, and the time to draw. The hosts include
    `src\vr_mirror\core\`, and core includes no host. A host includes no other host, and no includes are
    cyclic.
  - Telemetry (`src\shared\telemetry\`): game adapters (`src\shared\telemetry\games\`) send data to one
    reader in each OBS process. The reader computes data from the car's samples
    (`src\shared\telemetry\analyses\`). It sends the game's data and the computed data to:
    - the overlays (`src\overlays\gmeter\` and `src\overlays\coach\`, with `src\overlays\obs_plugin\` as
      their OBS module)
    - race auto-record (`src\vr_mirror\obs_plugin\race_auto_record\`)
    - auto sync (`src\vr_mirror\obs_plugin\auto_sync\`)
    - the lap recorder for the demo (`src\vr_mirror\obs_plugin\lap_recorder\`)
    - a VR Mirror source that is shown with Debug on. For it, the reader writes the full telemetry
      to a file

    Each of these users of the telemetry specifies the kinds of data that it reads. None of them
    computes data from the telemetry. A value that is computed from the car's samples goes in an
    analysis in `src\shared\telemetry\analyses\`, as computed data (dev skill, step 5e). Thus all users
    read the same values, and the reader computes them one time.
  - These are standalone programs: `src\vr_mirror\e2e\`, `src\overlays\e2e\`,
    `src\vr_mirror\recording_analysis\`, the fake LMU, the OpenXR layer's check program, the test game
    (`tools\test_game\`), SimOptix Setup (`setup\`) and the speech program (`src\overlays\speech\`). The
    test game includes only the layer's OpenXR declarations for Direct3D 11 (`openxr_d3d11.h`). Setup
    contains the plugins' and the layer's built DLLs and the built speech program, and includes none of
    their code.
  - The Coach Overlay starts the speech program and talks to it only through the program's standard
    input and output (`src\overlays\coach\speech_client.*`). The plugins never link sherpa-onnx or ONNX
    Runtime: OBS can have a different ONNX Runtime loaded, and sherpa-onnx's licence is compatible with
    version 3 of the GPL, not with version 2 (`THIRD_PARTY_NOTICES.md`).
  - In core and its hosts, includes are relative to core's root. Includes of `src\shared\` and the
    frame sources are relative to `src\` (code-style skill, "Other rules for C++").
- **The pipeline's folders** (`src\vr_mirror\core\pipeline\`):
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
- **The build lists.** `src\vr_mirror\core\CMakeLists.txt` lists core's `.cpp` files. Add a new `.cpp`
  file to the applicable list there. The `pipeline_sources` list makes the static library
  `pipeline`. It also makes `pipeline_md` for the OBS plugin, which links the C runtime as a DLL
  (`/MD`). `core_common` and `core_adapters` are source lists that each host compiles with its own
  flags. The pipeline contains only pure logic, so `pipeline_replay` can link it without the PVR or
  D3D libraries.
- **Logic apart from I/O.**
  - Logic is maths, filters, state machines, layout, formatting and decisions. It makes no D3D, OBS,
    PVR, Win32 or shared-memory calls. Time and inputs come in as parameters (no
    `QueryPerformanceCounter` in the logic). So the logic is deterministic and reusable, and
    the tools in `src\vr_mirror\e2e\`, mainly `pipeline_replay`, can drive it directly.
  - Adapters are thin and make no decisions. Examples are the PVR session, the reader of LMU's
    shared memory, OBS callbacks, D3D drawing and GDI+ text.
  - For example, the telemetry's G-force analysis is logic: it smooths the force, and keeps the
    highest values until a new driving session starts. The reader thread and the G-meter's OBS
    source are adapters.
- **One responsibility per file.**
  - A header's first comment describes what the file is, and what it does not know about, by design
    (code-style skill, "Comments").
  - A file that mixes responsibilities, or that is longer than about 500 lines, needs a split. Split
    it when a change adds a function to it: first split out the part that the function belongs to, in
    a separate commit. A change that adds no function needs no split.
- **Small interfaces.** Use plain structs for data. Use classes only where they hold state with
  rules.
- **Settings.**
  - VR Mirror's settings are in `src\vr_mirror\core\common\settings.h`, and `VisitSettings` goes
    through them.
  - A setting that only one host uses stays in that host.
  - The setting keys are saved in the users' scenes and configuration. When a key breaks the rules
    of the dev skill's "Consistency comes first", rename it all the same. No code reads the old key.
    A scene that was saved before the change keeps the default value for that setting.
- **Overlay size.** An overlay covers the same fraction of the canvas on each canvas size, and draws
  itself at the size that the canvas shows it at (`.agents\skills\dev\reference\overlays.md`,
  "Overlay size").

## Keep every stage swappable

It must be possible to replace each stage of the pipeline (`src\vr_mirror\core\pipeline\`) with a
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
  `pipeline_config.h`. `.agents\skills\dev\reference\pipeline.md` has the steps for each stage. If
  more must change, first fix the interface in a separate commit with identical output. Check this
  with `src\vr_mirror\e2e\pipeline_replay --golden`, byte for byte
  (`.agents\skills\dev\reference\e2e.md`, "Every output: `--golden` and the refactor guard"). Then
  add the method.
- **Try new methods before they become defaults.** Select them by configuration in
  `pipeline_replay` and e2e (never with test hooks), and measure them against the default. Change a
  default only when measurements show that the new method is better. Record the numbers. Record a
  method that lost as "Tried and dropped" in `.agents\skills\dev\findings\pipeline.md`, or in the
  part's findings file.
- **When a change affects a stage that breaks these rules,** tell the user. If the change depends on
  the stage's interface, first fix the interface.

## Functions

- **One task for each function.** When a function is not easy to understand, split it. Do not split
  a function only because of its number of lines. At approximately 60 lines or 4 levels of nesting,
  examine the function. This number is not a rule. The paragraphs of a long function show where to
  split it. A paragraph that starts with a comment is the first paragraph to examine for a new
  function.
- **A split changes no output.** This rule applies to a split and to all other changes that must not
  change the behavior. Build all targets. The build must show no new warnings. Compare the output of
  `pipeline_replay --golden` byte for byte before and after the change. "Keep every stage
  swappable" (above) instructs this for a refactor.
- **Code that two files need is one function.** Put the function in the file that both already use,
  or in a new file of the same part. Do not copy the code: two copies become different when only
  one of them changes. For example, the auto sync test, the performance overlay test and the coach test
  all call `SetUpObsTest` (`src\shared\e2e\obs_test_setup.*`). It checks that no program that would
  disturb the test runs, and makes the test's folder and its OBS.
- **Guard clauses first.** Use an early return for each case that stops the function. Then the main
  path is not nested. Do not write `else` after a `return`.

  ```cpp
  bool PimaxSource::Start(std::string* error) {
      if (!arrival_) {
          *error = "no arrival timing set (PimaxSource::SetArrivalTiming)";
          return false;
      }

      if (!session_.Open(error)) {
          return false;
      }

      ...
  ```
- **Parameters:**
  - Pass a number, a pointer or a small struct by value.
  - When the function only reads a larger object, pass the object by `const&`.
  - When the function changes an object, pass the object by `&`.
  - When the caller can skip a result, or the function writes a value, pass that result or value by
    pointer (`std::string* error`, `Quat* pose`).
  - A function with many outputs returns a struct, not many pointers. If a function has more than
    approximately 5 parameters, put them into a struct (`OutputRequest`).
  - If the function does not keep a `std::string` or a `std::vector`, do not pass it by value. If
    the function keeps it, pass it by value. Then move it.
- **A function that can fail returns `bool`.** If the caller can use the reason for the failure, the
  function writes the reason into `std::string* error`. When the cause is a failed Win32 or
  COM call, the reason contains the call's error code, for example `"... didn't start (error 2)"`.
- **Put short bodies in the header** (accessors, wrappers of one line). Put all other bodies in the
  `.cpp` file, in the sequence of the declarations.
- **Put file-local helpers in the anonymous namespace.** Do not make them `static` functions.
- **A lambda is a short local helper** (approximately 10 lines at most). The entry point of a thread
  is a lambda that calls one named member function and catches all exceptions (refer to "Error
  handling across C APIs").
- **A function reads its inputs from its parameters.** In C++ and in Python, a helper function does
  not read a local variable of `main()`. `main()` passes the variable to the helper as a parameter
  (`StepError(T, I, V, point, scale, moved)`).
- **A hot path does not allocate memory, acquire a blocking lock or make a blocking call.** A hot
  path is code that runs for each frame or each tick (dev skill, "The game and the Pimax compositor
  come first").

## Const-correctness

- **A local variable that does not change after its first value is `const`.** Use `const` for
  scalars, strings and the results of calls.

  ```cpp
  size_t len = strlen(message);          // bad: never changes
  const size_t len = strlen(message);    // good
  ```
- **A member function that does not change the object is `const`.**
- **A pointer parameter or a reference parameter that the function only reads is `const`.**
- **Do not put `const` on a by-value parameter** in a declaration. The `const` means nothing to the
  caller.
- **Use `constexpr` for values that are known at build time,** and `static constexpr` for the
  constants of a class.
- **A value that two places must agree on has one definition.** Make it a constant in the header that
  both include. This applies to file names, log texts, sizes and limits. The exception is a log text
  that a test looks for: the tests have their own copy (code-style skill, "Tests").

  ```cpp
  // local_files_run.h: the fixtures make files with this name, and the Expect functions look for it
  constexpr const wchar_t* kFullTelemetryName = L"full_telemetry";
  ```
- **Use `mutable` only for a lock or a cache,** and state which of the two in a comment.
- **Do not use `const_cast`.** Correct the type. Then `const_cast` is not necessary.
- **A variable that an API changes through a reference is not `const`.**
  `compare_exchange_strong(expected, ...)` writes to `expected`. Thus, `expected` is not `const`.

## Ownership and RAII

- **A resource has one owner, and the owner releases the resource.** The release is in a
  destructor. It is not at the end of a function that has early returns.
- **Use the type that releases the resource for you:**

  | Resource | Owner |
  |---|---|
  | Heap object | `std::unique_ptr` (`std::shared_ptr` only when each of two owners can outlive the other) |
  | COM object | `Microsoft::WRL::ComPtr` |
  | Lock | `std::lock_guard` or `std::unique_lock` |
  | Thread | a `std::thread` member, joined in `Stop` and in the destructor |
  | Win32 handle (event, file mapping, process, timer) | `UniqueHandle` (`src\shared\unique_handle.h`) |
  | Mapped view of a file mapping | `MappedView<T>` (the same header) |

- **A raw pointer does not own.** A function with a raw pointer parameter or a reference parameter
  does not keep the pointer or the reference, and does not free the object. Ownership moves only as a
  `std::unique_ptr`.
- **A pointer that goes through a C API as `void*`** (the data of an OBS source): `create` makes it
  with `std::make_unique` and releases the ownership with `release()`. `destroy` puts it back into a
  `unique_ptr`. `destroy` is the only function that frees it (`src\vr_mirror\obs_plugin\plugin.cpp`).
- **Do not use `new` or `delete` for other objects.** The exception is an object that the code must
  not destroy before the process exits (`static Reader* reader = new Reader();`). A comment explains the
  reason: the object must not be destroyed while a DLL unloads.
- **Do not use `malloc` or `free`.**
- **A Win32 call that writes a handle** (`DuplicateHandle`) writes it into
  `UniqueHandle::Receive()`.
- **These handles do not use `UniqueHandle`, on purpose, and a comment in the code explains this:**
  - The mutex of the OpenXR test lock (`src\shared\e2e\openxr_test_lock.cpp`). It stays open
    for the lifetime of the process. The function that opens it closes it only when another program
    holds the lock.
  - The job object that ends the programs that a test started when the test itself ends
    (`src\shared\e2e\child_processes.cpp`). It also stays open for the lifetime of the process.
  - The file mapping that stays open for the lifetime of the process (`src\shared\shared_memory.cpp`).
- **A class with RAII members declares no copy operations, no move operations and no destructor**
  (the rule of zero). A class that owns a thread or a handle and declares a destructor deletes its
  copy operations.
- **Do not use global variables.** The exception is file-local variables in an anonymous
  namespace.

## Error handling across C APIs

- **Check each call that can fail.** Use `FAILED(hr)` for an `HRESULT` and `XR_FAILED(r)` for an
  `XrResult`. Check the result of each Win32 call that returns a handle or a `BOOL`. Check each
  pointer that a C API returns. When a call fails, the code continues on the failure path. If the code
  skips the result of a call on purpose, cast the call to `(void)`. Add a comment that explains the
  reason.
- **Log a failure one time,** where the code first finds it. Include the name of the call and its
  error code. Do not log it again on each frame (refer to "Logging").
- **A message states only the cause that the code checked.** For each other cause, the message shows
  the error's own text. For example, when Windows reports a sharing violation, `installed_layer.ps1`
  (`src\vr_mirror\frame_sources\openxr\`) says that a program has the layer loaded. For all other errors,
  it shows Windows' own message.
- **Report a failure to the caller with a return value:** a `bool` with `std::string* error`, or a
  struct. The code does not use exceptions for control flow.
- **No exception goes across a C API or a thread.** The outermost function of each of these catches
  all exceptions, logs the failure and returns without an exception:
  - the entry point of a thread
  - an OBS callback
  - an OpenXR layer function
  - a window procedure
  - an exported function
- **A callback that a C program calls runs its body through `Guarded`** (`src\shared\guarded.h`).
  `Guarded` catches all exceptions, logs one time for each call site and returns the empty return
  value (no value, 0, `nullptr`, `false`).

  ```cpp
  void VideoTick(void* data, float) {
      Guarded("tick", [&] { ViewOf(data)->Tick(); });
  }
  ```
- **The entry point of a thread is a lambda with `try` and `catch (...)`.** The lambda captures the
  log gate flag of the thread that starts it, and logs the failure with `CoreLogError` (refer to
  "Logging"):

  ```cpp
  const std::atomic<bool>* logGate = CurrentLogGate();  // the new thread uses the same log gate flag
  thread_ = std::thread([this, logGate] {
      const ScopedLogGate gate(logGate);

      // An exception escaping a thread would end OBS on the spot; log it and stop copying.
      try {
          Run();
      } catch (...) {
          CoreLogError("copy thread stopped by an unexpected error");
      }
  });
  ```
- **Release the resources that the failed step acquired.** With owners (refer to "Ownership and
  RAII"), a failure path has no cleanup code.
- **Write text with `snprintf` and the `sizeof` of the buffer.** For wide text, use `swprintf` and
  `std::size(buffer)`, because `swprintf` counts characters and not bytes. Do not write the size as
  a number, as in `swprintf(stem, 128, ...)`, because the number can become different from the size in
  the buffer's declaration. Do not use `sprintf` or `strcpy`.
  Use `CoreLog` for log messages. Use `CoreLogError` for failures (refer to "Logging").
- **Sizes and counts are `size_t` or `uint64_t`.** Use an explicit cast for a comparison between
  signed and unsigned values, because `/W3` warns about it.

## Threads

- **A comment states the thread that owns each member** (code-style skill, "Comments").
- **Threads share data only through `std::atomic` or a mutex that a thread holds for a short
  time.** The game's and Pimax's threads, and OBS's render thread, do not wait for a
  lock. On these threads, try to acquire the lock. If a different thread holds the lock, skip the
  work (dev skill, "The game and the Pimax compositor come first").
- **`Start` starts the thread. `Stop` stops the thread and joins it.** It is safe to call `Stop` two
  times.
- **Logic gets the clock time and its inputs as parameters.** Logic that makes decisions reads no
  clock and calls no Win32 or D3D function. Thus, `pipeline_replay` can drive it (refer to "Code
  structure", "Logic apart from I/O").

## Logging

SimOptix's logs are debug output, as the frame trace is.

- **Code logs through `CoreLog` and `CoreLogError`** (`src\shared\log.h`), never through `blog`
  directly. When OBS loads a plugin, the plugin passes two functions to `src\shared\log.h`, and these
  functions write to OBS's log. One function writes `CoreLog`'s lines as info. The other function
  writes `CoreLogError`'s lines as warnings.
- **`CoreLog` writes a line only while the source that the code works for has Debug on.** Each
  thread can have a log gate flag. While the flag is false, `CoreLog` discards the thread's lines.
  Threads without a flag log all lines, for example the mirror app's, e2e's and the tools' threads.
  - At its start, each of a source's OBS callbacks sets the source's Debug setting as the thread's
    flag, with `ScopedLogGate`, because OBS calls all sources' callbacks on the same threads.
  - Code that starts a thread reads `CurrentLogGate()` before it starts the thread. At the start of
    its function, the thread sets the same flag with `ScopedLogGate` (refer to "Error handling across
    C APIs").
  - Code that works for more than one source logs while at least one of them has Debug on. The
    telemetry reader counts its users that have Debug on (`Telemetry::SetDebug`, called before
    `Telemetry::Acquire` and before `Telemetry::Release`). Audio sync calls `MirrorView::AnyDebug`.
    The OpenXR layer's log follows the `readerDebug` value that each reader writes into the layer's
    shared memory.
- **A failure goes through `CoreLogError`,** which writes it also while the flag is false, so a user
  without Debug still has a log line to report. A failure is a call that failed, or a file that the
  code could not read or write. A thread that an unexpected error stopped is also a failure (refer to
  "Error handling across C APIs").
- **Log a state change one time, never on each frame.** Numbers that the code collects over time go
  into the frame trace's 10 s stats as `#stats,` lines, not into OBS's log.
- **A change to the logged lines gets a test or an expectation** in the local files test, with Debug on
  and with Debug off. For the Coach Overlay's corners, zone passes, voice lines and voice samples, it is
  in the coach tests. For the speech program's reports, it is in the speech test (dev skill, "Tests").

## libobs (OBS 32)

- **`gs_color4v` is an empty stub.** Use `gs_color` or effect parameters.
- **Immediate mode (`gs_render_start`) with vertex colours crashed OBS.** Use the plugin's own vertex
  buffer, and unbind it after you draw.
- **Do graphics work only on the graphics thread,** or in `obs_enter_graphics`.
- **OBS calls a video source's `update` on the graphics thread,** before the source's tick. So `update`
  must not wait for a file, a thread or a program (dev skill, "The game and the Pimax compositor come
  first"). OBS calls `create` on the thread that makes the source.
- **OBS calls a property's "modified" callback when the user changes the property, and also each time
  that it creates the properties,** for example when the properties window opens, or after Undo while that
  window is open. After Cancel, and when it loads a scene, OBS calls only `update` or `create`.
- **To find out if the user changed a property, compare the value in the "modified" callback with the value
  in the first call.** OBS makes a new properties object each time, and calls the callback on it one time
  before the user can change anything (`OnListChanged` in `src\overlays\coach\coach_voice_setting.cpp`). Do
  not compare the value with the one that the source has. OBS only schedules `update` on the graphics
  thread and then calls the callback, so `update` can run before or after the callback.
- **The plugins can link only the functions in `src\shared\obs_lib\obs.def`.** Add each new function
  there.

## Python scripts

- **Do the work in functions.** The last lines of a script that you start as a program are the
  `__main__` guard and its call to `main()`. When code imports a module, the module runs only
  definitions and constants.

  ```python
  if __name__ == "__main__":
      sys.exit(main())
  ```
- **Do not use a bare `except:`, `from x import *`, or a default argument that is a list or a
  dict.**
- **Open files with `encoding="utf-8"`.** Paths come from arguments or `os.path.join`. Do not write
  a path that has a user name in it.
- **If a script rewrites files for a layout change, the syntax tree must not change.** Compare
  `ast.dump` of the source before and after the change.
