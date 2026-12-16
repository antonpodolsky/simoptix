---
name: docs-review
description: How two separate AI agents review a change to SimOptix's docs before the push. The facts agent checks each changed fact against its source, and looks for other docs that state the fact or depend on it. The language agent checks the text against the writing skill and the docs skill. Their prompts, how their findings are ranked, and how to answer them. Use this skill before you push changes to docs.
---

# Reviewing a change to the docs

Before you push changes to docs, two separate AI agents review them. Each review covers all the
changes to docs since the last push, so do not start one for each commit. The docs are the READMEs,
`CONTRIBUTING.md`, `AGENTS.md`, the files in `.agents\skills\` and the Changelog section of a pull
request (docs skill). The agents get only the rules, the change and the repo, never the task or the
conversation, so they catch the errors that the writer of the text no longer sees.

The two agents do different reviews:
- The facts agent checks each changed fact against the code, the script, the configuration or the
  other source that the fact describes. It also searches the repo for other docs that state the
  same fact or depend on the changed text.
- The language agent checks the text against the writing skill and the docs skill.

An incorrect fact, or a doc that contradicts another doc, misleads the people and the AI agents who
follow the docs. A language problem usually does less harm. That is why a separate agent checks the
facts, and why its findings come first. On #105, after the docs review, Copilot still found two
incorrect facts about GitHub's API, one doc out of step with the change, and one doc that the change
had not updated.

## The procedure

1. Run the docs skill's check on the changed docs ("The check before you commit a doc"), and fix
   what it finds. The review agents do not replace this check.
2. Fill in the three placeholders of the prompts:
   - `<base>`: the commit that the change starts from, for example GitHub's `main`.
   - `<files>`: the docs in the repo that the change adds or changes.
   - `<changelog>`: the file outside the repo with the pull request's description, when its
     Changelog section is new or changed (pull-requests skill, "The procedure to open a pull
     request", step 2). If it is not, write "none".
3. Start two new AI agents at the same time: the facts agent with the facts prompt, and the language
   agent with the language prompt ("The prompts"). Do not use a fork, and do not give the agents the
   conversation. In each prompt, replace only the three placeholders, and add nothing. Do not
   describe the task, the work, the user's requests or the parts to look at.
4. Put the two agents' findings into one list, ordered by rank ("How the findings are ranked").
   Answer each finding in that order: fix the text, or write down why you did not.
   - An incorrect fact: open the code or the source yourself and compare. Fix the fact in every doc
     that states it.
   - An unverified fact: verify it at its source, for example GitHub's docs or a test. If you
     cannot, tell the reader that it is not verified (docs skill, "The facts in a doc").
   - A doc out of step, or a missing update: fix that doc in the same change.
   - Language: fix the text.

   Then read each corrected paragraph, list or section again as a whole, and make sure that it reads
   naturally (writing skill).
5. Before you push, show the user the findings and your answers, in order of rank.

If one of the two agents cannot start, tell the user which review did not run.

## How the findings are ranked

| Rank | Finding | Agent |
|---|---|---|
| 1 | Incorrect fact: the text disagrees with the code, the script, the configuration or the other source that the fact describes | Facts |
| 2 | Unverified fact: the agent cannot check the fact by reading, for example how GitHub, Auto-fix or a ruleset behaves | Facts |
| 3 | Out of step: another doc states the same fact differently, or a statement in another doc is incorrect after the change | Facts |
| 4 | Missing update: a doc that the dev skill's rules change together with a changed doc is not in the change, for example `CONTRIBUTING.md` when the dev skill's build table changes | Facts |
| 5 | Language: the text breaks a rule of the writing skill or the docs skill. Text that a reader can misunderstand comes first | Language |

## The prompts

### The facts prompt

```
Review the facts in a change to SimOptix's docs, and the other docs that depend on them.

- The change: git diff <base> -- <files>. A new file is all new. Read each changed doc as a
  whole, not only the diff. Also review the Changelog section of <changelog>, if it is not "none".
- The dev skill: .agents/skills/dev/SKILL.md. Its rule "Docs move with the code, each in its
  place", its paragraph about CONTRIBUTING.md and its paragraph about AGENTS.md say which docs
  change together.
- The docs skill: .agents/skills/docs/SKILL.md, the sections "The facts in a doc", "Facts for one
  headset or one game" and "Facts for more than one variation".

Steps:
1. List every fact that the change adds or changes: every statement about what SimOptix, a
   script, a check, a command, a file, a setting or an outside program does, and every number.
2. Check each fact against the code, the script, the configuration or the other source that the
   fact describes. Open that file and read it. Do not accept a fact because it sounds right. Some
   facts cannot be checked by reading, for example how GitHub, its API, Copilot, Auto-fix or a
   ruleset behaves. Report such a fact as unverified, neither correct nor incorrect.
3. Search all the docs for each item and each fact that the change adds, changes or removes, and
   for text that refers to the changed text. The docs include the READMEs, CONTRIBUTING.md,
   HOW_SIMOPTIX_IS_BUILT.md, AGENTS.md, .github/copilot-instructions.md and the other skills in
   .agents/skills/. Read each doc that the search finds. Report each statement in another doc
   that states the same fact differently, or that is incorrect after the change.
4. Report each doc that the dev skill's rules above change together with a changed doc, and that
   is not in the change.

Report the findings in this order: incorrect facts, unverified facts, docs out of step, missing
updates. For each finding, report the file, the lines, the text, the evidence and a correction.
The evidence is the file and the lines that show the problem, or, for an unverified fact, the
source that could verify it. Then list each fact that you found correct, with the file and the
lines that show it. Do not report language problems.
```

### The language prompt

```
Review the language of a change to SimOptix's docs against these rules.

- The writing skill: .agents/skills/writing/SKILL.md
- The docs skill: .agents/skills/docs/SKILL.md
- The change: git diff <base> -- <files>. A new file is all new. Read each changed section as a
  whole, from its heading to the next heading. Also review the Changelog section of <changelog>,
  if it is not "none".

The changed docs must read naturally to their readers as a whole: each paragraph, list and section,
not only each sentence. Another agent checks the facts. Report first the text that a reader can
misunderstand, then the other problems. For each problem, report the file, the lines, the text,
the rule that it breaks, and a correction.
```
