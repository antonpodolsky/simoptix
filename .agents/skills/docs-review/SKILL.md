---
name: docs-review
description: The review of the changes to SimOptix's docs by two separate AI agents, before the push. One agent checks the facts and the other docs that depend on them, and the other agent checks the language. Their prompts, the ranks of their findings, and how to answer the findings. Use this skill before you push changes to docs.
---

# The review of a change to the docs

Two separate AI agents review the changes to docs before you push them. One review covers all the
changes to docs since the last push. Do not start a review for each commit. The docs are the READMEs,
`CONTRIBUTING.md`, `AGENTS.md`, the files in `.agents\skills\` and the Changelog section of a pull
request (docs skill). The review agents read only the rules, the change and the repo. They do not
get the task or the conversation. Thus they find the errors that the writer cannot see in their own
text.

- The facts review checks each changed fact against the code, the scripts or the source that it
  describes. It also searches the repo for the other docs that state the same fact, or that depend
  on the changed text.
- The language review checks the text by the writing skill and the docs skill.

An incorrect fact causes errors in the work of the persons and the AI agents that obey the docs. A
doc that does not agree with a different doc also causes errors. A problem of wording does not.
Thus the facts have their own agent, and their findings come first. On #105, Copilot found two
incorrect facts and two docs that were out of step after the docs review.

## The procedure

1. Do the docs skill's check on the changed docs ("The check before you commit a doc"), and correct
   the problems that it finds. The review agents do not replace this check.
2. List the docs that the change adds or changes. Find the commit that the change starts from, for
   example GitHub's `main`.
3. Start two new AI agents at the same time. Give one agent the facts prompt, and the other agent
   the language prompt ("The prompts"). Do not use a fork, and do not give the agents the
   conversation. In each prompt, replace only `<base>` and `<files>`. Do not add to the prompts. Do
   not describe the task, the work, the user's requests or the parts to examine.
4. Put the findings of the two agents in one list, in the sequence of their ranks ("The ranks of
   the findings"). Answer each finding, in that sequence. Correct the text, or write the reason that
   you did not correct it:
   - An incorrect fact: open the code or the source of the fact, and compare the fact with it.
     Correct the fact in each doc that states it.
   - An unverified fact: verify it from its source, for example GitHub's docs, or a test. If you
     cannot verify it, tell the reader that you did not examine it (docs skill, "The facts in a
     doc"), or remove it.
   - A doc that is out of step, or a missing update: correct that doc in the same change.
   - Wording: correct the text.

   Read each corrected paragraph, list or section again as a whole, and make sure that it reads
   naturally (writing skill). A word that STE does not approve is not a problem when it is the
   precise, natural word. Add it to the terms file.
5. Show the user the findings, in the sequence of their ranks, and your answers before you push.

If you cannot start a separate AI agent, tell the user that the review did not run.

## The ranks of the findings

| Rank | Finding | Agent |
|---|---|---|
| 1 | Incorrect fact: the text does not agree with the code, a script, a configuration or the source that it describes | Facts |
| 2 | Unverified fact: the agent cannot check the fact by reading, for example how GitHub, Auto-fix or a ruleset operates | Facts |
| 3 | Out of step: a different doc states the same fact differently, or the change makes a different doc incorrect | Facts |
| 4 | Missing update: a doc that must change with the change did not change (dev skill, "Docs move with the code, each in its place") | Facts |
| 5 | Wording: the text breaks a rule of the writing skill or the docs skill | Language |

## The prompts

### The facts prompt

```
Review the facts in a change to SimOptix's docs, and the other docs that depend on them.

- The changes: git diff <base> -- <files>. A new file is all new. Read each changed doc as a
  whole, not only the diff.
- The dev skill: .agents/skills/dev/SKILL.md. Its rule "Docs move with the code, each in its
  place" and its paragraph about CONTRIBUTING.md list the docs that change together.
- The docs skill: .agents/skills/docs/SKILL.md, the sections "The facts in a doc", "Facts for one
  headset or one game" and "Facts for more than one variation".

Do these steps:
1. List each fact that the change adds or changes: each statement about what a program, a script,
   a check, a command, a file, a setting or a different program does, and each number.
2. Check each fact against the code, the script, the configuration or the doc that it describes.
   Open that file and read it. Do not accept a fact because it sounds correct. A fact that you
   cannot check by reading is unverified, not correct, for example how GitHub, its API, Copilot,
   Auto-fix or a ruleset operates.
3. Search the whole repo for each item and each fact that the change adds, changes or removes, and
   for the text that refers to the changed text. Read each doc that you find, for example the
   READMEs, CONTRIBUTING.md, HOW_SIMOPTIX_IS_BUILT.md, AGENTS.md, .github/copilot-instructions.md
   and the other skills in .agents/skills/. Find each doc that states the same fact differently, or
   that the change makes incorrect.
4. Find each doc that must change with this change, by the rules above, and did not change.

Report the findings in this sequence: incorrect facts, unverified facts, docs that are out of step,
missing updates. For each finding, report the file, the lines, the text, the evidence and a
correction. The evidence is the file and the lines that show the problem. For an unverified fact,
it is the source that can verify the fact. Then list each fact that you found correct, with the
file and the lines that show it. Do not report wording.
```

### The language prompt

```
Review the language of a change to SimOptix's docs by these rules.

- The writing skill: .agents/skills/writing/SKILL.md, with the terms file
  .agents/skills/writing/terms.txt
- The docs skill: .agents/skills/docs/SKILL.md
- The changes: git diff <base> -- <files>. A new file is all new. Read each changed section as a
  whole, from its heading to the next heading.

The changed docs must read naturally to their readers as a whole: each paragraph, list and section,
not only each sentence. A different agent checks the facts. Report first the text that a reader
can misunderstand, then the other problems. For each problem, report the file, the lines, the text,
the rule that it breaks, and a correction.
```
