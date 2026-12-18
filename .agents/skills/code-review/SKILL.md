---
name: code-review
description: How a separate AI agent reviews SimOptix's code against the repo's rules, before each push of a change to code and in an audit that the user asks for. The agent reports the violations of the rules, the problems that no rule covers, the rules that can be read in two ways, and the rules whose violations a script could find. The user accepts or rejects each change to the rules that the review proposes. The prompt, how the findings are ranked, how to answer them, and how to change the rules. Use this skill before you push changes to code, and when the user asks for an audit of the code.
---

# Reviewing the code against the rules

The rules for the code are in three skills:
- The code-practices skill: how the code is built.
- The code-style skill: how the code looks.
- The dev skill: the rules for the whole repo. Examples are the footprint beside the game, the
  copyright and SPDX lines of each file, the tests and the docs that move with the code, and
  "Consistency comes first".

The writer of the code reads these skills before the work (`AGENTS.md`). The code review checks the
result against them. A separate AI agent does the review. An audit of the whole repo has more than
one agent ("The procedure for an audit"). The agent gets only the rules, the code and the repo,
never the task or the conversation, so it catches the violations that the writer of the code no
longer sees.

The review does two things:
- It finds the code that breaks a rule.
- It finds the problems that no rule covers, the rules that are unclear, and the rules that a script
  could check. It proposes a change to the rules for each. The user accepts or rejects each
  proposal. So each review adds to the rules that the next writer and the next review apply.

The review reports only problems in how the code is built and how it looks. It does not search for
errors in what the code does. Copilot's review of each pull request that is not a draft is separate
from this review (`.agents\skills\dev\reference\github.md`, "Copilot's review").

The review covers each file in a language that the code-style skill has rules for: C++, HLSL,
Python, CMake, batch and PowerShell. This includes the scripts in `.agents\skills\`. The review does
not cover `third_party\`, because nobody edits it (dev skill, "Licences"). The docs have their own
review (docs-review skill).

You run the formatters and the build before each commit (dev skill, step 3), so they are not part
of the review. The agent does not report the layout that clang-format and ruff set. It reports the
layout that the code-style skill says to set by hand, and the layout of CMake, batch and PowerShell
files.

## When the review runs

| Review | When | The code that the agent reviews |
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
the merge, the changes since the last push also contain the changes from `main`, and the agent would
review them as the branch's changes.

When a push changes code and docs, start the code review first. The accepted changes to the rules
are docs, so the docs review of the same push then covers them (docs-review skill).

## The procedure for a push

1. Replace the placeholder `<code>` in the prompt ("The prompt") with this text:

   ```
   The changes to review: git diff <base> -- <files>. A new file is all new. Read each changed
   file as a whole, not only the diff. To see all the files that the branch adds or changes, with
   the docs and the tests, run git diff --name-only origin/main...HEAD. The branch's changes are
   git diff origin/main...HEAD. Code outside them is code that the branch did not change.
   ```

   - `<base>`: the branch's last commit on GitHub, or GitHub's `main` before the first push.
   - `<files>`: the code files that the changes since `<base>` add or change.
2. Start one new AI agent with the prompt. Do not use a fork, and do not give the agent the
   conversation. In the prompt, replace only the placeholders, and add nothing. Do not describe the
   task, the work, the user's requests or the parts to look at.
3. Answer each finding in order of rank ("How to answer the findings").
4. Before the push, show the user the findings and your answers, in order of rank. The user accepts
   or rejects each proposed change to the rules, and each draft issue and draft comment.
5. Write the accepted changes to the rules ("Changing the rules"). Then correct each place in the
   branch's changes that breaks an accepted rule. Post the accepted issues and comments (issues
   skill, "The procedure to post an issue or a comment").

If the agent cannot start, tell the user that the code review did not run.

## The procedure for an audit

1. Replace the placeholder `<code>` in the prompt with this text:

   ```
   The audit: all the code in <path>. In this audit, all that code counts as the branch's
   changes, so report each violation as 1, and report no finding as 5.
   ```

2. Start the agents as in step 2 of "The procedure for a push". For one file or one folder, start
   one agent. For the whole repo, start one agent for each subfolder of `vr_mirror\`, one for each
   other top-level folder that contains code, and one for the code files in the repo's root.
   `vr_mirror\` has more code than all the other folders together, so one agent could not read all
   of it. Start the agents at the same time, each with `<path>` set to its folder, or, for the
   repo's root, to the code files in the root. Each agent reports its findings to the session that
   started it.
3. In that session, put the findings into one list, in order of rank.
4. Show the user the list. The user accepts or rejects each proposed change to the rules, and
   decides what happens to each violation.
5. Write the accepted changes to the rules ("Changing the rules").

## How the findings are ranked

| Rank | Finding | Answer |
|---|---|---|
| 1 | Violation in the branch's changes: code that the branch changes breaks a rule | Correct the code. In an audit, the user decides |
| 2 | Problem that no rule covers, and that a general rule would prevent in all the code | Show the user the proposed rule |
| 3 | Unclear rule: a rule that can be read in two ways. The code follows one reading and breaks the other | Show the user the proposed text |
| 4 | Script check: a script could find the violations of a rule, so that no review has to find them again | Show the user the proposed check |
| 5 | Violation outside the branch's changes: code in the changed files that the branch did not change breaks a rule | Draft an issue |

A script check is about a rule, not about one place in the code. The agent also reports each
violation of that rule, as rank 1 or rank 5.

Some rules require the branch to change code outside its own changes as well, for example "A rename
is complete" and "A new name follows the names that exist" (dev skill, "Consistency comes first").
When the branch breaks such a rule, the code that it did not change, and should have, is a finding
of rank 1, not rank 5.

## How to answer the findings

- **Rank 1:** open the code and the rule yourself, and compare. Correct the code, and each other
  place in the branch's changes with the same cause (thorough-work skill). If the finding is not
  correct, write down why.
- **Ranks 2 to 4:** compare the proposal with the code and the rules that exist. A proposed rule must
  not contradict a rule that exists, and must agree with "Consistency comes first". Show the user the
  finding, the code that it is about, and the proposal.
- **Rank 5:** first search the open issues for one about the same rule. If there is one, draft a
  comment on it. If there is none, draft one issue for all the violations of the rule (issues
  skill). Post the issue or the comment only when the user accepts it.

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
  issue for it, as for rank 5.

## The prompt

```
Review SimOptix's code against the repo's rules.

<code>

The rules:
- The code-practices skill: .agents/skills/code-practices/SKILL.md
- The code-style skill: .agents/skills/code-style/SKILL.md
- The dev skill: .agents/skills/dev/SKILL.md, the sections "Rules" and "Consistency comes
  first"
- The terms: .agents/skills/dev/reference/terms.md

Read the rules in full before you read the code. Report only problems in how the code is built and
how it looks. Do not search for errors in what the code does. clang-format and ruff set the layout
of C++, HLSL and Python, so do not report it. Report the layout that the code-style skill says to
set by hand, and the layout of CMake, batch and PowerShell files.

Report these findings:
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
   violation as 1 or 5. For each rule, report the rule and the proposed check: a setting of
   clang-format, ruff or the compiler, a check that runs on GitHub
   (.agents/skills/dev/reference/github.md, "The checks on GitHub"), or a hook on the file-editing
   tools (.agents/skills/dev/reference/hooks.md).
5. Violations outside the branch's changes: code in the changed files that the branch did not
   change, and that breaks a rule. For each, report the file, the lines, the code and the rule.

Report the findings in this order.
```
