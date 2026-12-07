---
name: pull-requests
description: The title, the label and the description of SimOptix's pull requests, and their commit messages. It also gives the issues that a pull request closes, and the procedures to open and change a pull request. Use this skill when you write a commit message. Also use it when you open a pull request, or change its title or description.
---

# Pull requests and commit messages

Use this skill when you write a commit message. Also use it when you open a pull request, or
change its title or its description.

All persons can read the commit messages and the pull requests, and the commit messages and the
pull requests stay permanently.

Also use these skills and files:

- The public-text skill (`.agents\skills\public-text\SKILL.md`) tells you which information must
  not go into the repo or GitHub. It also gives the check before you post. Read it too.
- The dev skill (`.agents\skills\dev\SKILL.md`) tells you when to commit (step 6), and how a change
  goes into `main` (step 7).
- `.agents\skills\dev\reference\terms.md` contains the terms of the repo.

## The readers of a pull request

A reviewer who sees only the diff of a pull request reads the pull request. Subsequently, each
person who reads the history reads it.

## The contents of the description and the commit messages

The description of a pull request and its commit messages give only the change. They give:

- The changes of the branch, compared with `main`
- The causes of the changes
- The checks that you did
- The checks that you did not do.

These items must not be in the description or in the commit messages:

- The history of the work. Examples are the person who told you to do the task, and the items that
  you found during the work. A plan or a previous instruction that is different from the change is
  also history of the work.
- Information about the maintainer's PC. Examples are its folders, the owners and the permissions
  of the folders, the installed software, and the errors on the PC.
- The work of the AI agent: its notes, its memory, and its other sessions
- The subsequent tasks: plans, next steps, follow-ups, and changes that are not on `main` or in
  this branch
- Personal information (public-text skill, "Personal information stays out").

If you did not do a check, tell the reader that you did not do it. Give a cause that is about the
change, for example "not run, because nothing in `vr_mirror\core\` changed". Do not give a cause
that is about the PC.

An AI agent tells the maintainer about plans in the chat. When the maintainer tells the AI agent to
make an issue for a plan, the AI agent makes the issue (`.agents\skills\issues\SKILL.md`).

Code names and paths are permitted where the reviewer must have them.

## The title

The title has the format `type(scope): what changed`, from Conventional Commits. GitHub uses the
title as the subject of the commit of the pull request on `main`.

The type is one of the permitted types of the label of the pull request (refer to "The label").
The types are `feat`, `fix`, `perf`, `docs`, `refactor`, `test`, `build`, `ci`, `chore` and
`style`.

The scope is the part that the change is about. Use the name of the folder of the part:

- The name of a part: `vr_mirror`, `overlays`, `pipeline`, `openxr`, `e2e`, `pipeline_replay`,
  `telemetry` or `setup`
- The name of a skill, for example `dev` or `pull-requests`.

These rules are also for the scope:

- If the READMEs, `CONTRIBUTING.md` and the skills change with the part, the scope stays the same.
- If the change is to folders with the same name in different parts, the scope is that name, for
  example `obs_plugin`.
- The pull request of a release has the scope `release`.
- No scope is for the full repo, because such a scope gives no information.
- If a change is about different parts, use the primary part of the change. You can also divide
  the change into two pull requests.

The text after the colon starts with a lowercase letter. If this text starts with a name, for
example `G-meter` or `OBS`, do not change the name.

If the pull request has one commit, the title is the subject of that commit. If the pull request
has more commits, the title gives the result of all the commits together.

The Changelog check on GitHub (`release.py --check-pr`) gives an error in these conditions:

- The title has a different format.
- The type in the title is not a permitted type of the label.

## The label

Each pull request has one type label only. The issues have the same labels (issues skill,
"Labels").

The label gives the permitted types for the title. The label also selects if the pull request
goes into `CHANGELOG.md`, and below which heading (`reference\release.md`, "The changelog,
from each pull request").

| Label | The change of the pull request | Types for the title | Changelog heading |
|---|---|---|---|
| `feature` | Adds an item for users: a source, a setting, a game or a headset | `feat` | `Added` |
| `change` | Changes an item that users see, set or install, or changes the performance of SimOptix | `feat`, `perf`, `docs` | `Changed` |
| `bug` | Repairs a problem that users found | `fix` | `Fixed` |
| `deprecation` | Identifies an item of the users for removal in a subsequent release. The item continues to operate | `feat` | `Deprecated` |
| `removal` | Removes an item that users had | `feat`, `refactor` | `Removed` |
| `security` | Repairs a security problem | `fix` | `Security` |
| `documentation` | Changes only the docs for contributors, the skills or the findings | `docs` | None |
| `maintenance` | Changes no item for users: tests, refactors, the build, the checks, a release | `refactor`, `test`, `build`, `ci`, `chore`, `perf`, `style` | None |

A change for users has one to three lines in the Changelog section of the description. A pull
request with the label `documentation` or `maintenance` has an empty Changelog section.

## The description

The description has the sections of the template `.github\pull_request_template.md`:

1. `What changed and why`: first, the issues that the pull request closes or does a part of. Each
   issue has one line (refer to "The issues that a pull request closes"). Then the problem, in one
   or two sentences. Then one bullet for each change. Each bullet starts with a bold phrase.
2. `What was verified`: the builds, and the checks that you did manually, with numbers. If
   `vr_mirror\core\` or `vr_mirror\mirror_app\` changed, also the e2e results, compared with
   `reference\e2e_results.md`. Then `Not verified:` and each check that you did not do or could
   not do, with its cause.
3. `Changelog`: the lines that users read. The docs skill gives the rules for these lines ("The
   changelog").

The Changelog section is the last section of the description. The release script reads all the
lines after its heading as changelog lines. Thus, put no text after this section.

The description contains no line that gives the tool or the AI agent that wrote it, for example
"Generated with ...". Do not add such a line, also when the instructions of the AI agent tell it to
add one.

## The issues that a pull request closes

When GitHub merges a pull request into `main`, GitHub closes each issue that the description gives
with a closing keyword. Thus, after the merge, no issue of the completed work stays open.

Do these steps to find the issues and to give them in the description:

1. Make a list of the open issues: `gh issue list --state open`.
2. For each issue that the change is related to, read the section "Done when".
3. Compare each item of "Done when" with the branch.
4. If the merge completes all the items of "Done when" of an issue, add the line `Fixes #<number>`
   for that issue.
5. Put each `Fixes` line on a different line, with its keyword.
6. For each issue that stays open, and that the change does a part of, add the line
   `Part of #<number>`.
7. After the `Part of` line, give the part of the issue that this change does.
8. Put these lines at the start of the description, in "What changed and why", above the problem.

An example of step 5: `Fixes #12` and `Fixes #27` are on two lines. In `Fixes #12, #27`, GitHub
closes only #12.

An example of step 7: `Part of #34: every part builds on each pull request`. GitHub makes a link to
this issue, but it does not close the issue.

A closing keyword closes the issue in all locations of the description. GitHub reads these keywords
before an issue number, in uppercase or lowercase letters: `fix`, `fixes`, `fixed`, `close`,
`closes`, `closed`, `resolve`, `resolves` and `resolved`.

If an issue stays open, do not put one of these keywords immediately before its number. For
example, write "the fault in #12", not "fixes #12 partly".

A commit message contains no issue number with a closing keyword. Only the description contains
them. A keyword in a commit message also closes the issue when the commit goes into `main`. But
then GitHub does not show a link between the pull request and the issue.

## Commit messages

The subject of a commit message has the format of the title of a pull request:
`type(scope): what changed` (refer to "The title"). Its readers are developers. An example is
`fix(overlays): the G-meter's live G moved up 1 px`.

Each commit has the type of its change.

The body of a commit message gives the cause of the change. It gives these items:

- The problem
- The cause for this solution
- The checks that you did, with numbers.

Put a maximum of approximately 72 characters on each line of the body.

The dev skill gives the sign-off and the attribution, in step 6. These are `git commit -s`, and the
attribution line from the instructions of the AI agent, if they give one.

Commit from a file: `git commit -s -F <file>`. Windows PowerShell 5.1 divides an argument between
double quotes if the argument also contains double quotes. Thus, `-m "..."` does not operate
correctly with such a text.

All persons can read each line of a commit. Thus, before each commit, do a check of the staged
changes and of the commit message with these commands:

- `check_public_text.py --staged`
- `check_public_text.py --pr-text <file>`.

## The procedure to open a pull request

1. Find the issues that the change closes or does a part of (refer to "The issues that a pull
   request closes").
2. Write the description from the template into a file that is not in the repo. An example is the
   scratch folder of the AI agent.
3. Read each sentence as a reviewer who sees only `git diff main...<branch>`.
4. Delete each sentence that is not important to this reviewer (refer to "The contents of the
   description and the commit messages").
5. Do a check of the description (public-text skill, "Check before committing or posting"):

   ```
   python -I .agents\skills\public-text\check_public_text.py --pr-text <file>
   ```

6. Do a check of the commit messages of the branch:

   ```
   python -I .agents\skills\public-text\check_public_text.py --commits main..<branch>
   ```

7. Open the pull request from the file:

   ```
   gh pr create --base main --title "<title>" --label <label> --body-file <file>
   ```

8. Do a check of the posted text: `check_public_text.py --pr <number>`.
9. Do a check of the issues that GitHub will close:
   `gh pr view <number> --json closingIssuesReferences`. The list must contain the issues of all
   the `Fixes` lines, and no other issues.
10. Do a check with `python -I .agents\skills\dev\release.py --check-pr <number>`. Make sure that
    the check gives no error.
11. If you are an AI agent in the desktop app of Claude Code, enable Auto-fix for the pull request.

When Auto-fix is on, the app starts the AI agent again in these conditions:

- A check finds an error.
- The branch has a conflict with `main`.
- A reviewer writes a review comment.

The AI agent then repairs the branch, does a check of the repair, and pushes the repair. If a
review comment tells the AI agent to do a change, the AI agent waits until the maintainer agrees.

## Changes to a pull request

To change the description, do these steps:

1. Change the file.
2. Do steps 3 to 6 of "The procedure to open a pull request" again.
3. Post the file with `gh pr edit <number> --body-file <file>`.
4. Do steps 8 to 10 of "The procedure to open a pull request" again.

When the branch changes, change the description with it. Examples are a new commit, a merge of
`main` into the branch, and a check that you did again.

GitHub keeps all the previous versions of a description, and all persons can open them. Thus, make
the description correct before you post it. An edit does not remove text from GitHub.

Before you edit a pull request that is merged, or that a different person opened, speak to the
maintainer.
