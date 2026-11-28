---
name: writing
description: How SimOptix's text is written - natural technical English, with the standard term for each thing. Use whenever a doc, a file of the skills, a code comment, a script's help text, a commit message, a pull request, an issue or a comment is written or changed.
---

# Writing natural technical English

Write the way an experienced engineer explains the code to a colleague: in complete, ordinary
sentences, with the standard term for each thing. This applies to every doc, every file of the skills,
every code comment, the help text of scripts, commit messages, pull requests, issues and comments. The
root `README.md` and the changelog follow it too, in the terms their readers use (docs skill, "Who
reads what"). Names in the code follow the code-style skill's "Names".

The other skills say what each kind of text holds. This one says how its sentences read.

## Rules

- **Name each thing by the term its field uses:** a callback, a mutex, a JSON array, a process, a
  function that returns a value, a thread that blocks. The terms come from C++, Windows, Direct3D,
  OpenXR, OBS, git, GitHub or the tool in question. A term the reader may not know gets a row in a
  terms table (docs skill, rule 2).
- **Write ordinary sentences.** Each has a subject and a verb in the usual order, with its articles and
  conjunctions. Describe what code does with the verbs engineers use: calls, returns, reads, writes,
  sets, starts, stops, waits for.
- **Keep a fact together with its reason and its condition.** A sentence holds one statement with its
  "because", "when" or "if". A new statement starts a new sentence.
- **Say it directly.** Each statement gets its own sentence, and a list gets its own bullet list.
- **Clear comes before short.** One longer, natural sentence is better than two clipped ones.
- **Read it aloud.** A sentence is done when it sounds like something an engineer would say to a
  colleague, and is understood the first time. Rewrite any other.

## Examples

| Bad | Good |
|---|---|
| The agent hears from the app. | The app sends the agent a message. |
| GitHub folds the branch into one commit. | GitHub makes a squash merge. |
| The render thread waits its turn. | The render thread blocks on the mutex. |
| The layer wakes up only in LMU. | The layer intercepts OpenXR calls only in a process named `Le Mans Ultimate.exe`. |
| Only in Le Mans Ultimate does it hand out the calls `openxr_layer_calls.cpp` looks at, and write a log. | The layer intercepts the calls in `openxr_layer_calls.cpp` and writes a log only when the process is `Le Mans Ultimate.exe`. |
| The glue hands it one record per output frame. | `Pipeline::Update` passes it one record for each output frame. |
| In the first run, Desktop Audio starts with a sync offset of its own. | In the first run, Desktop Audio already has a sync offset. |
| `` // The source named `name` in a saved scene collection, as text: its object in the collection's list of sources, at depth 2. The scene's items have the same names, deeper. Empty if there is none. `` | `` // Returns the JSON object of the source named `name` from the scene collection's top-level "sources" array, as a string. It looks only in that array, because scene items in each scene's "items" array can have the same name. Returns "" if no source has that name. `` |
| `// Who hears the reader's news (the layer's log). Before Start.` | `// Sets the callback that the publisher calls when VR Mirror starts or stops reading the frames, or turns its Debug setting on or off. The layer's log uses the callback to decide whether to write its lines. Call it before Start.` |
| `// With no reader there, the last one's word stands.` | `// When no reader is connected, the log keeps the mode that the last reader set.` |
| `// Debug as told to the telemetry.` | `` // The Debug value this meter last passed to `Telemetry::HoldDebug`. `` |
| `// The news first: the line below is logged as the reader's Debug now says.` | `// Call the callback before logging, so that the log line below is already written or dropped according to the new Debug setting.` |
