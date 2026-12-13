---
name: docs-review
description: The review of the changes to SimOptix's docs by a separate AI agent, before the push. The prompt for the review agent, and how to answer its findings. Use this skill before you push changes to docs.
---

# The review of a change to the docs

A separate AI agent reviews the changes to docs before you push them. One review covers all the
changes to docs since the last push. Do not start a review for each commit. The docs are the READMEs,
`CONTRIBUTING.md`, `AGENTS.md`, the files in `.agents\skills\` and the Changelog section of a pull
request (docs skill). The review agent reads only the rules and the change. Thus it finds the errors
that the writer cannot see in their own text.

## The procedure

1. Do the docs skill's check on the changed docs ("The check before you commit a doc"), and correct
   the problems that it finds. The review agent does not replace this check.
2. List the docs that the change adds or changes. Find the commit that the change starts from, for
   example GitHub's `main`.
3. Start a new AI agent. Do not use a fork, and do not give the agent the conversation. Its prompt
   is the text in "The prompt", with only `<base>` and `<files>` replaced. Do not add to the prompt.
   Do not describe the task, the work, the user's requests or the parts to examine.
4. Answer each finding. Correct the text, or write the reason that you did not correct it. Read
   each corrected paragraph, list or section again as a whole, and make sure that it reads
   naturally (writing skill). A word that STE does not approve is not a problem when it is the
   precise, natural word. Add it to the terms file.
5. Show the user the findings and your answers before you push.

If you cannot start a separate AI agent, tell the user that the review did not run.

## The prompt

```
Review the changes to SimOptix's docs by these rules.

- The writing skill: .agents/skills/writing/SKILL.md, with the terms file
  .agents/skills/writing/terms.txt
- The docs skill: .agents/skills/docs/SKILL.md
- The changes: git diff <base> -- <files>. A new file is all new.

The changed docs must read naturally to their readers as a whole: each paragraph, list and section,
not only each sentence. For each problem, report the file, the lines, the text, the rule that it
breaks, and a correction.
```
