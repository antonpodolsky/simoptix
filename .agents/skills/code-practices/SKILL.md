---
name: code-practices
description: Rules for writing SimOptix's code, to keep the code correct. Functions, parameters, const, ownership and RAII, error handling across C APIs, threads, logging, libobs and Python scripts, with examples from the repo. Use this skill when you write, change or review code.
---

# Writing SimOptix's code

Use this skill when you write, change or review code. `.agents\skills\dev\reference\terms.md`
contains the repo's terms (frame source, stage, host, core).

The goal is code that does one task at a time and owns the resources that it opens. The goal is also
that a failure of the code cannot crash OBS or the game. The examples are from this repo.

## Functions

- **One task for each function.** When a function is not easy to understand, split it. Do not split
  a function only because of its number of lines. At approximately 60 lines or 4 levels of nesting,
  examine the function. This number is not a rule. The paragraphs of a long function show where to
  split it. A paragraph that starts with a comment is the first paragraph to examine for a new
  function.
- **A split changes no output.** This rule applies to a split and to all other changes that must not
  change the behavior. Build all targets. The build must show no new warnings. Compare the output of
  `pipeline_replay --golden` byte for byte before and after the change. The dev skill instructs this
  for a refactor ("Keep every stage swappable").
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
  function writes the reason into `std::string* error`.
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
  | Win32 handle (event, file mapping, process, timer) | `UniqueHandle` (`shared\unique_handle.h`) |
  | Mapped view of a file mapping | `MappedView<T>` (the same header) |

- **A raw pointer does not own.** A function with a raw pointer parameter or a reference parameter
  does not keep the pointer or the reference, and does not free the object. Ownership moves only as a
  `std::unique_ptr`.
- **A pointer that goes through a C API as `void*`** (the data of an OBS source): `create` makes it
  with `std::make_unique` and releases the ownership with `release()`. `destroy` puts it back into a
  `unique_ptr`. `destroy` is the only function that frees it (`vr_mirror\obs_plugin\plugin.cpp`).
- **Do not use `new` or `delete` for other objects.** The exception is an object that the code must
  not destroy before the process exits (`static Reader* reader = new Reader();`). A comment explains the
  reason: the object must not be destroyed while a DLL unloads.
- **Do not use `malloc` or `free`.**
- **A Win32 call that writes a handle** (`DuplicateHandle`) writes it into
  `UniqueHandle::Receive()`.
- **These handles do not use `UniqueHandle`, on purpose, and a comment in the code explains this:**
  - A handle that the code transfers or closes in the same function (the process handles of a
    program that the e2e runner starts and terminates).
  - The file mapping that stays open for the lifetime of the process (`shared\shared_memory.cpp`).
- **A class with RAII members declares no copy operations, no move operations and no destructor**
  (the rule of zero). A class that owns a thread or a handle and declares a destructor deletes its
  copy operations.
- **Do not use global variables.** The exception is file-local variables in an anonymous namespace
  (dev skill, "Small interfaces").

## Error handling across C APIs

- **Check each call that can fail.** Use `FAILED(hr)` for an `HRESULT` and `XR_FAILED(r)` for an
  `XrResult`. Check the result of each Win32 call that returns a handle or a `BOOL`. Check each
  pointer that a C API returns. When a call fails, the code continues on the failure path. If the code
  skips the result of a call on purpose, cast the call to `(void)`. Add a comment that explains the
  reason.
- **Log a failure one time,** where the code first finds it. Include the name of the call and its
  error code. Do not log it again on each frame (refer to "Logging").
- **Report a failure to the caller with a return value:** a `bool` with `std::string* error`, or a
  struct. The code does not use exceptions for control flow.
- **No exception goes across a C API or a thread.** The outermost function of each of these catches
  all exceptions, logs the failure and returns without an exception:
  - the entry point of a thread
  - an OBS callback
  - an OpenXR layer function
  - a window procedure
  - an exported function
- **A callback that a C program calls runs its body through `Guarded`** (`shared\guarded.h`).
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
- **Write text with `snprintf` and the `sizeof` of the buffer.** Do not use `sprintf` or `strcpy`.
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
  clock and calls no Win32 or D3D function. Thus, `pipeline_replay` can drive it (dev skill, "Logic
  apart from I/O").

## Logging

SimOptix's logs are debug output, as the frame trace is.

- **Code logs through `CoreLog` and `CoreLogError`** (`shared\log.h`), never through `blog`
  directly. When OBS loads a plugin, the plugin passes two functions to `shared\log.h`, and these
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
- **A change to the logged lines gets a case or a check in the local files test,** with Debug on and
  with Debug off (dev skill, "Tests").

## libobs (OBS 32)

- **`gs_color4v` is an empty stub.** Use `gs_color` or effect parameters.
- **Immediate mode (`gs_render_start`) with vertex colours crashed OBS.** Use the plugin's own vertex
  buffer, and unbind it after you draw.
- **Do graphics work only on the graphics thread,** or in `obs_enter_graphics`.
- **The plugins can link only the functions in `shared\obs_lib\obs.def`.** Add each new function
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
