# SimOptix Setup

SimOptix Setup, `simoptix_setup.exe`, installs and removes VR Mirror, Overlays and the OpenXR API
layer, and shows what is installed. It is one file that carries all three inside it, and needs nothing
beside it. As part of Overlays, it also installs `simoptix_speech.exe`, the program that speaks the Coach
Overlay's lines (`src\overlays\speech\README.md`).

## Installing and removing

- Each row's buttons change that part alone. **Install all** (or **Update all**, once anything is
  installed) and **Uninstall all** change every part that needs it. They work only when none of those
  parts is blocked, so "all" always means all.
- **Install**, **Update** and **Repair** all install the part from setup. **Uninstall** removes
  everything of the part, from every place below. **Uninstall all** asks first.
- Windows asks for administrator rights when setup starts, because the layer goes into
  `C:\Program Files` and the registry for every user.
- Close OBS to change the plugins. To change the layer, close the VR games and apps that use OpenXR.
  While a program has the installed layer loaded, setup doesn't change the layer, and says why.
- Before it installs a layer that isn't signed with a certificate Windows trusts, setup asks first.
  Easy Anti-Cheat refuses such a layer: while it is installed, LMU started the usual way shows Easy
  Anti-Cheat's "Untrusted system file" warning, and online play is disabled. In LMU, such a layer works
  only when the game is started without Easy Anti-Cheat. The question's default answer is **Don't
  install**.
- **While a change runs,** the band shows the name of the part being changed and fills a bar, one step
  per part. Each row in the change says "Waiting", then turns a spinner with "Installing…" (or
  "Updating…", "Repairing…", "Uninstalling…"), then shows a tick with "Installed" (and so on), or
  "Failed". Every button waits until it ends, Close and the window's close box too, because a change
  can't stop halfway. The results stay 3 s, then the buttons come back.
- A message comes up only when something failed, with the reason.

## Where the parts go

| Part | Where |
|---|---|
| VR Mirror | `C:\ProgramData\obs-studio\plugins\simoptix_vr_mirror\`: the DLL, and in a folder named data `manifest.json` with the plugin's name and version and the sources' icons in `icons\` |
| Overlays | `C:\ProgramData\obs-studio\plugins\simoptix_overlays\`, the same way. Also `simoptix_speech.exe`, with the files that it needs, in `speech\` in the folder named data |
| OpenXR layer | The DLL and its manifest in `C:\Program Files\simoptix\openxr_frame_source\`, registered in `HKEY_LOCAL_MACHINE\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit` with the value 0 (on) |
| Setup's own copy | `C:\Program Files\simoptix\simoptix_setup.exe`, while anything is installed |

- **The plugins' folders depend on the OBS version.** OBS 32 and earlier load a plugin's DLL from its
  `bin\64bit\` folder. OBS 33 and later load it from the plugin's folder itself. Both read
  `manifest.json` from the folder named data. They flag a DLL in `bin\64bit\` as "Legacy", and OBS 34 won't load it. Setup installs into
  the folders of the OBS it finds, and removes the copy in the other folders. Only OBS 32.2.2 has been
  tried.
- **The voice model** is not in setup. `simoptix_speech.exe` downloads it to
  `%LOCALAPPDATA%\simoptix\speech\` when a user first selects a voice. **Uninstall** of Overlays removes
  the copy of the user who runs setup. Another user's copy stays.
- **The layer goes where `src\vr_mirror\frame_sources\openxr\install.ps1` puts it.** Each one replaces and
  removes what the other installed. Installing also removes other registrations of the same layer,
  because OpenXR would otherwise find it twice.

## Windows' list of installed apps

While any part is installed, SimOptix is listed in Windows' Settings, under Apps, Installed apps, with
setup's version. Its **Uninstall** removes all three parts and the listing. It runs setup's own copy in
`C:\Program Files\simoptix`, which copies itself to the temporary folder to do the work, because a
running program can't delete its own file. Windows deletes that temporary copy at the next restart.

## Files

| File | What |
|---|---|
| `setup_main.cpp` | Starts setup: the window, or the removal with `/uninstall` |
| `setup_window.cpp` | The window: what its buttons do, and when it reads the PC again |
| `setup_controls.cpp` | The window's buttons: placed, labelled, shown and enabled for what the window shows |
| `setup_run.cpp` | Runs a change on a thread of its own, so the window keeps drawing its progress |
| `setup_progress.cpp` | What the window shows of a change while it runs: each row's state, the bar, the spinner |
| `setup_look.cpp` | Where everything in the window goes, and its drawing, but the buttons |
| `setup_buttons.cpp` | The buttons' look: real Windows buttons, drawn by setup in each state |
| `setup_dialog.cpp` | A question in setup's own look: the band, the reasons, two buttons |
| `setup_questions.cpp` | The two questions' words: before an unsigned layer, and before Uninstall all |
| `setup_theme.cpp` | The design in numbers: colours, sizes, fonts, and the title bar's colour |
| `setup_draw.cpp` | Smooth shapes and icons, with GDI+: the parts' glyphs, the marks, the spinner |
| `setup_gdi.h` | Owners of what GDI hands out, and the canvas that drawing goes on |
| `setup_status.cpp` | Which buttons each row shows, and whether a part can be changed now |
| `setup_probe.cpp` | Reads what is installed, the layer's registrations, OBS, and whether a program has the installed layer loaded |
| `setup_install.cpp` | Installs and removes each part, and keeps the entry in Windows' installed apps |
| `setup_uninstall.cpp` | The removal of everything that Windows' installed apps start |
| `setup_places.cpp` | Where each part goes, and the registry keys |
| `setup_parts.h` | The three parts, their DLLs, manifests and data files, and the resources that carry them |
| `setup_version.h` | Setup's own version, from the build |
| `setup_facts.h` | What setup found on the PC, as plain data |
| `setup_payload.cpp` | The files inside the exe: finding, comparing and writing them |
| `setup_signature.cpp` | A file's code signature, by Windows' own check |
| `setup_registry.cpp`, `setup_system.cpp` | The registry, folders, processes, whether a program has a file loaded, and the versions of OBS and of installed files |
| `setup.rc` | Puts these into the exe: the two plugins and the layer with their manifests, and `simoptix_speech.exe` with its files. Also adds the exe's icon and version resource |
| `make_icon.ps1` | Writes setup's icon, a placeholder logo, for each build |
| `setup.manifest` | Administrator rights, sharp text at any display scale, and Windows' current controls |
| `CMakeLists.txt` | Builds setup, after both plugins, `simoptix_speech.exe` and the layer |
| `check_layer.ps1` | After the build, warns when the layer in setup has no valid signature or a different version |
