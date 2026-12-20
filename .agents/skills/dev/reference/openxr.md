# The OpenXR layer: build, check, sign, install, and the Easy Anti-Cheat test

Terms: `reference\terms.md`. What the layer is and does: `src\vr_mirror\frame_sources\openxr\README.md`.
What each start of the game showed: `findings\openxr.md`.

## Build and check

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\build\build.ps1 -Target openxr_layer,openxr_check
```

```
ctest --test-dir build -L openxr_check --output-on-failure
```

The check program, `src\vr_mirror\frame_sources\openxr\bin\check\openxr_check.exe`, is one
GoogleTest test (`reference\e2e.md`, "The tests in CTest"). It runs the freshly built layer as LMU
will, before the layer goes into a game. Its options (`--loader`, `--frames` and
`--installed`, described in `openxr_check.cpp`) work only when you run the program without CTest.
- It loads a real OpenXR loader (SteamVR's, or the one that `--loader` specifies), and switches the
  layer on for itself only.
- It behaves like LMU: a D3D11 session, one image buffer per eye in LMU's format and usage, and five
  seconds of frames. It fills each eye with a colour that encodes the frame's number
  and the eye. Each frame also draws 10,000 triangles that cover no pixel, because the layer reports the
  GPU time only for a game that draws with Direct3D 11.
- At the same time, it reads the two eyes from the layer on a device of its own. It reads them in the
  same way as two VR Mirror sources, one for each eye. It reads with Debug on, so the layer writes its
  log.
- It fails unless:
  - every frame record holds what it submitted
  - for each eye, almost all frames after the first copy have a copy
  - each copy that the check program reads shows its own frame and its own eye
  - the layer's clock reading matches the runtime's own conversion
  - after three seconds of frames, the frame times read as the performance overlay reads them hold the
    frame rate, the target rate, and the CPU and GPU time
  - the layer's log of the run shows the runtime, the time conversion asked for, the session, both
    buffers, the frame layout and the frame source's lines, and no errors
- It touches no game file.
- It needs the headset on, with its VR software running as the active OpenXR runtime. Without an
  OpenXR loader, a runtime or a headset, or when the session does not become ready in 5 s, the test
  shows as not run, and its output states the cause.
  - Measured with Pimax's runtime and no headset: it stopped at `xrGetSystem` (−35,
    `XR_ERROR_FORM_FACTOR_UNAVAILABLE`) and said so (`findings\openxr.md`, "The check program"). When
    the check stops there, it never reads the layer's frames, so the layer writes no log.
  - Measured with Meta's runtime and a Quest 3 connected but not worn, through the same OpenXR calls in
    VR Mirror's headset test: `xrGetSystem` found the headset, and the session then stayed idle for
    30 s (`findings\obs_plugin.md`, "The empty state's facts"). The check program itself hasn't been
    run with a Quest 3, nor has a Quest 3 disconnected or with Link not running.

The check prints the path of the layer's log (the newest
`%LOCALAPPDATA%\simoptix\openxr_frame_source_<date>_<time>.log`). The copy time that the log shows is
not the game's: an image cleared to one colour is stored compressed, and copies much faster than a
drawn one.

The check program, the fake OpenXR games of the e2e tests and an OpenXR Mirror source in OBS use the
same shared memory. So only one OpenXR test runs on the PC at a time, and a second one fails at once,
before it starts a program (`reference\e2e.md`, "One OpenXR test at a time on the PC").

The OpenXR loader puts an installed copy of the layer into every OpenXR program, the check program too.
So the check switches that copy off for itself (`DISABLE_XR_APILAYER_SIMOPTIX_frame_source`).

## Signing

Easy Anti-Cheat keeps the layer out of LMU unsigned, and also signed with a certificate Windows
doesn't trust. Signed with a code signing certificate Windows trusts, the layer loaded in LMU with
Easy Anti-Cheat (`findings\openxr.md`). So every build that goes into the game is signed, and a
rebuilt DLL needs signing again.

The repo builds the layer unsigned and holds no signing tools or certificate details. Each
maintainer signs with a certificate of their own, by a skill of their own outside the repo: a user
skill whose description says it signs the OpenXR layer.

1. **Look for such a user skill** among the skills your agent offers. If there is one, follow it. It
   says how to reach the certificate, how to sign and how to install.
2. **If there is none,** tell the user that the layer is unsigned. Started the usual way, LMU's Easy
   Anti-Cheat refuses it and disables online play. In LMU, an unsigned layer works only when the game
   is started without Easy Anti-Cheat ("Starting LMU without Easy Anti-Cheat", below), which means
   offline. So install it only if the user starts LMU that way, or ask them how they sign.

A signature that gets past Easy Anti-Cheat, whatever skill makes it:
- covers `bin\XR_APILAYER_SIMOPTIX_frame_source.dll`, after the build and before `install.ps1`
- is a code signing certificate's, with a chain that ends at a root Windows trusts
- uses SHA-256 and a timestamp (RFC 3161). The timestamp keeps the signature valid after the
  certificate expires. OpenXR Toolkit's DLL, signed without one, is reported as not valid since its
  certificate expired.
- passes `signtool verify /pa /v <dll>`

Install a signed DLL with `install.ps1`, never with `install.bat`, because `install.bat` builds first
and so installs an unsigned DLL. `install.ps1` shows the installed DLL's signature status, which reads
"Valid" for a signed layer. The check program stays unsigned. It never goes into the game.

## Install for the game

Close the VR games and apps that use OpenXR, and double-click
`src\vr_mirror\frame_sources\openxr\install.bat`.
1. It builds the layer first, so it never installs an old build. That build is unsigned. To install
   a signed layer, sign it and run `install.ps1` instead ("Signing", above).
2. It asks Windows for administrator rights.
3. It runs `install.ps1` in a window that stays open, so the result can be read.

`install.ps1` copies the DLL and its manifest to `C:\Program Files\simoptix\openxr_frame_source\`, and
registers it in `HKLM\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit` (value 0 = on, 1 = off).
`uninstall.bat` and `uninstall.ps1` remove both, the same way.

By hand, in PowerShell as administrator, with the full path, because an administrator window starts in
`C:\Windows\system32`:

```
powershell -ExecutionPolicy Bypass -File "<repo>\src\vr_mirror\frame_sources\openxr\install.ps1"
```

## Starting LMU without Easy Anti-Cheat

Easy Anti-Cheat refuses the unsigned layer (`findings\openxr.md`). So an unsigned layer runs in LMU
started without it, the way the LMU quad-view mod's offline mode does. Online play is disabled in that game.

1. Start Steam and log in. Started without Steam, the game hands its start to Steam, which goes
   through Easy Anti-Cheat.
2. Run `Le Mans Ultimate.exe +XR` from the game's folder, with that folder as the working directory.

To compare with a start without the layer, set `DISABLE_XR_APILAYER_SIMOPTIX_frame_source=1` for that
start.

## The Easy Anti-Cheat test

Unsigned, or signed with a certificate Windows doesn't trust, the layer is kept out by Easy
Anti-Cheat. Signed with a trusted certificate, it loaded in LMU started with Easy Anti-Cheat, online
play stayed enabled, and it worked in online sessions (`findings\openxr.md`).

Test a signed DLL cheapest first, and stop at the first step where the game doesn't start:
1. **Outside online sessions.** Install it, start LMU the usual way, with Easy Anti-Cheat, and drive
   a few laps outside online sessions. The layer loads when LMU runs in OpenXR mode, and also in OpenVR
   mode through OpenComposite. Write down whether the game starts, any Easy Anti-Cheat message, and
   whether online play is enabled, in `findings\openxr.md`.
2. **Online.** The same, in an online session. This risks the LMU account, so do it only after step 1
   went cleanly.

Where to look after each start:
- **The layer's own log** (`%LOCALAPPDATA%\simoptix\openxr_frame_source_<date>_<time>.log`). The layer
  writes this log while a source that reads the layer (OpenXR Mirror or the Performance Overlay) has
  **Debug** on, and when something fails. If there is no log, VR Mirror's log still shows whether the layer
  runs in the game. The first signed build wrote no log with Easy Anti-Cheat (`findings\openxr.md`).
- **VR Mirror's OBS log** (`%APPDATA%\obs-studio\logs`), with an OpenXR Mirror source shown with
  **Debug** on. It has the line "the layer runs in the game" and a line for each of the layer's
  textures that VR Mirror opened. The source's frame trace has the number of frames in each 10 s.
- **Easy Anti-Cheat's launcher log**, in `%APPDATA%\EasyAntiCheat\` under the game's folder:
  "Easy Anti-Cheat successfully loaded in-game".
- **Windows' System log**, event 26: an "Untrusted system file" popup shows the path of a refused DLL.
