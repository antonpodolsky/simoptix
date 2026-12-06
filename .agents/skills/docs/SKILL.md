---
name: docs
description: The contents and the layout of SimOptix's docs. The docs are a README, CONTRIBUTING.md, AGENTS.md, the files of the skills in .agents\skills\, and the Changelog lines of a pull request. Use this skill when you write or change one of these docs.
---

# SimOptix's docs

This skill gives the contents and the layout of each doc of SimOptix. Use this skill when you write
or change one of these docs:
- A README
- `CONTRIBUTING.md`
- `AGENTS.md`
- A file of a skill in `.agents\skills\`
- The Changelog lines of a pull request.

The writing skill (`.agents\skills\writing\SKILL.md`) gives the language of each doc.

The rules of this skill and of the writing skill are not applicable to legal text. The legal text of
SimOptix is:
- `LICENSE`
- `THIRD_PARTY_NOTICES.md`
- The notice in the section "Licence" of the root `README.md`
- The files in `third_party\`.

## The text of the maintainer

- If the maintainer gives text for a doc, use that text without changes. You can correct only a
  typing error. Then tell the maintainer which error you corrected.
- If the maintainer identifies some words, change only these words. Do not change the sentence or the
  paragraph around them. Show the result to the maintainer before you change other text.
- Before you change text that the maintainer changed, read its history (`git log -p`). Do not add
  again the text that the maintainer removed.
- You must find the correct text. Do not tell the maintainer to write the text, and do not give
  alternatives for the maintainer to select. Make a list of the facts. Find each fact in the code
  and in the history. Then write the text. Speak to the maintainer only about a fact that the repo
  and its history do not give.

## The readers of each doc

The persons that come to this repo are sim racers who use VR headsets. They know VR, their headset
and its software, and OBS. They know footage with stabilization, and they know that stabilization is
necessary for footage from a headset. Many of them used OpenXR tools and API layers, for example
OpenXR Toolkit. Do not tell this reader the facts that they know.

A doc that is deeper in the folders is for a reader who knows more. The reader of each level knows
the items that the reader of the level above knows.

| Level | Reader | Items that the reader knows |
|---|---|---|
| Root `README.md` | A VR sim racer who found the repo | VR, headsets, Pimax Play and its Render Quality, OpenXR and API layers, OBS and its sources, Le Mans Ultimate (LMU), Easy Anti-Cheat, frame rates, stabilization. The root README contains no code names and no text about the design |
| `CHANGELOG.md`, and the Changelog section of each pull request | The same reader, before they update SimOptix | The same items as for the root README ("The changelog") |
| Plugin READMEs (`vr_mirror\obs_plugin\`, `overlays\`) | A contributor who installs and uses the plugin | The items of the root README, and the settings and the log of OBS |
| Part READMEs (`vr_mirror\core\`, `vr_mirror\frame_sources\`, `shared\telemetry\`, `vr_mirror\e2e\`, and other parts) | A contributor who reads the code | C++, Windows, Direct3D 11, shaders, quaternions, swapchains, shared memory, threads |
| Stage READMEs and detail READMEs (`vr_mirror\core\pipeline\<stage>\`, `overlays\gmeter\design\`) | A contributor who changes that part | The items of the parent README |
| `CONTRIBUTING.md` | A new contributor | Git, a C++ toolchain, and the root README |
| `HOW_SIMOPTIX_IS_BUILT.md` | A person who wants to know about the development of SimOptix | The same items as for `CONTRIBUTING.md` |
| Skills (`.agents\skills\`: each `SKILL.md`, and the `reference\` and `findings\` folders of the dev skill) | The maintainer, the contributors and the AI agents that do work on the repo | The items of all the levels above, and the terms in `reference\terms.md` |

## 1. The first paragraph

The first paragraph of each README tells the reader of that level the function of the part.

The first paragraph of the root README gives a description of SimOptix. It gives these facts, and
no other facts:
- The type of software that SimOptix is, and its users
- SimOptix is available as OBS Studio plugins
- The sources that each plugin adds
- The games and the headsets that SimOptix operates with.

A description of how a part operates goes in the section "What you get", or in the README of that
part. Examples are the horizon that stays level, and the G-meter that moves at the same time as the
video.

## 2. The terms table

It is possible that the reader of a doc does not know a term. Then give the meaning of the term in a
terms table, before the first sentence that uses the term.
- Each coined term is in this group, for example "arrival slot", "display slot", "drawn pose",
  "display grid" and "slot check". The section "Terms coined in this repo" of
  `.agents\skills\dev\reference\terms.md` contains them.
- An outside term is in this group if it is possible that the reader of that level does not know it.
  Examples are "client mirror", "PVR" and "performance counter" in a part README. The section
  "Outside terms" of `terms.md` contains them.
- Do not give the meaning of a term that the reader of that level knows. All readers know VR,
  headset, OpenXR, OBS, LMU, Easy Anti-Cheat and Render Quality. Contributors also know C++, shaders
  and quaternions. A table with these terms is for a reader who does not know VR.
- Some coined terms are also names that OBS shows. An example is Look-ahead, an alternative of the
  Smoothing setting of VR Mirror. Where the text uses such a term as the name in OBS, a table row
  is not necessary for the term.
- The root README and `CHANGELOG.md` give such a term as the name of a setting, in the sentence that
  gives the name. A table row is at too low a level for their reader. `check_docs.py` keeps these
  names in `ON_SCREEN_NAMES`.
- The terms table has the columns `| Term | Meaning |`. Put it after the first paragraph, and before
  the first sentence that uses one of its terms. It contains only the terms that the doc uses.
- Each README gives the meaning of the coined terms that it uses, also when a parent README gives
  their meaning. The files of the dev skill have no table. They have a link to `reference\terms.md`
  in their first lines.
- The first paragraph can use a term only if the same sentence gives the meaning of the term.
- After a table gives the meaning of a term, the text does not give the meaning again.
- Add each new term to `reference\terms.md` and to the table of each README that uses it.

## 3. Only the functions that the code has

- Write about the functions of the code. Do not write about functions that the code does not have,
  for example with "does not do X", "never does Y", "no longer" or "unlike before". This text comes
  from decisions during the development.
- These items do not come from decisions during the development. Keep them in the docs:
  - Rules and prohibitions for contributors ("Do not put code into the game", "Do not change the
    name of a setting key")
  - The "Must not know" line of a stage. The dev skill tells you to write this line in each stage
    README.
  - Warnings ("Easy Anti-Cheat does not let an API layer without a signature load")
  - Facts about other software that are necessary for the reader ("The Pimax runtime has no size
    alternative for its mirrors")
  - Measured limits that are important to the reader, as facts ("VR Mirror makes the rotation of the
    head stable. Movement of the head to the side stays in the view")
  - The checks that you did not do ("We did not examine this in a recording"). Always keep these.
- If the reader must know the games and the headsets that SimOptix operates with, give them as a
  fact: "VR Mirror operates with Pimax headsets and Le Mans Ultimate". Do not give them as a limit,
  with the word "only".
- A README contains no history: no dates of changes, and no "was replaced" or "used to". The history
  is in the commit messages. For users, the history is in `CHANGELOG.md` ("The changelog").
- The findings files keep measurements, and the methods that did not give the necessary result,
  because these are measured facts. They contain no dates (public-text skill).
- A doc contains no plans, no roadmap codes, and no "for now", "yet" or "being obtained".

## 4. Code names

A code name is the name of a class, function, file or setting key, for example `PimaxSource` or
`kDrawnPose`.
- The root README and the changelog are for readers who are not programmers. In these docs, do not
  use code names. Give a description of the item, for example "the Pimax source" or "the
  Stabilization Method setting".
- Give a file path only where the reader must open that file.
- In the READMEs for contributors, put code names in tables, adjacent to a description.

## 5. Facts

- Before you write a fact, make sure that the code or a measurement agrees with it. Write which facts
  you did not examine.
- Give each number with its unit. In the findings, also give its conditions: the headset, the
  scenario and the build. Identify a build by its commit hash or its pull request, not by a date.
- All persons can read the docs. Do not put personal data in them:
  - No secrets, tokens or values of environment variables
  - No local paths or names of computers
  - No dates and no times
  - No names of recordings, tracks or cars.
- The public-text skill (`.agents\skills\public-text\SKILL.md`) has the full list and the check.
- When you change a doc, keep all the facts. The facts include the numbers and their units, the
  conditions ("at Render Quality 1.0", "with Look-ahead") and the causes ("because ..."). They also
  include the conditions where a fact is not applicable. Remove only text that gives no information.

## 6. The same fact in the same text for each variation

Some items of SimOptix have more than one variation. Examples are the two plugins, the two sources,
the frame sources, the implementations of a stage, and the types of file in
`%LOCALAPPDATA%\simoptix`. If a fact is applicable to more than one variation, write the same text
for each variation.
- Change only the name or the value of the variation ("The OBS log marks the lines of this plugin
  with `[simoptix_vr_mirror]`" and "... `[simoptix_overlays]`").
- If the doc of one variation gives such a fact, the docs of the other variations also give it, at
  the same location. An example is the Install section of each plugin README.
- Change all of them in the same commit.

## 7. The facts of one headset or one game in one location

Some values are different for each headset, each Render Quality and each game. These values are the
dimensions of the eye image, the native canvases and their zoom, the field of view, and the space at
a zoom. The refresh rate that the user sets for the headset is also different. How a game operates
is different too, for example the delay of its sound, and the time when it selects its render
resolution.
- The section "Headsets and games" of the root README contains these values in short tables. The
  tables give the games and the headsets. For each measured headset, they give the dimensions of its
  eye images and its recommended canvases.
- Each headset and each game is a row, not a section. The tables give only the measured values.
- The other READMEs, `CONTRIBUTING.md` and the `SKILL.md` of the dev skill also give information
  about the sources. That text is applicable to all headsets and all games. Examples are "a
  half-size copy of the left eye", "the left eye at full size", "the game puts a maximum of two
  frames in a queue" and "the refresh rate of the headset".
- These docs contain no number of one headset or one game, also not with the name of its headset
  ("On a Pimax Dream Air in LMU, ..."). Where the numbers are necessary for the reader, these docs
  refer to the section "Headsets and games".
- The measurements for these tables, and all the other numbers of one headset or one game, go in the
  findings files (`findings\<part>.md`). The findings files give the conditions of each number.
- Items that only one game has keep the name of that game. These items are the telemetry of LMU, race
  auto-record, Easy Anti-Cheat, and the API layer, which is active only in LMU. The items that a test
  simulates also keep the name: the e2e fakes copy a measured headset and game.
- Add the rows for a new headset or game to these tables.

## Layout

- Headings: use sentence case. A heading gives the name of the contents, for example "Settings" or
  "Files".
- Tables: use them for lists of terms, files, settings, measurements and alternatives. A cell
  contains some words or a maximum of two sentences. Put longer text below the table.
- Bullets: use them for parallel items, rules, and lists of checks. Use numbered lists only
  for steps in a sequence.
- Paragraphs: use them for text that gives a cause and an effect.
- Code blocks: use them for commands, file contents and log lines. Put paths and names in backticks.
  When the reader will run a command, put only that command in the code block.
- Paths have backslashes, because the repo uses backslashes. The path of a relative link goes from
  the root of the repo.
- Write a space between a number and its unit (`0.5 s`, `90 fps`, `2 GB`). When the reader sees a
  setting in OBS, give the name of the setting, not its key. When the reader changes a file, give
  the key in a table.
- The sequence in a README: description, status or limits, terms, functions or the procedure to use
  the part, settings, files.

## The changelog

`CHANGELOG.md` is the only doc that contains history. Its reader is the user, the reader of the root
README. It has one section for each release, with the newest section first, in the Keep a Changelog
format.

A change for users changes an item that users see, set, install or start. It can also change the
quality of the operation of SimOptix.

- Write the changelog lines in the pull request, in the Changelog section of its description. One
  label gives their heading in `CHANGELOG.md`:
  - `feature`: `Added`
  - `change`: `Changed`
  - `bug`: `Fixed`
  - `deprecation`: `Deprecated`
  - `removal`: `Removed`
  - `security`: `Security`.
- At a release, the release script copies the lines into `CHANGELOG.md`. Do not edit `CHANGELOG.md`
  in other pull requests.
- Each change for users gets lines in the same pull request. A README also changes in the same pull
  request as the code.
- A pull request with only changes for contributors gets the label `documentation` or `maintenance`,
  and no lines. Examples are tests, refactors, docs for contributors, the skills, the build and the
  findings.
- Each pull request has one to three lines. Each line is a bullet (`- `) with one change.
- Give the change for the user, with its numbers and conditions, in the terms of the root README.
  Use the names that the user sees: the sources, the settings, and the files that the user starts or
  opens.
- The rules above are applicable, with three differences. A line gives the new or changed item. It
  does not tell how the code made the change. It gives no pull request numbers or commit names.

## Findings and reference files

Persons and agents read the files of the dev skill during their work. They must get the facts
quickly.
- The findings files (`findings\<part>.md`) have one section for each subject. In the section, each
  finding has a bullet or a short paragraph. The finding gives:
  - The measurement or the test
  - The numbers and their conditions
  - The build (a commit hash or a pull request)
  - The result.
- The findings files contain no dates. Identify a recording or a driving session by the items that
  it shows, or by a letter. Do not identify it by its file name, date, track or car. Identify a run
  by its number (public-text skill).
- For a method that did not give the necessary result, give the measured cause that made you stop it.
- Keep the history that is necessary for a measurement ("before the fix: 1.6 %, after: 0 %"), and no
  other history.
- The reference files (`reference\*.md`) contain procedures as steps with numbers, alternatives and
  file formats as tables, and the cause for each step.

## Checks before you commit a doc

Run the check script from the root of the repo:

```
python -I .agents\skills\docs\check_docs.py
```

The script examines the items with "(script)". For the items with "(script shows them)", it shows
the lines that you must read. `check_docs.py` finds semicolons and em dashes. Read the other items.
A result without errors does not tell you that the doc is correct.

- [ ] Each sentence is in STE (writing skill)
- [ ] Only the text that the maintainer identified changed, and the text of the maintainer has no
      changes
- [ ] No semicolons and no em dashes in the text. Code blocks, inline code and legal text can contain
      them (script)
- [ ] Each relative link and each repo path in backticks goes to a file or folder of the repo
      (script)
- [ ] Each coined term of `reference\terms.md` has a row in a terms table, at or before the first
      sentence that uses the term (script)
- [ ] `CHANGELOG.md` has the format of the release script (script):
  - Each section is `## [x.y.z] - YYYY-MM-DD`, with its link
  - The newest section is first
  - The groups are only `Added`, `Changed`, `Fixed`, `Deprecated`, `Removed` and `Security`
- [ ] Each outside term without a table row is necessary at this level (script shows them)
- [ ] The lines with "does not", "do not", "never", "no longer", "nothing", "without", "for now",
      "yet" and the other words of this type agree with section 3 (script shows them)
- [ ] The first paragraph tells the reader of that level the function of the part
- [ ] No row or sentence gives a fact that the reader of that level knows
- [ ] The root README has no code names and no text about the design
- [ ] No sentence tells about a function that the code does not have. No history. No plans
- [ ] All the facts of the previous text are in the new text, with their numbers, conditions and
      causes. You examined each new fact
- [ ] No personal data: you used `check_public_text.py --staged` and read its lines (public-text
      skill)
- [ ] Each new term is in `reference\terms.md` and in the table of each README that uses it
- [ ] A fact of more than one variation has the same text for each variation, and the doc of each
      variation gives it
- [ ] Only the section "Headsets and games" of the root README has numbers of one headset or one
      game. The findings files have the other numbers (section 7)
- [ ] The README, `CONTRIBUTING.md` and the dev skill changed together (dev skill, "Docs move with
      the code")
- [ ] A change for users has one to three lines in the Changelog section of its pull request, and
      one type label. Other pull requests have the label `documentation` or `maintenance` ("The
      changelog")
- [ ] The commit subject is `docs(<scope>): what changed`
