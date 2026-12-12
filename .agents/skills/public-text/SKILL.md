---
name: public-text
description: The information that must stay out of all public text of SimOptix. Public text is the repo's files (READMEs, all Markdown, findings, code and comments, the scripts' help text, test data, file names), commit messages, branch names, and the issues, pull requests, comments and releases on GitHub. Personal information, the contributor's PC, the AI agent's work, and the check before you commit or post. Use this skill when you write a text that you commit, push or post.
---

# The information that stays out of public text

Use this skill when you write a text that you commit, push or post. This skill specifies the
information that must stay out of all public text. `.agents\skills\dev\reference\terms.md` contains
the repo's terms.

## Public text

All items that go out of the PC, and all items in the repo, are public:

- All files in the repo:
  - the READMEs and all other Markdown files
  - the skills and their findings
  - the code and its comments
  - the help text of the scripts
  - test data, for example the headers of the replays
  - the names of the files and the folders
- Commit messages, branch names and tags.
- On GitHub: issues, pull requests, comments, labels, release notes and the files of a release.

## Personal information

Do not put this personal information into public text:

- **Recording file names.**
- **Dates and clock times,** also of the work on the code.
  - Identify a build by its commit hash or its pull request (`6638ff6`, `#22`).
  - Identify a run by its number ("run 8").
  - Identify a time by the change at that time ("before the full-size copy", "traces with 18
    columns").
- **How long a session continued,** also as a number of frames or ticks, when the text near it
  reveals when or where the session was.
- **The track, the car,** and all other information that reveals when a session was.
- **Local paths, user names, machine names, email addresses, tokens,** and the values of
  environment variables.
- **Images** that show this information.

Describe only the parts of the setup that are necessary for the text: "one recording, OpenXR Mirror
on Look-ahead, 4K canvas".

Identify a recording or a session by the items that it shows ("the dust replay", "a race
with late frames"), or by a letter ("race A"). Do not use a date or a file name for this.

## Information that can stay

This information can stay in public text:

- The name of a contributor in the copyright lines and in the sign-off.
- Commit hashes, the numbers of pull requests and runs, and the numbers that the e2e suite measures.
- The date of a release in `CHANGELOG.md`.
- Legal text (`LICENSE`).
- Dates that are data and not a time of work: a placeholder (`YYYY-MM-DD`), or the constant date
  in the file names of a test.
- Necessary times in a video (`18:31`), when the text does not contain the file name or the date of
  the recording.
- Paths in the repo, and the folders that are the same on all PCs (`%LOCALAPPDATA%\simoptix\`, the
  OBS's plugin folder, `Program Files`).

Keep the information about a session in the local reports and in the data folder (dev skill, step
5).

## The contributor's PC, and the AI agent's work

Do not put this information into public text:

- **The PC:** its folders, their owners and permissions, the software on it, and the errors on it.
- **The AI agent's work:** its notes, its memory and the other AI agent sessions.
- **The history of the work:**
  - the user's instructions to the AI agent
  - a plan or a previous instruction that the result is different from
  - the items that were "found along the way"

An AI agent tells its user this information in chat.

## The check before you commit or post

1. Run the check script from the repo's root:

   | Text | Command |
   |---|---|
   | The staged changes, before each commit | `python -I .agents\skills\public-text\check_public_text.py --staged` |
   | A commit message or a pull request's description, before you post it | `python -I .agents\skills\public-text\check_public_text.py --pr-text <file>` |
   | An issue or a comment, before you post it | `python -I .agents\skills\public-text\check_public_text.py <file>` |
   | The commit messages of a branch, before you push it | `python -I .agents\skills\public-text\check_public_text.py --commits main..<branch>` |
   | A pull request or an issue on GitHub | `python -I .agents\skills\public-text\check_public_text.py --pr <number>` or `--issue <number>` |
   | All files in the repo | `python -I .agents\skills\public-text\check_public_text.py --repo` |

2. Read all of the text again, for each item in this skill's lists. When the script finds no
   problems, also do this step.

The script shows these types:

| Type | The script finds |
|---|---|
| `TOKEN`, `EMAIL` | A GitHub token or an API token. An email address that is not in a `Signed-off-by:` line. The run fails with these two types |
| `DATE`, `TIME` | `2026-11-08`, `8 November`, `21:14` |
| `RECORDING` | The file name of a video with a number in it, for example the date and the time from OBS |
| `LENGTH` | Numbers of frames, ticks, events or laps, and minutes or hours |
| `TRACK_CAR` | LMU's tracks and car makes |
| `PATH` | A drive letter that is not in a folder that is the same on all PCs, and a user folder |
| `PC`, `THE WORK` | Folders that were recreated, "access is denied", owners. Other sessions, notes, memory, "along the way" |
| `PLAN` | "Next step", "follow-up", "later", "once ... is on main". The script finds this type only with `--pr-text`, `--pr` and `--commits` |

## Examples

| Bad | The problem | Good |
|---|---|---|
| Seen in `<date> <time>.mp4` at 21:14, in the Porsche at Spa | A recording file name, a clock time, a car and a track | Seen in one recording, OpenXR Mirror on Look-ahead |
| `- 2026-03-14, a race at Sebring, 52 min` (in a findings file) | The date, the track and the length of a session | `- race A, the longest of four sessions` |
| The second start, at 21:05 | A clock time of a session | The second start, with the load note |
| `// Measured 2026-03-14 on six eye images read from the layer` (in a code comment) | A date of work | `// Measured on six eye images read from the layer` |
| `## The baseline (2026-03-14)`, `Until 2026-03-14 the trace had 18 columns` (in the skills) | Dates of work | `## The baseline`, `Traces with 18 columns, the oldest,` |
| The flicker came 41312 frames into the session | The number reveals how long the session continued | The flicker is one output frame, after a 64 ms stall |
| `# A recording '<date> <time>.mp4' (OBS names files ...)` in the help text of a script | The file name of a recording, in the code | `# A recording 'YYYY-MM-DD HH-MM-SS.mp4'` |
| A process with administrator rights made the plugin folders again | Information about the contributor's PC | (delete, and tell the user in chat) |
| I wrote a note in my notes folder | The AI agent's notes | (delete) |
| You told me to use the pull request's description, not fragment files | The history of the work | (delete) |
