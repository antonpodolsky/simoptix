---
name: writing
description: The language of SimOptix's docs. The procedure for a word that is not in the STE dictionary or in the terms file. Use this skill when you write or change a doc.
---

# The language of the docs

The docs skill (`.agents\skills\docs\SKILL.md`) gives the list of the docs.

## Rule

Write the docs in ASD-STE100 Simplified Technical English (STE).

## The terms file

The terms file is `terms.txt`, in the folder of this skill. It contains the technical nouns and the
technical verbs that the docs use, one term on each line. The text "verb:" is before each technical
verb.

## A word that is not in the STE dictionary or in the terms file

The standard terms of SimOptix come from these fields: C++, Windows, Direct3D, OpenXR, OBS, git,
GitHub, and the tools that SimOptix uses.

If a word is not in the STE dictionary and not in the terms file, do these steps:

1. If an approved word or a term of the terms file has the same meaning, use that word or term.
2. If no approved word or term has the same meaning, use the standard term of the field. Examples
   are "mutex" and "commit". If the field has a standard term, do not use a word that only the code
   of SimOptix uses.
3. Add the term to the terms file, in the same commit as the doc. Write "verb:" before a technical
   verb.
4. If the term is a coined term, for example "drawn pose", also add the term and its meaning to
   `.agents\skills\dev\reference\terms.md`, in the same commit. A coined term is a term that SimOptix
   made for a concept of its code.
