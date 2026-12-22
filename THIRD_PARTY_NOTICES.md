# Third-party notices

SimOptix, Copyright (C) 2026 Anton Podolsky.

This project's own code is licensed under the GNU General Public License, version 2 or (at your
option) any later version (GPL-2.0-or-later); the licence text is in `LICENSE`.

`simoptix_speech.exe` links sherpa-onnx, whose Apache License 2.0 is compatible with version 3 of the
GPL and not with version 2. So that program, as built, is distributed under the GPL, version 3 or later
(`src\overlays\speech\LICENSE.txt`). The plugins don't link it.

| What | Where | Licence |
|---|---|---|
| libobs headers from obs-studio 32.2.2 (commit ba2f32bdf791005443988a4955e963663e16b1ed), The OBS Project | `third_party\obs-32.2.2\` | GPL-2.0-or-later (`third_party\obs-32.2.2\COPYING`) |
| The list of functions OBS 32.2.2's `obs.dll` exports (the build makes an import library from it) | `src\shared\obs_lib\` | GPL-2.0-or-later, as OBS |
| sherpa-onnx 2.0.4, its build for Windows, with the libraries in it | Not in the repo: the build downloads it, and an install has its DLLs beside `simoptix_speech.exe` | Apache-2.0. The libraries in it have Apache-2.0, MIT, BSD, MPL-2.0 and Unicode licences (`third_party\sherpa-onnx-2.0.4\THIRD_PARTY_LICENSES.txt`) |
| ONNX Runtime 1.28.2, Copyright (c) Microsoft Corporation, in sherpa-onnx's build | The same | MIT (`third_party\sherpa-onnx-2.0.4\THIRD_PARTY_LICENSES.txt`). The libraries in it: `third_party\sherpa-onnx-2.0.4\ONNXRUNTIME_NOTICES.txt` |
| The Kokoro v1.0 voice model (Kokoro-82M, hexgrad), as sherpa-onnx converted it, with its two English lexicons, made from the dictionaries of misaki (hexgrad) | Not in the repo: `simoptix_speech.exe` downloads it on first use | Apache-2.0 (`third_party\sherpa-onnx-2.0.4\THIRD_PARTY_LICENSES.txt`) |
| OpenXR headers from the OpenXR SDK 1.0.34, Copyright 2017-2024 The Khronos Group Inc. | `third_party\openxr\` | Offered as Apache-2.0 OR MIT (stated in each header); used under MIT, which is compatible with GPL-2.0 (`third_party\openxr\LICENSE.txt`) |
| GoogleTest 1.18.0 (commit 063de7e9578f82b369302001269680b4b1553359), Copyright 2008 Google Inc., for the tests only | `third_party\googletest\` | BSD-3-Clause, which is compatible with GPL-2.0 (`third_party\googletest\LICENSE`) |
