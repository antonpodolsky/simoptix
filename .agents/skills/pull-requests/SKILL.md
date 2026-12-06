---
name: pull-requests
description: The commit messages and the pull requests of SimOptix. The title, the description from the template, the label, and the issues that a pull request closes. The text that must not be in them, and the checks before you post. Use this skill when you write a commit message. Also use it when you open a pull request, or edit its title or description.
---

# SimOptix's pull requests and commit messages

Use this skill when you write a commit message, or when you open or edit a pull request.
- The terms of this repo are in `.agents\skills\dev\reference\terms.md`.
- All persons can read the commit messages and the pull requests, and they stay available. The
  public-text skill (`.agents\skills\public-text\SKILL.md`) gives the text that must not be in such
  text, and the check before you post. Read that skill too.
- The dev skill (`.agents\skills\dev\SKILL.md`) tells when to commit (step 6) and how a change goes
  to `main` (step 7).

A reviewer reads a pull request and sees only its diff. After that, persons who read the history
read it. Write for these readers.

## Only this change

The description of a pull request and its commit messages are only about the change. They give the
changes of the branch against `main`, and the cause of the changes. They also give the checks that
you did, and the checks that you did not do.

Do not put these items in them:
- The history of the work. Examples are the person who told you to make the change, and a plan or an
  instruction that is different from the change. Other examples are the items that you found during
  the work.
- The PC of the maintainer: its folders, their owners and permissions, the installed software, and
  the errors that occurred on it
- The work of the agent: its notes, its memory, and other sessions
- The next work: plans, next steps, follow-ups, and the work that is not on `main` or in this branch
- Personal information (public-text skill, "Personal information stays out").

Give a check that you did not do as "not run", with a cause in the change: "not run, because
nothing in `vr_mirror\core\` changed". Do not give a cause on the PC of the maintainer.

An agent tells the next work to the maintainer in the chat. If the maintainer tells the agent to keep
a plan, the agent writes an issue for it (`.agents\skills\issues\SKILL.md`).

## Commit messages

- The subject is `type(scope): what changed`, in the format of the title of the pull request ("The
  title"). The subject is for developers: `fix(overlays): the G-meter's live G moved up 1 px`.
  Each commit gets the type of its change.
- The body gives the problem and its solution. It also gives the cause for this solution, and the
  checks that you did, with numbers. Each line of the body has approximately 72 columns or less.
- The sign-off and the attribution are in step 6 of the dev skill. The sign-off is `git commit -s`.
  The attribution is the attribution line that the instructions of the agent give, if they give one.
- Commit from a file: `git commit -s -F <file>`. Windows PowerShell 5.1 divides an argument in quotes
  if the argument contains double quotes. Thus `-m "..."` does not operate correctly with such text.
- All persons can read each line of a commit. Thus, before each commit, examine the staged changes
  and the commit message. Use `check_public_text.py --staged` and
  `check_public_text.py --pr-text <file>`.

## The title

- The title is `type(scope): what changed`, in the format of Conventional Commits. GitHub uses the
  title as the subject of the commit that the pull request adds to `main`.
- The type is one of the types that its label lets you use ("The label"): `feat`, `fix`,
  `perf`, `docs`, `refactor`, `test`, `build`, `ci`, `chore` or `style`.
- The scope is the part that the change is about. Use the name of its folder:
  - The name of a part: `vr_mirror`, `overlays`, `pipeline`, `openxr`, `e2e`, `pipeline_replay`,
    `telemetry` or `setup`
  - The name of a skill: `dev` or `pull-requests`.
- The READMEs, `CONTRIBUTING.md` and the skills that change together with the part do not change the
  scope.
- If the change is to the folders with one name in many parts, the scope is that name (`obs_plugin`).
  The pull request of a release has the scope `release`.
- No scope is for the full repo, because such a scope gives no information. A change to many parts
  gets the part that most of the change is about. Or, divide the change into two pull requests.
- The text after the scope starts with a lowercase letter. If it starts with a name (`G-meter`,
  `OBS`), it keeps the name.
- With one commit, the title is the subject of that commit. With many commits, the title gives the
  result of all the commits:
  `feat(shared): one place names SimOptix's files and keeps the newest 10 of each kind`.
- The Changelog check on GitHub (`release.py --check-pr`) gives a failure if the title has a
  different format. It also gives a failure if the label does not let the title use its type.

## The description

The description has the sections of the template (`.github\pull_request_template.md`):
- `What changed and why`: first, the issues that the pull request closes, and the issues that it does
  a part of. Each issue has one line ("The issues that a pull request closes"). Then the
  problem in one or two sentences. Then a bullet for each change, each with a bold lead.
- `What was verified`: the builds, and the e2e results if `vr_mirror\core\` or
  `vr_mirror\mirror_app\` changed. Compare the e2e results with `reference\e2e_results.md`. Then the
  manual checks that you did, with numbers. Then `Not verified:` with each check that you did not do
  or could not do, and its cause.
- `Changelog`: the lines for users. The docs skill ("The changelog") gives these lines.

The Changelog section is the last section of the description. The release script reads each line
after its heading as a changelog line. Thus no text comes after this section.

The description contains no line that gives the name of the tool or agent that wrote it ("Generated
with ..."). This rule is also applicable when the instructions of the agent tell it to write such a
line.

The description can contain code names and paths where they are necessary for the reviewer.

## The label

Each pull request gets one type label. Issues get the same labels (issues skill, "Labels"). The
label sets these items:
- If the pull request goes into `CHANGELOG.md`, and below which heading (`reference\release.md`, "The
  changelog, from each pull request")
- The types that the title can start with.

| Label | The pull request | Title types | Changelog |
|---|---|---|---|
| `feature` | Adds an item for users: a source, a setting, a game, a headset | `feat` | `Added` |
| `change` | Changes an item that users see, set or install, or changes the quality of the operation of SimOptix | `feat`, `perf`, `docs` | `Changed` |
| `bug` | Repairs a problem that users found | `fix` | `Fixed` |
| `deprecation` | Identifies an item for users that a subsequent release will remove. The item continues to operate | `feat` | `Deprecated` |
| `removal` | Removes an item that users had | `feat`, `refactor` | `Removed` |
| `security` | Repairs a security problem | `fix` | `Security` |
| `documentation` | Changes only docs for contributors, the skills or the findings files | `docs` | None |
| `maintenance` | Has no change for users: tests, refactors, the build, the checks, a release | `refactor`, `test`, `build`, `ci`, `chore`, `perf`, `style` | None |

- A change for users gets one to three lines in the Changelog section of the description.
- A pull request with the label `documentation` or `maintenance` has an empty Changelog section.

## The issues that a pull request closes

GitHub closes an issue when a pull request merges into `main`, if the pull request refers to the
issue with a closing keyword. When a pull request refers to its issues with closing keywords, no
issue stays open after the work is completed.

- Find the issues first:
  1. Make a list of the open issues (`gh issue list --state open`).
  2. Read the "Done when" of each issue that the change is about.
  3. Compare each item of the "Done when" with the branch.
- Write `Fixes #<number>` for each issue when the merge completes all of its "Done when".
  Write one line for each issue, each with its keyword: `Fixes #12` and `Fixes #27` on two lines.
  With `Fixes #12, #27`, GitHub closes only #12.
- Write `Part of #<number>` for each issue that the change does only a part of. Also give the part of
  the issue that this change does: `Part of #34: every part builds on each pull request`. GitHub
  makes a link to the issue, but does not close the issue.
- Put these lines at the start of the description, in the section `What changed and why`, before the
  problem.
- A closing keyword closes the issue at all locations in the description. GitHub reads `fix`,
  `fixes`, `fixed`, `close`, `closes`, `closed`, `resolve`, `resolves` and `resolved` before an issue
  number, in uppercase or lowercase.
- In a sentence about an issue that stays open, do not put one of these words immediately before its
  number. Write "the fault in #12", not "fixes #12 partly".
- Do not refer to an issue with a closing keyword in a commit message. Use the description of the
  pull request. A keyword in a commit message also closes the issue when the commit goes into `main`.
  But then GitHub does not show a link between the pull request and the issue.
- After you post the pull request, examine the issues that GitHub will close. The command
  `gh pr view <number> --json closingIssuesReferences` shows them. The list must contain the issues
  of the `Fixes` lines, and no other issues.

## The procedure to open a pull request

1. Find the issues that the change closes or does a part of ("The issues that a pull request
   closes").
2. Write the description from the template into a file that is not in the repo. An example is the
   scratch folder of the agent.
3. Read each sentence as a reviewer who sees only `git diff main...<branch>`.
4. Remove each sentence that is not necessary for this reviewer ("Only this change").
5. Examine the description and the commit messages of the branch (public-text skill, "Check before
   committing or posting"):

   ```
   python -I .agents\skills\public-text\check_public_text.py --pr-text <file>
   ```

   ```
   python -I .agents\skills\public-text\check_public_text.py --commits main..<branch>
   ```

6. Open the pull request from the file:

   ```
   gh pr create --base main --title "<title>" --label <label> --body-file <file>
   ```

7. Examine the text on GitHub with `check_public_text.py --pr <number>`.
8. Examine the issues that GitHub will close:

   ```
   gh pr view <number> --json closingIssuesReferences
   ```

9. If you are an agent in the desktop app of Claude Code, set Auto-fix to on for the pull request.

   The app then tells the agent when a check gives a failure, or when the branch has a conflict with
   `main`. It also tells the agent when a review comment comes. The agent repairs the branch,
   examines the repair and pushes it. A change that a review comment tells the agent to make
   waits for the maintainer.

## Changes to a pull request

- To change the description, change the file and do steps 3 to 5 again. Then post the file with
  `gh pr edit <number> --body-file <file>`. Then do steps 7 and 8 again.
- When the branch changes, change the description too. Examples are a new commit, a merge of `main`,
  and a check that you did again.
- GitHub keeps each previous version of a description, and all persons can open it. Make the
  description correct before you post it. Do not use an edit to remove text.
- Before you edit a pull request after its merge, or a pull request that a different person opened,
  speak to the maintainer.

## Checks before you post

- [ ] The title has the format `type(scope): what changed`, with a type that its label lets you use.
      Each commit subject has the same format
- [ ] You examined the open issues. Each issue that the change closes has a `Fixes #<number>` line.
      Each issue that the change does a part of has a `Part of #<number>` line. After you post,
      `closingIssuesReferences` shows the issues of the `Fixes` lines, and no other issues
- [ ] Each sentence is about this change, and is necessary for a reviewer who sees only the diff
- [ ] No personal information, no information about the PC of the maintainer, no history of the work,
      and no plans
- [ ] The checks that you did have numbers. Each check that you did not do has a cause in the change
- [ ] One type label. Changelog lines only with a label that has a Changelog heading
- [ ] The Changelog section is the last section, and no line gives the name of the tool or agent that
      wrote the description. After you post,
      `python -I .agents\skills\dev\release.py --check-pr <number>` gives no failure
- [ ] You used `check_public_text.py` on the staged changes of each commit, on the description and on
      the commits of the branch, and you read its lines
- [ ] You used a file to post the pull request, and you examined the text again on GitHub
