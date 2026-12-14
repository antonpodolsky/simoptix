---
name: writing
description: The language of SimOptix's docs, the text that STE does not apply to, and SimOptix's words. Use this skill when you write or change a doc.
---

# The language of the docs

Write the docs in ASD-STE100 Simplified Technical English (STE), with the terms file
`.agents\skills\writing\terms.txt`. Add each new term to this file, in the same commit as the doc.

Do not use em dashes.

Use the possessive form for an owner: "the game's memory", "Pimax's SDK headers", "a contributor's
PC". Do not write "the memory of the game". Use "of" only when a possessive is not natural, for
example "a failure of the code".

The text must read naturally to its reader as a whole: each paragraph, list and section, not only
each sentence. When a word must change and the text becomes hard to read, do not replace only that
word. Write the sentence again, and also the text around it when necessary.

When an approved word makes a phrase that a person does not say, use the natural word. Add it to
the terms file. A word that STE does not approve is not a problem when it is the natural, precise
word.

Before you add or change text in a section, read all of the section. After the change, read the
section again as a whole, and make sure that:
- Each fact is in its correct section, and no other section of the doc states it again.
- The change makes no sentence of the section incorrect.
- Each pronoun and each reference, for example "these" or "the list below", identifies the correct
  item.
- Each item has one name in the doc.

When the change uses a new name for an item, replace the old name (dev skill, "A rename is
complete").

Make each sentence correct and clear by the rules of STE. A script result without errors does not
show this. Do not change a sentence only to remove an error from a script result.

## Where STE applies

STE is for the sentences of the docs (docs skill), and of the issues and their comments (issues
skill). These items do not use the rules of STE. Write them in plain English:

- The titles of the pull requests and of the issues, and the subjects of the commit messages. The
  pull-requests skill ("The title") and the issues skill ("The contents of an issue") contain their
  rules.
- The descriptions of the pull requests, except their Changelog section, and the bodies of the
  commit messages.
- The names in SimOptix, and the text that SimOptix shows in OBS. Examples are the names of the
  sources and the settings, and the source name "SimOptix: VR Mirror".

## SimOptix's words

Use the names of SimOptix's functions, and the words that drivers use for them, in all text.
Examples are "G-meter", "Headset Eye", "race auto-record", "lap", "corner" and "braking point". Add
each of these words that STE does not approve to the terms file. Do not replace it with an approved
word, or with a description of how the code operates.

## Exact verbs

Use the verb that describes the action exactly. Do not use these verbs in place of the exact verb:

| Do not write | When | Write |
|---|---|---|
| give (gives, gave, given) | A doc, a log, a table, a program or a game "gives" information or data: "the log gives the path" | The exact verb: "the log shows the path", "the table lists the settings", "LMU's shared memory has the field", "the function returns the value" |
| tell | A doc, a line, a table or a program "tells" a fact: "a line tells the change" | "a line describes the change", "the log states the cause" |
| name, as a verb | It means list, mention or specify: "the description names the runs" | "lists", "mentions", "specifies" |
| identify | It means list: "the pull request identifies the runs that changed" | "lists" |
| bring | Data "brings" a value: "an update that brings a new step" | "has", "contains", "sends" |

These uses stay:
- A person tells a person: "tell the user".
- "Tell A from B".
- "Named after", and "name" for the act of giving a name to an item.
- "Identify a build by its commit hash".
- An instruction to the writer, where the phrase is natural: "give a cause".

STE does not approve the verbs describe, list, state, mention and explain. Its dictionary uses GIVE,
TELL or SHOW for these meanings. In these docs, the five verbs are technical verbs (terms file). Use
them.
