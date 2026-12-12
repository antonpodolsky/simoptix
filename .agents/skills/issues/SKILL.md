---
name: issues
description: SimOptix's GitHub issues and the comments on them. The title, the first lines, the measured facts, where to look, the acceptance criteria and the labels of an issue. The comments, and the procedure to post an issue or a comment. Use this skill when you write or edit an issue, or a comment on an issue.
---

# Issues and comments

Use this skill when you write or edit an issue, or a comment on an issue.

Also use these skills and files:

- `.agents\skills\dev\reference\terms.md` contains the repo's terms.
- Write the issue or the comment as the writing skill (`.agents\skills\writing\SKILL.md`) instructs.
- The public-text skill (`.agents\skills\public-text\SKILL.md`) specifies the information that must
  not go into the repo or GitHub, and the check before you post. Read it too.
- The pull-requests skill (`.agents\skills\pull-requests\SKILL.md`) is for pull requests and commit
  messages.

## The reader of an issue

The reader of an issue is the person or the AI agent who starts the work on it. In many cases, the
reader is an AI agent with no other context. Thus the issue contains all the information that is
necessary to start the work, and its acceptance criteria (**Done when**).

## The contents of an issue

- **The title** is `Area: what is wrong or wanted`. Example: `Telemetry: the reader drops LMU every
  5 s while the game is in its menus`.
- **The first lines** describe the problem or the wanted change, as the reader of the root README or
  the reviewer sees it. If the issue is a question, the first lines also state the
  information that is not known at this time.
- **Measured:** the facts, with their numbers, units and conditions.
- **Not the cause:** each possible cause that was ruled out, and the reason that it was ruled out.
- **The cause:** the cause, if it is known, and the measurement that shows it.
- **Where to look:** the files, the items to log, and the test that can show the problem. For a
  bug in the pipeline, specify the e2e scenario or the replay that must reproduce it (dev skill,
  "What gets a scenario").
- **Not checked:** the items that were not checked.
- **Related:** the issues and the pull requests that this issue uses, as `#<number>`.
- **Done when:** the issue's acceptance criteria, each as a check that a reader can do.

An issue about a wanted change has the sections **Why** and **What it must do**. They replace
**Measured** and **Not the cause**. Do not write a section that has no contents.

Plans are part of an issue: the methods to try, and their sequence.

## Labels

An issue has one type label: the label of the pull request that will do the issue's work.
The table of the labels is in `.agents\skills\dev\reference\release.md`, "The changelog, from each
pull request".

## Comments on an issue

- A comment adds facts, with numbers. Examples are a new measurement, a cause that is now known, and
  a test that now fails.
- A comment does not repeat the issue.
- When a comment changes the issue's subject, also change the issue's text. Thus the text
  stays correct for the next reader.

## The procedure to post an issue or a comment

An AI agent posts an issue or a comment only when the maintainer instructs it to post.

1. Write the text into a file in a folder that is not in the repo. An example of this folder is the
   AI agent's scratch folder.
2. Post the text from the file:

   | Text | Command |
   |---|---|
   | A new issue | `gh issue create --title "<title>" --label <label> --body-file <file>` |
   | A change to an issue | `gh issue edit <number> --body-file <file>` |
   | A comment on an issue | `gh issue comment <number> --body-file <file>` |

## Examples

| Bad | The problem | Good |
|---|---|---|
| `Flicker bug` | No area, and no description of the problem that a person sees | `OpenXR Mirror: one frame after a game stall shows the game's image half drawn` |
| The problem occurs frequently | No numbers | The game frame before it arrived after a stall of 64 ms. This stall is the longest in the recording |
| Fix the flicker | A reader cannot check it | In an e2e scenario with a stall and then two frames that arrive at the same time, no frame is half drawn |
