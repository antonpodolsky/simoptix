# The speech program

`simoptix_speech.exe` speaks the lines that it reads from its standard input, on Windows' default audio
device. It uses Kokoro v1.0, a voice model that runs on the PC's CPU, through the library sherpa-onnx.
The Coach Overlay starts it to speak after a corner that took longer than the driver's best pass, and to
let the user hear a voice that they select (`src\overlays\README.md`, "What it says").

It is a separate program, not a part of the Overlays plugin, for these reasons:
- ONNX Runtime is the library that runs the model. OBS can have a different version of it loaded, and two
  versions in one process clash.
- The model takes about 500 MB of memory. When the **Voice** setting is **Off**, the program does not
  run, and takes none.
- A crash in the model or in its libraries does not end OBS.
- sherpa-onnx's licence is compatible with version 3 of the GPL, not with version 2 ("Licences", below).

## Terms

| Term | Meaning |
|---|---|
| voice line | What the Coach Overlay speaks, when a voice is selected, after a zone pass that was 0.05 s or more slower than the zone's best pass, for example "Three tenths on entry. Braked eight metres early. Brake harder and shorter." |
| voice sample | The line that the Coach Overlay speaks when the user selects a voice, so that they hear how the voice sounds: "Three tenths on entry. Braked twelve metres early. Brake harder and shorter." |
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |
| speech program | This program, `simoptix_speech.exe` |
| lexicon | A text file with the words that the voice model can speak, one on each line, and the sounds of each word |

## How it runs

```
simoptix_speech.exe --voice <name> [--sample <line>] [--model <folder>] [--threads <n>] [--address <url>]
```

| Option | What | Default |
|---|---|---|
| `--voice` | The voice, by its Kokoro name, for example `af_heart` (`kokoro_voices.h` lists all 28, and the Coach Overlay offers some of them) | None. This option is required |
| `--sample` | A line that the program speaks one time, when it is ready. When the user selects a voice, the Coach Overlay passes the voice sample here | None |
| `--model` | The voice model's folder | `%LOCALAPPDATA%\simoptix\speech\kokoro_v1_0` |
| `--threads` | The CPU threads that make the speech | 4 |
| `--address` | Where it downloads the voice model from | SimOptix's release `kokoro-v1.0` on GitHub |

The program does these steps:

1. It checks the voice model's files in the folder, and downloads those that are missing or changed.
2. It loads the model, and reports `ready`.
3. It speaks the `--sample` line, if it has one.
4. It speaks each line of text (UTF-8) that it reads from its standard input. The model makes the sound
   one sentence at a time, and the first sentence plays while the model makes the next one.
5. It exits when its standard input closes.

A new line cuts off the line that the program still speaks, because the older line is about an older zone
pass. A line that comes before the model is ready waits, and a newer line replaces it. The `--sample` line
waits in the same way. A line from the standard input replaces the sample if the sample still waits, and
cuts it off if the program already speaks it. The Coach Overlay sends no line before the program reports
`ready`.

The program runs below normal priority, so that the game and OBS come first. Only its thread that plays
the sound has Windows' priority for audio. While it waits for a line, it uses no CPU, and it holds no
audio device. It opens the default device again for each line, so it follows a change of the default
device.

With 4 threads, the first sound comes about 0.2 s after the line when OBS does not run, and about 0.3 s
after it when OBS runs. These times were measured without the game running
(`.agents\skills\dev\findings\overlays.md`, "The Coach Overlay's voice").

The program reports each event as one line on its standard output:

| Report | When |
|---|---|
| `downloading the voice model: 10 %` | Soon after the download starts (0 %), and at each 10 % after it |
| `ready` | The model is loaded, and the program can speak |
| `spoken (first sound after 0.17 s)` | A line from the standard input played to its end. The time is from the line's arrival to its first sound |
| `cut off (first sound after 0.17 s)` | A new line cut off a line from the standard input, or the program exited while it spoke that line |
| `cut off before its first sound` | The same, before the line had a sound |
| `sample spoken (first sound after 0.27 s)` | The `--sample` line played to its end. The time is from `ready` to its first sound |
| `sample cut off (first sound after 0.27 s)`, `sample cut off before its first sound` | A line from the standard input cut off the sample, or the program exited while it spoke the sample |
| `error: <what failed>` | Something failed. When the program cannot download or load the model, it exits with 1 after this report. After an error of the audio device, or when the model makes no speech for a line, it continues with the next line |

## The voice model

The voice model is 5 files, 366 MB. It is too large to come with SimOptix, so the program downloads it
from a separate GitHub release in SimOptix's repo, `kokoro-v1.0`, which has these files and their
licence text:

| File | What |
|---|---|
| `model.onnx` | The model |
| `voices.bin` | The 28 English voices, and the model's voices for other languages |
| `tokens.txt` | The sounds that the model knows |
| `lexicon-us-en.txt`, `lexicon-gb-en.txt` | The American and the British lexicon |

The program knows each file's size and SHA-256 (`model_files.cpp`), and checks them at each start. A
file that does not match is downloaded again. A download goes into a file whose name ends with
`.part`, and the file gets its own name only after its check. When two Coach Overlay sources each start
the program, the second program waits until the first one has the files.

When SimOptix Setup removes the Overlays plugin, it also removes the voice model (`setup\README.md`).

## The words

The model speaks only the words in its lexicons, and leaves out every other word. A voice whose name
starts with `a` reads the American lexicon, and one that starts with `b` reads the British one. The Coach
Overlay's own lexicons, `coach_lexicon_us.txt` and `coach_lexicon_gb.txt`, add the words that the voice
lines use and that Kokoro's lexicons do not have: "kilometres" in both, and "seconds" in the British one.
The lexicons have no digits, so the voice lines have their numbers in words.

After a change to the voice lines or to the Coach Overlay's lexicons, run the voice words test. It
checks that the lexicons of both accents have each word that a voice line can have
(`src\overlays\e2e\README.md`, "The voice words test").

## Licences

The source files in this folder are under GPL-2.0-or-later, like the rest of SimOptix. The built program
links sherpa-onnx, whose licence, Apache-2.0, is compatible with version 3 of the GPL and not with
version 2. So the program as built is under the GPL, version 3 or later (`LICENSE.txt`). The plugins do
not link sherpa-onnx, and stay under GPL-2.0-or-later. In an install, `LICENSE.txt` is beside the program,
with the licences of the libraries in sherpa-onnx (`third_party\sherpa-onnx-2.0.4\`). The voice model is
Apache-2.0 (`THIRD_PARTY_NOTICES.md`).

## Files

| File | What |
|---|---|
| `speech_main.cpp` | The options, the lines in, the reports out, and the order of the work |
| `kokoro_engine.*` | Turns a line into sound with the model, through sherpa-onnx's C interface |
| `kokoro_voices.h` | The 28 English voices: each name and its number in `voices.bin` |
| `model_files.*` | Checks and downloads the voice model |
| `wasapi_player.*` | Plays the sound on the default audio device |
| `coach_lexicon_us.txt`, `coach_lexicon_gb.txt` | The Coach Overlay's own words, in each accent |
| `speech.manifest` | Makes Windows pass paths to sherpa-onnx in UTF-8, so a user folder whose name has non-ASCII letters works |
| `speech.rc` | The version resource |
| `LICENSE.txt` | The GPL, version 3, for the program as built |
| `CMakeLists.txt` | Downloads sherpa-onnx, builds the program into `bin\` (the `speech` target) with all the files that it needs, and installs them |

The tests are in `src\overlays\e2e\` (`src\overlays\e2e\README.md`, "The speech test").
