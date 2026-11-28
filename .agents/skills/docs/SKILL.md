---
name: docs
description: Writing SimOptix's documentation. Use whenever a README, CONTRIBUTING.md, AGENTS.md, a file of the skills in .agents\skills\, or a pull request's Changelog lines are written or changed.
---

# Writing SimOptix's documentation

Use this whenever a README, `CONTRIBUTING.md`, `AGENTS.md`, a file of the skills (`.agents\skills\`),
or the Changelog lines of a pull request are written or changed. The maintainer's priorities: plain English at the reader's level, short, precise,
and only what exists.

Legal text is exempt from every rule here: `LICENSE`, `THIRD_PARTY_NOTICES.md`, the notice under
"Licence" in the root `README.md`, and the files in `third_party\`.

Code comments are text too. They follow the technical-term rule ("State the facts, plainly", below) and
rule 6, as the code-style skill says ("Comments"). The code itself follows none of the rules on wording
("The rules on wording are for text", below).

## State the facts, plainly

This comes before every other rule. A sentence states facts in the plainest words that state them.
It doesn't try to sound good.
- **List the facts first, then write them down.** For the root README's opening the facts are: what
  SimOptix is, who it is for, that it comes as OBS Studio plugins, what each plugin adds, and what
  they work with. The sentence holds those and nothing else.
- **Use the plain verb.** "VR Mirror adds sources", not "brings the headset view into OBS". "The tools
  are available as OBS Studio plugins", not "it comes as". No metaphors, no smoother synonyms.
- **Name things.** Say "the tools", "VR Mirror", "the G-meter", not "it" or "this" when the reader
  would have to work out what is meant.
- **Use the reader's own terms.** An OBS plugin adds a **source**. Pimax Play's setting is **Render
  Quality**. Never write around a word the reader uses every day.
- **Every text except the root README uses the technical term.** The root `README.md` and the
  changelog are written for users, in everyday words (dev skill, "Talk in plain words"). Every other
  text is technical: the plugin READMEs, every other doc, the skills and every code comment. Each
  names a thing by its standard term in git, GitHub, Windows, Direct3D, OpenXR, OBS, C++ or the tool
  in question. A figure of speech, an everyday paraphrase or a word of the writer's own never stands
  in for it:
  - "the app sends the agent a message", not "the agent hears from the app"
  - "a squash merge", not "GitHub folds the branch into one commit"
  - "the render thread blocks on the mutex", not "the render thread waits its turn"
  - "the layer intercepts OpenXR calls only in a process named `Le Mans Ultimate.exe`", not "the layer
    wakes up only in LMU"
  - "`Pipeline::Update` passes it one record for each output frame", not "the glue hands it one record
    per output frame"

  A term the reader of that level may not know gets a row in a terms table (rule 2). It isn't replaced.
  In the plugin READMEs a technical term doesn't mean a code name. Settings keep their on-screen names
  (rule 7).
- **Keep a professional tone.** State a rule as what the project does or requires, in a neutral
  sentence, with its reason. No slogans or blunt commands as a bold lead ("Never touch the game"),
  and no dismissive asides ("There are no unit tests, and none are wanted").
- **The rules on wording are for text.** They cover the docs, the skills and code comments, never the
  code. Names of types, functions, members, variables and parameters, and the code's structure, follow
  professional C++ practice and the code-style skill's "Names". A callback type is named a callback
  (`ReaderCallback`), never "news" (`ReaderNews`), and a parameter that says a reader is connected is
  `connected`, never `there`.
- **The rules below serve this one.** If applying a rule makes a sentence vaguer, the rule is being
  misapplied. Avoiding jargon never means avoiding a word the reader knows. A product description never
  means adding how the product behaves.

The root README's opening, as the maintainer wrote it, is the model:

> SimOptix is a set of sim racing tools for capturing stabilized VR footage and overlays.
> The tools are available as OBS Studio plugins: VR Mirror adds sources with the stabilized headset
> view, and Overlays adds a G-meter source. Both work with Le Mans Ultimate (LMU) and Pimax headsets.

## The maintainer's wording and edits

- **Wording the maintainer gives is used as it is.** Fix only a plain typo, and say which.
- **When the maintainer points at a phrase, change that phrase only.** Don't rewrite the sentence or
  the paragraph around it. Show the result before changing anything else.
- **Before changing a passage the maintainer has edited, read its history** (`git log -p`). Don't put
  back what the maintainer took out.
- **Getting it right is the writer's job, not the maintainer's.** Don't hand the work back by asking
  for wording, or by offering versions to pick from. List the facts, check them in the code and the
  history, and write the plain sentence. Ask only about a fact that the repo and its history can't
  answer.

## Who reads what

People come to this repo because they play VR sim racing games. They know VR, their headset and its
software, OBS, and what stabilized footage is and why raw headset footage needs it. Many have used
OpenXR tools and API layers such as OpenXR Toolkit. Write for that reader. Plain doesn't mean dumbed
down: never explain what this reader already knows, and never talk down to them.

Docs get more technical the deeper they sit. Each level may assume everything the level above it
assumes.

| Level | Reader | What it may assume, without explaining |
|---|---|---|
| Root `README.md` | A VR sim racer who found the repo | VR, headsets, Pimax Play and its Render Quality, OpenXR and API layers, OBS and its sources, Le Mans Ultimate (LMU), Easy Anti-Cheat, frame rates, stabilization. No code names and no design talk |
| `CHANGELOG.md`, and the Changelog section of each pull request | The same reader, deciding whether to update | The same as the root README ("The changelog", below) |
| Plugin READMEs (`vr_mirror\obs_plugin\`, `overlays\`) | That reader, setting the plugin up and using it | The same, plus OBS's own settings and log. Settings by their on-screen names. Each thing by its technical term ("State the facts, plainly") |
| Part READMEs (`vr_mirror\core\`, `vr_mirror\frame_sources\`, `shared\telemetry\`, `vr_mirror\e2e\`, ...) | A contributor who reads the code | C++, Windows, Direct3D 11, shaders, quaternions, swapchains, shared memory, threads. Defines the terms coined here |
| Stage and detail READMEs (`vr_mirror\core\pipeline\<stage>\`, `overlays\gmeter\design\`) | A contributor changing that part | The parent README too |
| `CONTRIBUTING.md` | A first-time contributor | Git, a C++ toolchain, and the root README |
| `HOW_SIMOPTIX_IS_BUILT.md` | Anyone who wants to know how SimOptix is built | The same as `CONTRIBUTING.md` |
| Skills (`.agents\skills\`: each `SKILL.md`, the dev skill's `reference\` and `findings\`) | The maintainer, contributors and AI agents working on the repo | Everything above, and the terms in `reference\terms.md`. Technical, but still clear and structured |

## Rules

1. **Start with what the thing is and does.** The first paragraph of every README says what the part
   is for, to the reader of that level. The root README starts with a product description with almost
   no technical jargon. No tagline, no noun stack.
   - The root README's opening says what SimOptix is and what its parts are, and nothing more ("State
     the facts, plainly", above). How a part behaves (the horizon held level, the G-meter in step with
     the video) goes under "What you get" or in that part's README.
2. **Define a term before its first use, in a terms table, when the reader may not know it.**
   - Every term coined in this repo counts: "arrival slot", "display slot", "drawn pose", "display
     grid", "slot check" and the like. They are in `.agents\skills\dev\reference\terms.md`, "Terms
     coined in this repo".
   - An outside term counts when the reader of that level may not know it ("client mirror", "PVR",
     "performance counter" in a part README). `terms.md`, "Outside terms", lists them.
   - Never define what the reader of that level knows: VR, headset, OpenXR, OBS, LMU, Easy Anti-Cheat
     and Render Quality for everyone, and C++, shaders and quaternions for contributors. A table of
     basics reads as if the reader had never heard of VR.
   - A coined term that is also a name OBS shows, such as Look-ahead (a choice of VR Mirror's
     Smoothing), needs no table where the text uses it as that name. The root README and
     `CHANGELOG.md` describe it as a setting, in the sentence that names it. A table there would be
     too low level for their reader. `check_docs.py` lists these names in `ON_SCREEN_NAMES`.
   - The table is `| Term | Meaning |`, after the opening paragraph and before the first use. It
     holds only the terms that document uses. Every README defines the coined terms it uses, even if
     a parent README defines them too. Dev skill files link to `reference\terms.md` in their first
     lines instead.
   - The opening paragraph may use a term only if it explains it in the same sentence.
   - Once a table defines a term, the text doesn't explain it again.
   - A new term goes into `reference\terms.md` and into the table of every README that uses it.
   - One word, one meaning, everywhere. Never two names for one thing.
3. **Describe only what exists.**
   - When describing the code, say what it does, not what it doesn't do: no "doesn't do X", "never
     does Y", "no longer", "unlike before". Those are leftovers of development decisions.
   - These are not such leftovers, and stay:
     - rules and prohibitions for contributors ("Don't inject code into the game", "Never rename a
       setting key")
     - a stage's "Must not know" line, which the dev skill asks every stage README for
     - warnings ("The unsigned API layer is blocked by Easy Anti-Cheat")
     - facts about other software that the reader needs ("The Pimax runtime has no size option for
       its mirrors")
     - measured limits that matter to the reader, said as plain facts ("VR Mirror stabilizes the
       head's rotation. Leaning stays in the view as the game drew it")
     - what was not checked ("Not checked in a recording"). Never leave it out to sound sure
   - If the reader needs to know what the software works with, say it as a plain fact: "Works with
     Pimax headsets and Le Mans Ultimate". Don't say it as a limit: "Only Pimax is supported".
   - No history in READMEs: no dates of changes, no "was replaced", "used to". History lives in
     commit messages, and for users in `CHANGELOG.md` ("The changelog", below). Findings files keep
     measurements and dead ends, because those are measured facts, with no dates (public-text
     skill).
   - No plans, roadmap codes, "for now", "yet" or "being obtained".
4. **Cut what gives the reader nothing.** Count words ("two plugins", "in one repo"), "simply",
   "just", "note that", "as you can see", a sentence that restates its heading, and any statement
   that stays true for every project.
5. **No semicolons.** Split the sentence, or use a bullet list. Avoid colon chains and nested
   parentheses too.
6. **Concise, never at the cost of readability or nuance.**
   - Full sentences with a verb. No headline style, no item-name phrasing.
   - One statement per sentence, together with its reason, condition or example ("because ...",
     "when ...", "if ..."). Split a sentence when it makes two statements that stand apart. Never split
     a fact from its reason or its condition: the reader then has to put them back together.
   - About 25 words at most. A longer sentence is split where one statement ends and the next begins.
   - The sentences read as normal technical prose, not as a list of fragments.
   - If a sentence needs reading twice, rewrite it.
   - Say what happens, in the reader's terms, and give an example when a rule is abstract.
   - Shortening keeps the facts that make a statement true: its numbers and units, its conditions
     ("at Render Quality 1.0", "with Look-ahead"), its reasons ("because ..."), and its exceptions.
     Remove words, never these.
7. **No code names in text for non-programmers.** A code name is the name of a class, function,
   file or setting key, such as `PimaxSource` or `kDrawnPose`. In the root README and the
   plugin READMEs, say what the thing is instead: "the Pimax source", "the Stabilization Method setting". Give a
   file path only where the reader has to open that file. In READMEs for contributors, code names
   go in tables, next to a plain description.
8. **Avoid "picture" as a technical word.** Use the precise one:
   - **frame**: what the game draws for the headset, and its record
   - **eye image**, or **image**: the image of one eye in a frame, or any other image
   - **view**: what VR Mirror shows
   - **video**, **recording**, **stream**: what OBS outputs

   The code uses the same words (dev skill, "Words"). Log lines are quoted as the code writes them.
9. **Facts first.**
   - Check a claim against the code or a measurement before writing it. Say what was not
     verified.
   - A number carries its unit and, in findings, its conditions (headset, scenario, build). A build
     is named by its commit hash or pull request, never by a date.
   - Docs are public. Nothing personal goes in them: no secrets, tokens or values of environment
     variables, no local paths or machine names, no dates or clock times, and no recording names,
     tracks or cars. The public-text skill (`.agents\skills\public-text\SKILL.md`) has the full list
     and the check.
   - Keep every fact when rewriting. Remove fluff, not information.

10. **The same fact in the same words, for every variation.** Wherever the repo has more than one
    variation of something, a fact that holds for more than one of them is written the same way for
    each. Examples are the two plugins, the two sources, the frame sources, a stage's implementations,
    and the kinds of file in `%LOCALAPPDATA%\simoptix`.
    - Only the variation's own name or value changes ("The OBS log marks this plugin's lines
      `[simoptix_vr_mirror]`" and "... `[simoptix_overlays]`").
    - When one variation's doc states such a fact, the others' docs state it too, in the matching
      place (the Install section of each plugin README, say).
    - Change all of them in the same commit.
11. **What holds for one headset or one game goes in one place.** The size of the eye image, the
    canvases that are native and their zoom differ by headset, Render Quality and game. So do the
    field of view, the room at a zoom, the refresh rate the user sets for the headset, and how a game
    behaves (its sound's delay, when it picks its render size).
    - The root README's "Headsets and games" holds them in short tables: the games, the headsets, and
      for each measured headset its eye image sizes and suggested canvases. Each headset and game is a
      row, never a section of its own. The tables say what was measured, and nothing more.
    - Every other README, `CONTRIBUTING.md` and the dev skill's `SKILL.md` describe the sources in
      words that hold for every headset and every game ("a half-size copy of the left eye", "the left
      eye at full size", "the game queues up to two frames", "the headset's refresh rate"). They hold
      no number of one headset or one game, not even one that names its headset ("On a Pimax Dream Air
      in LMU, ..."). They point to that section where the reader needs the numbers.
    - The measurements behind those tables, and every other number of one headset or game, go in the
      findings files (`findings\<part>.md`), which name their conditions.
    - What only one game has stays named for that game: LMU's telemetry, race auto-record, Easy
      Anti-Cheat, and the API layer, which loads only in LMU. So does what a test simulates: the e2e
      fakes copy a measured headset and game.
    - A new headset or game gets its rows in those tables.

## Formatting

- **Headings:** sentence case, naming the content ("Settings", "Files"), not a teaser.
- **Tables** for reference: terms, files, settings, measures, options. A cell holds a phrase or
  two sentences. Longer explanations go in the text under the table.
- **Bullets** for parallel items, requirements, and what-it-checks lists. **Numbered lists** only
  for steps in order.
- **Prose** for explanations that have a cause and an effect.
- **Code blocks** for commands, file contents and log lines. Paths and names in backticks.
  One command per block when the reader will run it.
- Paths use backslashes, as the repo does. Relative links resolve from the repo's root.
- Write units with a space (`0.5 s`, `90 fps`, `2 GB`). Name the setting, not the key, when the
  reader sees it in OBS. Give the key in a table when the reader edits a file.
- Order inside a README: description, status or limits, terms, what it does or how to use it,
  settings, files.

## The changelog

`CHANGELOG.md` is the one document that holds history. It is written for users: the root README's
reader. It has one section per release, newest first, in the Keep a Changelog format.

- **Its lines are written in the pull request,** in the Changelog section of its description, with
  one label for their heading: `feature` (Added), `change` (Changed), `bug` (Fixed), `deprecation`
  (Deprecated), `removal` (Removed) or `security` (Security). The release
  script copies them into `CHANGELOG.md` at a release. Don't edit `CHANGELOG.md` in any other pull
  request.
- **Every change users notice gets lines, in the same pull request,** the way a README moves with the
  code. Users notice what they see, set, install or run, and how well it works. A pull request whose
  change only contributors notice is labelled `documentation` or `maintenance` and has none: tests,
  refactors, contributors' docs, the skills, the build, findings.
- **One to three lines per pull request,** each a bullet (`- `) with one change. Say what changed for
  the user, with its numbers and conditions, in the words of the root README. Use the names the user
  sees: the sources, the settings, the files they run or open.
- **The rules above apply,** with three changes. A line says what is new or different, because that
  is its job. It never says how the code did it. It gives no pull request numbers or commit names.

| Bad | Why | Good |
|---|---|---|
| Build: each DLL carries the version in its version resource | A commit subject, for developers | Windows shows SimOptix's version in each plugin's Properties, under Details |
| Fixed the install | Doesn't say what was wrong, or for whom | `build.bat install` makes the plugin's folders on a PC that has none |
| Refactored the frame ring into its own file | Users notice nothing. Label it `maintenance`, with no lines | (no line) |

## Findings and reference files

The dev skill's files are read by people and agents in the middle of work. They need the facts fast.
- **Findings** (`findings\<part>.md`): one section per subject. Inside it, one bullet or short
  paragraph per finding, with what was measured or tried, the numbers with their conditions, the
  build (a commit hash or pull request), and the conclusion. No dates: a recording or a driving
  session is named by what it shows or by a letter, never by its file name, date, track or car, and
  a run by its number (public-text skill). A dead end says why it was dropped, with the measured reason. Keep the
  history a measurement needs ("before the fix: 1.6 %, after: 0 %"), and nothing else.
- **Reference** (`reference\*.md`): procedures as numbered steps, options and file formats as
  tables, and the reasons a step exists.

## Examples

| Bad | Why | Good |
|---|---|---|
| Two OBS plugins, in one repo. | "Two" and "in one repo" tell the reader nothing | SimOptix adds sources to OBS Studio |
| Neither needs the other: each builds, installs and runs alone. | States a design decision, and what the code doesn't do | (delete) |
| **Never touch the game.** | A slogan, not a professional statement of the rule | **The game is accessed only through official interfaces.** |
| There are no unit tests, and none are wanted. | A dismissive aside | SimOptix is tested by an end-to-end suite rather than by unit tests. |
| Stabilized VR footage of sim racing for recording and streaming | Reads like an item name | SimOptix is a set of sim racing tools for capturing stabilized VR footage and overlays |
| It works as plugins for OBS Studio, the free program for recording and streaming video | Explains OBS to people who use it | It works as plugins for OBS Studio |
| Its Overlays plugin draws a G-meter over the video, in step with it (in the root README's opening) | A detail of how a part behaves, in the opening | The tools are available as OBS Studio plugins: VR Mirror adds sources with the stabilized headset view, and Overlays adds a G-meter source |
| It comes as OBS Studio plugins | "It" and "comes as" leave the reader to work out what is meant | The tools are available as OBS Studio plugins |
| Its VR Mirror plugin brings the headset view into OBS Studio | Writes around the OBS term the reader knows | VR Mirror adds a source with the stabilized headset view |
| A terms table with "LMU: Le Mans Ultimate" and "OpenXR: the open standard that a VR game uses to talk to the headset's software" | Defines what every VR sim racer knows | (no row) |
| OpenXR calls this kind of add-on an "API layer": it sits between the game and the runtime | Explains what the reader knows | An API layer that OpenXR loads into LMU |
| Then Gauss-Newton fitting, which refines the move step by step, runs on both patches | Explains a standard method to a contributor | Then a Gauss-Newton fit runs on both patches |
| Pimax Mirror takes the game's view from Pimax's software | Loses the fact that matters: the size | Pimax Mirror takes the half-size copy of the left eye that Pimax Play makes |
| OpenXR Mirror shows the left eye the game draws, 5084×4168 in LMU | One headset's number, in a description of every headset (rule 11) | OpenXR Mirror shows the left eye the game draws, at full size |
| Raise Render Quality: LMU draws 1.56× the pixels at 1.25 | One game, in advice for every game (rule 11) | Raise Render Quality: the game draws 1.56× the pixels at 1.25 |
| Record at 90 fps, the game's own rate | The rate is the headset's, which the user sets (rule 11) | Set OBS's frame rate to the headset's refresh rate |
| On a Pimax Dream Air in LMU, a copy takes 84.8 MB (in the OBS plugin README) | A labelled number of one headset and game, outside the root tables (rule 11) | A copy takes 4 bytes per pixel. The 84.8 MB goes in the findings |
| Depends on: plain data | Replaced the stage's "Must not know" rule, which the dev skill asks for | **Must not know:** PVR calls, threads, the frame's image, or anything later in the pipeline |
| Two sources, the same but for where their picture comes from | Confusing | Two sources show the same view. They differ in where the game's image comes from |
| Both read the game's telemetry through one reader for the whole of OBS | Internal design in the root README | The G-meter and race auto-record read the same game data |
| `The delay costs memory; Look-ahead needs 1.1 GB.` | Semicolon | The delay costs video memory. Look-ahead needs 1.1 GB. |
| The slot check re-times a frame to its arrival slot | Coined terms undefined | Define "slot check" and "arrival slot" in the terms table first, then use them |
| It never makes the game wait. | Describes the code by what it doesn't do | It copies each frame after the game has sent it to the headset. |
| For now the layer works only offline | A plan word, and a limit | The layer works in LMU started without Easy Anti-Cheat, which means offline |

Code comments follow the same rules. Each bad comment below avoids a term that C++, JSON or the code
already has:

| Bad | Why | Good |
|---|---|---|
| `` // The source named `name` in a saved scene collection, as text: its object in the collection's list of sources, at depth 2. The scene's items have the same names, deeper. Empty if there is none. `` | "As text", "its object", "at depth 2" and "deeper" describe JSON, an object, an array and its nesting without those words. The second sentence doesn't say why the scene items matter | `` // Returns the JSON object of the source named `name` from the scene collection's top-level "sources" array, as a string. It looks only in that array, because scene items in each scene's "items" array can have the same name. Returns "" if no source has that name. `` |
| `// Who hears the reader's news (the layer's log). Before Start.` | "Hears" and "news" stand in for a callback. "Before Start." is a fragment | `// Sets the callback that the publisher calls when VR Mirror starts or stops reading the frames, or turns its Debug setting on or off. The layer's log uses the callback to decide whether to write its lines. Call it before Start.` |
| `// With no reader there, the last one's word stands.` | "There" and "word stands" stand in for "connected" and the mode the reader set | `// When no reader is connected, the log keeps the mode that the last reader set.` |
| `// Debug as told to the telemetry.` | "As told to" hides which call passed the value | `` // The Debug value this meter last passed to `Telemetry::HoldDebug`. `` |
| `// The news first: the line below is logged as the reader's Debug now says.` | "News" stands in for the callback, and the reason for the order is left to the reader | `// Call the callback before logging, so that the log line below is already written or dropped according to the new Debug setting.` |

## Checklist before committing docs

Run the check script from the repo's root:

```
python -I .agents\skills\docs\check_docs.py
```

It checks the items marked "(script)" and lists the lines to review for those marked "(script lists
them)". A clean run is not the end. Read the rest yourself.

- [ ] Each changed sentence states its facts in the plainest words: plain verbs, things named, the
      reader's own terms ("State the facts, plainly")
- [ ] In every text except the root README and the changelog, each thing has its technical term,
      never a figure of speech or a paraphrase ("State the facts, plainly")
- [ ] The tone is professional: no slogans, blunt commands as bold leads, or dismissive asides
- [ ] Only what the maintainer pointed at changed, and their wording is used as given
- [ ] No semicolons outside code blocks, inline code and legal text (script)
- [ ] Every relative link and every repo path in backticks resolves (script)
- [ ] Every coined term of `reference\terms.md` has a row in a terms table at or before its first
      use (script)
- [ ] `CHANGELOG.md` has the release script's form: each section `## [x.y.z] - YYYY-MM-DD`, newest
      first, with its link, and only the groups Added, Changed, Fixed, Deprecated, Removed and Security (script)
- [ ] Outside terms used without a table row: needed at this level? (script lists them)
- [ ] "doesn't", "never", "no longer", "not yet", "for now" lines reviewed against rule 3 (script
      lists them)
- [ ] The first paragraph says what the thing is, for the reader of that level
- [ ] No row or sentence explains what the reader of that level already knows
- [ ] The root README has no code names and no design talk
- [ ] No statement of what the code doesn't do. No history. No plans
- [ ] Each sentence makes one statement with its reason or condition, and is understood on the first
      read. No sentence over about 25 words, no headline-style fragments, no fact split from its
      reason (rule 6)
- [ ] No fluff: count words, "just", "simply", restated headings
- [ ] Every fact of the old text survives, with its numbers, conditions and reasons, and every new
      fact was checked
- [ ] Nothing personal: `check_public_text.py --staged` run, and its lines read (public-text skill)
- [ ] A new term is in `reference\terms.md` and in each README's table that uses it
- [ ] A fact shared by several variations (both plugins, both sources, the kinds of file) reads the
      same for each, and every variation's doc states it
- [ ] No README outside the root README's "Headsets and games" holds a number of one headset or one
      game, labelled or not. Those numbers are in the findings (rule 11)
- [ ] The matching README, `CONTRIBUTING.md` and the dev skill changed together (dev skill, "Docs move
      with the code")
- [ ] A change users notice has one to three lines in its pull request's Changelog section and one
      type label. Any other pull request is labelled `documentation` or `maintenance` ("The
      changelog")
- [ ] The commit subject is `docs(<scope>): what changed`
