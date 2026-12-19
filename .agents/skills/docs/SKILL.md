---
name: docs
description: The readers, the contents and the layout of SimOptix's docs. Use this skill when you write or change a doc. The docs are the READMEs, CONTRIBUTING.md, AGENTS.md, the files in `.agents\skills\`, and the changelog lines of a pull request.
---

# SimOptix's docs

Use this skill when you write or change one of these docs:

- A README
- `CONTRIBUTING.md`
- `AGENTS.md`
- A file of a skill in `.agents\skills\`
- The changelog lines of a pull request.

The rules of this skill are not for the legal text. The legal text is `LICENSE`,
`THIRD_PARTY_NOTICES.md`, the files in `third_party\`, and the notice below the heading "Licence"
in the root `README.md`.

Also read the writing skill (`.agents\skills\writing\SKILL.md`).

## The readers of each doc

The persons who come to the repo play VR sim racing games. They know VR, their headset and its
software, and OBS. They know stabilization, and the problem of raw footage from a headset.
Many readers used OpenXR tools and API layers, for example OpenXR Toolkit.

The first row of the table that follows is the top level of the repo. The reader of a doc in a
lower level knows more than the readers of the docs above it. The reader of a level knows all the
items that the reader of the level above it knows.

| Doc | Reader | Items that the reader knows |
|---|---|---|
| Root `README.md` | A VR sim racer who found the repo | VR, headsets, Pimax Play and its Render Quality, OpenXR and API layers, OBS and its sources, Le Mans Ultimate (LMU), Easy Anti-Cheat, frame rates, stabilization |
| `CHANGELOG.md`, and the Changelog section of each pull request | The reader of the root README, who makes the decision to update or not | The items of the root README |
| Plugin READMEs: `vr_mirror\obs_plugin\README.md` and `overlays\README.md` | A contributor | The items of the root README, and the settings and the log of OBS |
| Part READMEs: `vr_mirror\core\`, `vr_mirror\frame_sources\`, `shared\telemetry\`, `vr_mirror\e2e\` and the other parts | A contributor who reads the code | C++, Windows, Direct3D 11, shaders, quaternions, swapchains, shared memory, threads |
| Stage READMEs, and READMEs in the subfolders of a part: `vr_mirror\core\pipeline\<stage>\` and `overlays\gmeter\design\` | A contributor who changes that part | The items of the README of the parent folder |
| `CONTRIBUTING.md` | A contributor who starts work on the repo for the first time | Git, a C++ toolchain, and the root README |
| `HOW_SIMOPTIX_IS_BUILT.md` | A person who wants to know how the contributors build SimOptix | The items of `CONTRIBUTING.md` |
| The skills in `.agents\skills\`: each `SKILL.md`, and the `reference\` and `findings\` folders of the dev skill | The maintainer, the contributors and the AI agents who do work on the repo | All the items above, and the terms in `reference\terms.md` |

A doc does not explain to its reader the items that the reader knows. A terms table with these
items shows the reader that the writer thinks that the reader does not know VR.

The root README contains no code names and no information about the design of the code. A part
README explains the terms that SimOptix made for that part.

## The parts of a README

A README has these parts, in this sequence:

1. The first paragraph
2. The status or the limits
3. The terms table
4. The functions of the part, or the procedure to use it
5. The settings
6. The files.

The first paragraph of a README explains the function of the part to the reader of that level.

The first paragraph of the root README states these facts, and no other facts:

- The type of software that SimOptix is
- The users that SimOptix is for
- The OBS Studio plugins that contain SimOptix
- The item that each plugin adds.

In the section "What's included" of the root README, the list item of each OBS source states the
games that the source works with, and the headsets if the source depends on them. The list item of
race auto-record states its games.

Information about how a part operates goes in the section "What's included" of the root README, or
in the README of that part. Examples are the level horizon, and the G-meter that stays
synchronized with the video.

## Terms tables

If the reader of a level possibly does not know a term, put the term in a terms table. The table
is above the first sentence that uses the term.

These terms go in a terms table:

- Each term that SimOptix made, for example "arrival slot", "display slot", "drawn pose", "display
  grid" and "slot check". The section "Terms coined in this repo" of
  `.agents\skills\dev\reference\terms.md` contains these terms.
- A term from a different source that the reader of that level possibly does not know. Examples are
  "client mirror", "PVR" and "performance counter" in a part README. The section "Outside terms"
  of `terms.md` contains these terms.

Do not put a term in a terms table if the reader of that level knows it. All readers know VR,
headset, OpenXR, OBS, LMU, Easy Anti-Cheat and Render Quality. Contributors also know C++,
shaders and quaternions.

Some terms that SimOptix made are also names that OBS shows. An example is Look-ahead, a choice
of VR Mirror's Stabilization Method setting. When the text uses such a term as the name in OBS, the
term does not go in a table. In the root README and `CHANGELOG.md`, the sentence that contains the
term states that the term is a setting. For the readers of these two docs, that sentence is
sufficient, and a terms table is not necessary. The list `ON_SCREEN_NAMES` in `check_docs.py`
contains these names.

The terms table has the columns `| Term | Meaning |`. The table is after the first paragraph, and
above the first sentence that uses one of its terms. It contains only the terms that its doc uses.

The terms table of each README lists the terms that SimOptix made and that the README uses. It
lists them also when the README of the parent folder lists them. The files of the dev skill have no
terms table. A link to `reference\terms.md` is in their first lines.

The first paragraph can use a term only if the same sentence explains the meaning of the term.
After the terms table explains a term, the text does not explain its meaning again.

When you add a new term, add it to `reference\terms.md`. Also add it to the terms table of each
README that uses it.

## Code names, paths and settings

A code name is the name of a class, a function, a file or a setting key. Examples are `PimaxSource`
and `kDrawnPose`.

The root README contains no code names. In place of a code name, it uses the words for the item
that the code name identifies, for example "the Pimax source" or "the Stabilization Method setting".

In the READMEs for contributors, put the code names in a table. Adjacent to each code name, write a
short description of the item.

Give the path of a file only when the reader must open that file.

When the reader sees a setting in OBS, use the name that OBS shows, not the key. When the reader
edits a file, put the key in a table.

Quote each line of the log exactly as the code writes it.

## The words for frames, images and video

The docs use the words in the table below. New text does not use the word "picture", except for the
older names in `.agents\skills\dev\reference\terms.md` ("Older names") and for the event name that
the code-style skill keeps ("Names").

| Word | Meaning |
|---|---|
| frame | Each output that the game draws for the headset, and its record |
| eye image, or image | The image of one eye in a frame, or a different image |
| view | The image that VR Mirror shows |
| video, recording, stream | The output of OBS |

The code uses the same words (dev skill, "Words").

## The facts in a doc

Before you write a fact, compare it with the code or with a measurement. If you did not examine a
fact, tell the reader.

Each number has its unit. In the findings, each number also has its conditions: the headset, the
scenario and the build. Identify a build by its commit hash or by its pull request, not by a date.

When you write a doc again, or make a doc shorter, keep all its facts:

- The numbers and their units
- The conditions, for example "at Render Quality 1.0" or "with Look-ahead"
- The causes
- The conditions in which a fact is not correct.

All persons can read the docs. Do not put personal information in a doc:

- No secrets, tokens or values of environment variables
- No local paths or names of computers
- No dates and no times of day
- No names of recordings, tracks or cars.

The public-text skill (`.agents\skills\public-text\SKILL.md`) has the full list and the check.

## Only the functions that the code has

A doc about the code describes the functions that the code has. It does not mention the functions
that the code does not have. Such a statement usually comes from a decision during the development,
and it does not help the reader.

These statements are different, and they stay in the docs:

- Rules and prohibitions for contributors. An example is the rule that contributors must not
  inject code into the game. A different example is the rule that no code reads a renamed setting
  key.
- The "Must not know" line of a stage. Each stage README has this line (`vr_mirror\core\README.md`,
  "Structure").
- Warnings, for example: Easy Anti-Cheat does not let LMU load the API layer if the API layer has
  no signature.
- Facts about other software that the reader must know, for example: the Pimax runtime has no
  setting for the dimensions of its mirrors.
- Measured limits that are important to the reader. For example, VR Mirror stabilizes the rotation
  of the head. But the view keeps the lateral movement of the head from the frames of the game.
- The facts that you did not examine, for example "Not checked in a recording". Do not remove
  these facts.

A README contains no history. It contains no dates of changes, and no statements about a
previous condition, for example `was replaced` or `used to`. The commit messages keep the history.
For users, `CHANGELOG.md` keeps the history.

The findings files keep the measurements, and the methods that the contributors tried and then
stopped. These are measured facts. The findings files contain no dates (public-text skill).

A doc contains no plans and no roadmap codes.

## Facts for one headset or one game

Some facts change with the headset, the Render Quality and the game:

- The dimensions of the eye image
- The native canvases, and their zoom
- The field of view
- The space that the view has at a zoom
- The refresh rate that the user sets for the headset
- How a game operates, for example the time interval between its image and its sound, or when it
  selects its render size.

Two sections of the root README contain these facts in short tables:

- "Supported VR headsets and games": the games and the headsets
- "Recording in OBS": for each measured headset, the dimensions of its eye image and its recommended
  canvases.

Each headset and each type of game, for example "Any DX11 OpenXR game", is a row in these tables, not a
section. The text of the section states what is not tested.

The other docs state only the facts of the sources that are correct for all headsets and games.
These docs are the other READMEs, `CONTRIBUTING.md` and the `SKILL.md` of the dev skill. Examples
are "a half-size copy of the left eye", "the left eye or the right eye at full size", "a queue of a
maximum of two frames in the game" and "the refresh rate of the headset".

These docs contain no number of one headset or one game. They also contain no number with the
name of its headset, for example "on a Pimax Dream Air in LMU". Where the reader must have the
numbers, these docs refer to these two sections.

The measurements for these tables, and all the other numbers of one headset or one game, go in the
findings files (`findings\<part>.md`). The findings files state the conditions of each number.

Some items are only in one game, and the docs mention them with the name of that game. These items
are LMU's telemetry, race auto-record, auto sync and Easy Anti-Cheat. The items that a test simulates
also have the name of their headset and game. The e2e fakes are copies of a measured headset and game.

When SimOptix gets a new headset or a new game, add its rows to these tables, and correct the
list items in "What's included".

## Facts for more than one variation

Some items of the repo have more than one variation:

- The two plugins
- The two sources
- The frame sources
- The implementations of a stage
- The types of file in `%LOCALAPPDATA%\simoptix`.

A fact can be correct for more than one variation. An example is the mark of the plugin's lines in
the OBS log: `[simoptix_vr_mirror]` and `[simoptix_overlays]`. When the doc of one variation states
such a fact, the docs of the other variations also state it. The fact is in the same location in
each doc, for example the Install section of each plugin README.

Change the docs of all the variations in the same commit.

## The layout of a doc

Use sentence case for headings. A heading describes the contents of its section, for example
"Settings" or "Files".

Use these layouts:

| Layout | Contents |
|---|---|
| Table | Information that the reader refers to: terms, files, settings, measurements, options |
| Bullet list | Parallel items, requirements, and lists of the checks that a script does |
| Numbered list | Only steps in a sequence |
| Prose | Information with a cause and an effect |
| Code block | Commands, the contents of files, and the lines of a log |
| Backticks | Paths and names |

A table cell contains a phrase or two sentences. Put a longer text below the table.

When the reader will run the commands, put one command in each code block.

Paths use backslashes, the same as in the repo. Each relative link is a path from the root of the
repo.

Put a space between a number and its unit, for example `0.5 s`, `90 fps` or `2 GB`.

## The changelog

`CHANGELOG.md` is the only doc that contains history. Its reader is the user, who is the reader of
the root README. It has one section for each release, with the newest release first. Its format is
"Keep a Changelog".

The lines of the changelog are in the Changelog section of the description of a pull request. The
Changelog section also specifies the heading of each line. The table of the headings is in
`.agents\skills\dev\reference\release.md`, "The changelog, from each pull request".

At a release, the release script copies the lines into `CHANGELOG.md`. Do not edit `CHANGELOG.md`
in a different pull request.

A change for users is a change to an item that users see, set, install or run. A change to the
performance of SimOptix is also a change for users. Each change for users gets changelog lines in
the same pull request. A README also changes with the code in the same pull request.

A pull request with a change only for contributors has the label `documentation` or `maintenance`,
and it has no changelog lines. Examples are tests, refactors, docs for contributors, the skills,
the build and findings.

Each pull request has one to three changelog lines. Each line is a bullet (`- `) with one change.

A line describes the change for the user, with its numbers and their conditions. It also states where
the change applies, for example "in OpenXR games that use Direct3D 11 (DX11)", and what the user needs
for it, for example "It needs the OpenXR layer from the same release". The line uses the names that the
user sees: the sources, the settings, and the files that the user runs or opens.

The other rules of this skill are also for the changelog lines, with four differences:

- A line describes the new item or the changed item to the user, because that is its function.
- A line does not explain how the code made the change.
- A line contains no pull request numbers and no commit names.
- A line does not state what you tested or did not test, or the limits that remain, for example a menu
  that a source does not show. These facts are not changes. The section "What was verified" of the pull
  request's description lists what you tested and what you did not test. The root README lists the
  supported games and headsets, and the limits that are important to users.

Bad: only the first sentence describes a change. The second states a test result, and the third states
a limit.

```markdown
- OpenXR Mirror now works in OpenXR games that use Direct3D 11 (DX11), not only in Le Mans Ultimate.
  Tested in Le Mans Ultimate and RaceRoom Racing Experience. In RaceRoom, it doesn't show the menus.
```

Good:

```markdown
- OpenXR Mirror now works in OpenXR games that use Direct3D 11 (DX11), not only in Le Mans Ultimate.
```

## Findings files and reference files

Persons and AI agents read the files of the dev skill during their work. They must find the facts
quickly.

A findings file (`findings\<part>.md`) has one section for each topic. In a section, each finding
is one bullet or one short paragraph. A finding states:

- The item that you measured or tried
- The numbers and their conditions
- The build: a commit hash or a pull request
- The result.

Make sure that a new finding has all four facts of the list above. Also make sure that it agrees
with the other findings of its section.

The findings contain no dates. Identify a recording or a driving session by the information that
it shows, or by a letter. Do not identify it by its file name, date, track or car. Identify a run
by its number (public-text skill).

For a method that the contributors tried and then stopped, give the measured cause. Keep only the
history that a measurement must have, for example "before the fix: 1.6 %, after: 0 %".

A reference file (`reference\*.md`) shows procedures as steps in a numbered list, and options and
file formats as tables. It states the cause for each step.

## The check before you commit a doc

From the root of the repo, run the check script:

```
python -I .agents\skills\docs\check_docs.py
```

The script finds these problems:

- Semicolons and em dashes. For semicolons, the script does not examine code blocks, inline code
  and legal text.
- A relative link, or a repo path in backticks, that does not go to a file or a folder.
- A term from `reference\terms.md` that SimOptix made, and that has no row in a terms table at or
  before its first sentence.
- A `CHANGELOG.md` that does not have the format of the release script.

In the format of the release script, the title of each section is `## [x.y.z] - YYYY-MM-DD`. The
newest section is first, and each section has its link. The only groups are the headings in
`.agents\skills\dev\reference\release.md`.

The script also shows the terms from a different source that have no row in a terms table. Examine
if a row is necessary at this level.

A result without errors does not complete the check. After the script, do these steps for each doc
that you changed:

1. Read each changed section of the doc, from its heading to the next heading. Do not read only
   the diff. Do the checks of the writing skill for each changed section.
2. For each fact that you added or changed, open the code or the measurement that it describes.
   Compare the fact with it. Also make sure that the conditions in which the fact is not correct
   agree with the code or the measurement.
3. When the change adds, removes or renames an item, search all the docs for that item. For a
   rename, search the whole repo (dev skill, "A rename is complete"). Also search for the lists of
   the items of the same kind. Correct each sentence and each list that the change makes incorrect.
   For example, when a new part reads the telemetry, find each list of the parts that read it.

Before you commit a doc, also make sure that:

- The first paragraph explains the function of the item to the reader of that level.
- No row and no sentence explains an item that the reader of that level knows.
- The root README contains no code names and no information about the design of the code.
- No statement describes a function that the code does not have.
- The doc contains no history and no plans.
- All the facts of the previous text are in the new text, with their numbers, conditions and
  causes.
- The doc contains no personal information. You did a check with `check_public_text.py --staged`
  and read its lines (public-text skill).
- Each new term is in `reference\terms.md`, and in the terms table of each README that uses it.
- A fact that is correct for more than one variation is in the doc of each variation.
- Only the sections "Supported VR headsets and games" and "Recording in OBS" of the root README contain
  numbers of one headset or one game. The findings contain the measurements.
- The README, `CONTRIBUTING.md` and the dev skill changed at the same time (dev skill, "Docs move
  with the code").
- A change for users has one to three changelog lines in its pull request and one type label.
- A different pull request has the label `documentation` or `maintenance`.
- No changelog line states a test result or a limit that remains ("The changelog").
- The commit subject is `docs(<scope>): summary`, with the summary in the imperative mood
  (pull-requests skill, "The title").
