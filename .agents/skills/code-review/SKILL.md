---
name: code-review
description: How two separate AI agents review SimOptix's code, before each push of a change to code and in an audit that the user asks for. The rules agent checks the code against the repo's rules. It also reports the problems that no rule covers, the rules that can be read in two ways, and the rules whose violations a script could find. The correctness agent verifies that the code does what it must do. The user accepts or rejects each change to the rules that the review proposes. The prompts, how the findings are ranked, how to answer them, and how to change the rules. Use this skill before you push changes to code, and when the user asks for an audit of the code.
---

# Reviewing the code

Two separate AI agents review the code:
- The rules agent checks how the code is built and how it looks, against the repo's rules.
- The correctness agent verifies that the code does what it must do. It reports defects: code that
  does something incorrect.

An audit of the whole repo starts these two agents for each area of the repo ("The procedure for an
audit").

The agents get only the code, the repo and the docs that their prompts list, never the task or the
conversation, so they catch the problems that the writer of the code no longer sees. Each agent does
only one kind of review, because the results are different: a defect is corrected in the code, but a
finding from the rules agent can change the rules for all the code.

The rules for the code are in three skills, which the writer of the code reads before the work
(`AGENTS.md`):
- The code-practices skill: how the code is built.
- The code-style skill: how the code looks.
- The dev skill: the rules for the whole repo. Examples are the footprint beside the game, the
  copyright and SPDX lines of each file, the tests and the docs that move with the code, and
  "Consistency comes first".

The rules agent also finds the problems that no rule covers, the rules that are unclear, and the
rules that a script could check. For each of these, it proposes a change to the rules. The user
accepts or rejects each proposal. So each review adds to the rules that the next writer and the next
review apply.

The review covers each file in a language that the code-style skill has rules for: C++, HLSL,
Python, CMake, batch and PowerShell. This includes the scripts in `.agents\skills\`. The review does
not cover `third_party\`, because nobody edits it (dev skill, "Licences"). The docs have their own
review (docs-review skill). This review is also separate from Copilot's review, which covers each
pull request that is not a draft (`.agents\skills\dev\reference\github.md`, "Copilot's review").

You run the formatters and the build before each commit (dev skill, step 3), so they are not part
of the review. The rules agent does not report the layout that clang-format and ruff set. It reports
the layout that the code-style skill says to set by hand, and the layout of CMake, batch and
PowerShell files.

## When the review runs

| Review | When | The code that the agents review |
|---|---|---|
| A push | Before each push of a branch that changes code. One review covers all the changes to code since the last push, so do not start one for each commit | The changes since the last push, and each changed file as a whole |
| An audit | When the user asks for an audit of a file, a folder or the whole repo | All the code in the file or the folder |

Two kinds of push need no code review. Each only corrects the pull request after a check, a
conflict with `main` or a review:
- A push that only answers Copilot's review (`.agents\skills\dev\reference\github.md`, "Copilot's
  review").
- A push of the AI agent after Auto-fix starts it again (pull-requests skill, "The procedure to open
  a pull request").

Start the code review before you merge GitHub's `main` into the branch (dev skill, step 0). After
the merge, the changes since the last push also contain the changes from `main`, and the agents
would review them as the branch's changes.

When a push changes code and docs, start the code review first. The accepted changes to the rules
are docs, so the docs review of the same push then covers them (docs-review skill).

## The procedure for a push

1. Replace the placeholder `<code>` in both prompts ("The prompts") with this text:

   ```
   The changes to review: git diff <base> -- <files>. A new file is all new. Read each changed
   file as a whole, not only the diff. To see all the files that the branch adds or changes, with
   the docs and the tests, run git diff --name-only origin/main...HEAD. The branch's changes are
   git diff origin/main...HEAD. Code outside them is code that the branch did not change.
   ```

   - `<base>`: the branch's last commit on GitHub, or GitHub's `main` before the first push.
   - `<files>`: the code files that the changes since `<base>` add or change.
2. Start two new AI agents at the same time: the rules agent with the rules prompt, and the
   correctness agent with the correctness prompt. Do not use a fork, and do not give the agents the
   conversation. In each prompt, replace only the placeholders, and add nothing. Do not describe the
   task, the work, the user's requests or the parts to look at.
3. Put the two agents' findings into one list, in order of rank ("How the findings are ranked").
   Answer each finding in that order ("How to answer the findings").
4. Before the push, show the user the findings and your answers, in order of rank. The user accepts
   or rejects each proposed change to the rules, and each draft issue and draft comment.
5. Write the accepted changes to the rules ("Changing the rules"). Then correct each place in the
   branch's changes that breaks an accepted rule. Post the accepted issues and comments (issues
   skill, "The procedure to post an issue or a comment").
6. After the corrections, build each target that they affect (dev skill, step 3). Run the tests one
   time, after the last correction (dev skill, step 5).

If one of the two agents cannot start, tell the user which review did not run.

## The procedure for an audit

1. Replace the placeholder `<code>` in both prompts with this text:

   ```
   The audit: all the code in <path>. In this audit, all that code counts as the branch's
   changes, so report no finding as outside the branch's changes.
   ```

2. Start the rules agent and the correctness agent as in step 2 of "The procedure for a push". For
   one file or one folder, start the two agents once. For the whole repo, start the two agents for
   each of these areas, all at the same time:
   - each subfolder of `src\vr_mirror\`
   - each other subfolder of `src\`
   - each other top-level folder that contains the project's code
   - the code files in the repo's root

   `src\vr_mirror\` has more code than the rest of the project, so each of its subfolders is an area.
   Set `<path>` to the file, the folder or the area that the two agents review. Each agent reports
   its findings to the session that started it.
3. In that session, put the findings into one list, in order of rank.
4. Show the user the list. The user accepts or rejects each proposed change to the rules, and
   decides what happens to each defect and each violation.
5. Write the accepted changes to the rules ("Changing the rules").

## How the findings are ranked

| Rank | Finding | Agent | Answer |
|---|---|---|---|
| 1 | Defect in the branch's changes: code that the branch changes does something incorrect, or makes other code do so | Correctness | Correct the code. In an audit, the user decides |
| 2 | Violation in the branch's changes: code that the branch changes breaks a rule | Rules | Correct the code. In an audit, the user decides |
| 3 | Problem that no rule covers, and that a general rule would prevent in all the code | Rules | Show the user the proposed rule |
| 4 | Unclear rule: a rule that can be read in two ways. The code follows one reading and breaks the other | Rules | Show the user the proposed text |
| 5 | Script check: a script could find the violations of a rule, so that no review has to find them again | Rules | Show the user the proposed check |
| 6 | Defect or violation outside the branch's changes: in a changed file, code that the branch did not change does something incorrect or breaks a rule | Both | Draft an issue |

The prompts number their groups of findings from 1, and these numbers are not the ranks. Groups 1
to 5 of the rules prompt are ranks 2 to 6. Groups 1 and 2 of the correctness prompt are ranks 1
and 6.

A script check is about a rule, not about one place in the code. The rules agent also reports each
violation of that rule, as rank 2 or rank 6.

Some rules require the branch to change code outside its own changes as well, for example "A rename
is complete" and "A new name follows the names that exist" (dev skill, "Consistency comes first").
When the branch breaks such a rule, the code that it did not change, and should have, is a finding
of rank 2, not rank 6.

## How to answer the findings

- **Rank 1:** open the code yourself, and follow the case that the finding describes. If the finding
  is not correct, write down why. If it is, correct the defect, and all other places in the branch's
  changes with the same cause (thorough-work skill). For a defect in the pipeline, add a scenario that
  reproduces it before you correct it (dev skill, "What gets a scenario").
- **Rank 2:** open the code and the rule yourself, and compare. If the finding is not correct, write
  down why. If it is, correct the code, and all other places in the branch's changes with the same
  cause.
- **Ranks 3 to 5:** compare the proposal with the code and the rules that exist. A proposed rule must
  not contradict a rule that exists, and must agree with "Consistency comes first". Show the user the
  finding, the code that it is about, and the proposal.
- **Rank 6:** first compare the finding with the code, as for ranks 1 and 2. Then search the open
  issues for one about the same defect or the same rule. If there is one, draft a comment on it. If
  there is none, draft one issue for each defect, and one issue for all the violations of a rule
  (issues skill). Post the issue or the comment only when the user accepts it.

## Changing the rules

- Commit the accepted changes to the rules in their own commit, apart from the code. After the
  review of a push, make that commit on the branch. After an audit, make it in a new pull request
  that contains only the changes to the rules (pull-requests skill).
- In that commit, also update the docs that state the rule: the short version of the code rules in
  `CONTRIBUTING.md` ("The code in short"), and each other doc that the dev skill's rule "Docs move
  with the code, each in its place" lists.
- Put each rule in the skill and the section where a writer looks for it: the code-practices skill
  for how the code is built, the code-style skill for how it looks, and the dev skill for the rules
  of the whole repo. Write it by the writing skill and the docs skill, with an example from the repo,
  like the rules around it.
- A script check goes into one of these places:
  - A setting of the formatters (`.clang-format`, `ruff.toml`) or of the compiler (the root
    `CMakeLists.txt`). For Python, the Format check runs only `ruff format --check`, so a rule of
    ruff's linter also needs `ruff check` in that check.
  - A check that runs on GitHub (`.agents\skills\dev\reference\github.md`, "The checks on GitHub").
  - A hook on the file-editing tools. The only hook checks shell commands, so this is a new hook
    (`.agents\skills\dev\reference\hooks.md`, "Adding a rule", step 6).

  Keep the rule in the skill too, because a hook runs only in Claude Code, and a check on GitHub
  runs only after the push.
- Search the repo for the code outside the branch's changes that breaks the new rule. Draft one
  issue for it, as for rank 6.

## The prompts

### The rules prompt

```
As a senior software developer, review the code below against the repo's rules.

<code>

The rules:
- The code-practices skill: .agents/skills/code-practices/SKILL.md
- The code-style skill: .agents/skills/code-style/SKILL.md
- The dev skill: .agents/skills/dev/SKILL.md, the sections "Rules" and "Consistency comes
  first"
- The terms: .agents/skills/dev/reference/terms.md

Read the rules in full before you read the code. Report only problems in how the code is built and
how it looks. Another agent verifies the code for correctness. clang-format and ruff set the layout
of C++, HLSL and Python, so do not report it. Report the layout that the code-style skill says to set
by hand, and the layout of CMake, batch and PowerShell files.

Report these findings, in this order:
1. Violations in the branch's changes: code that the branch changes, and that breaks a rule. Some
   rules require the branch to change other code as well, for example "A rename is complete". The
   code that the branch missed under such a rule is also a violation in the branch's changes. For
   each, report the file, the lines, the code, the rule with its skill and section, and a
   correction.
2. Problems that no rule covers: a problem in how the code is built or how it looks, where a
   general rule would prevent the same problem in all the code. For each, report the file, the
   lines, the code, and the proposed rule: its skill, its section, its text and an example.
3. Unclear rules: a rule that can be read in two ways, where the code follows one reading and
   breaks the other. For each, report the rule, the two readings, the code, and the proposed text.
4. Script checks: a rule whose violations a script could find in the code alone. Also report each
   violation of that rule, in group 1 or group 5. For each rule, report the rule and the
   proposed check: a setting of clang-format, ruff or the compiler, a check that runs on GitHub
   (.agents/skills/dev/reference/github.md, "The checks on GitHub"), or a hook on the file-editing
   tools (.agents/skills/dev/reference/hooks.md).
5. Violations outside the branch's changes: code in the changed files that the branch did not
   change, and that breaks a rule. For each, report the file, the lines, the code and the rule.
```

### The correctness prompt

```
As a senior software developer, verify the code below for correctness.

<code>

Read the code, the code that calls it, and the code that it calls. SimOptix's OBS plugins run beside
a game, and its OpenXR layer runs inside the game. While they run, the game or OBS can close, the
headset can disconnect, and the plugins' settings can change.

Before you report a defect, search the docs for the behaviour that you think is incorrect. Search the
README of the part that contains the code, if it has one, and all the files in
.agents/skills/dev/findings/. These docs can show that the behaviour is intended, or that your
correction was already tried and dropped. The findings can use older names, so search also for the
names in .agents/skills/dev/reference/terms.md, "Older names". Do not read the READMEs and the
findings in full.

Do not change a file, and do not start the programs or the tests. Another agent checks the code
against the repo's rules, so do not report names, layout, comments or structure. Report a defect
only when you can describe the case that shows it. If you cannot confirm a part of the case by
reading, state which part.

Report the findings in this order, with the most harmful first in each group:
1. Defects in the branch's changes: code that the branch changes does something incorrect, or makes
   other code do something incorrect.
2. Defects outside the branch's changes: in a changed file, code that the branch did not change does
   something incorrect.

For each defect, report the file, the lines, the code, the case (the input or the state, then the
incorrect result and the correct result), and a correction.
```
