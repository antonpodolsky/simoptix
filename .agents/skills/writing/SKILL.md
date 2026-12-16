---
name: writing
description: The language of SimOptix's docs and issues, SimOptix's words and the exact verbs. Use this skill when you write or change a doc, an issue or a comment on an issue.
---

# The language of the docs and issues

Write the docs, the issues and the comments on issues in natural, precise English for their readers
(docs skill, "The readers of each doc", and issues skill, "The reader of an issue").

The text must read naturally to its reader as a whole: each paragraph, list and section, not only
each sentence. When you change a word, for example to use an exact verb or a new name, and the
sentence becomes hard to read, do not replace only that word. Write the sentence again, and also the
text around it when necessary.

Do not use em dashes.

Let the reader reach the subject and the verb early. Do not start a sentence with a long list or a
long clause. Put the list after the verb, or in a bullet list. Write "The docs are the READMEs,
`CONTRIBUTING.md`, `AGENTS.md` and the files in `.agents\skills\`", not "The READMEs,
`CONTRIBUTING.md`, `AGENTS.md` and the files in `.agents\skills\` are the docs".

Use the possessive form for an owner: "the game's memory", "Pimax's SDK headers", "a contributor's
PC". Do not write "the memory of the game". Use "of" only when a possessive is not natural, for
example "a failure of the code".

Before you add or change text in a section, read all of the section. After the change, read the
section again as a whole, and make sure that:
- Each fact is in its correct section, and no other section of the doc states it again.
- The change makes no sentence of the section incorrect.
- Each pronoun and each reference, for example "these" or "the list below", identifies the correct
  item.
- Each item has one name in the doc.

When the change uses a new name for an item, replace the old name (dev skill, "A rename is
complete").

Much of the existing text in the docs does not follow this skill. When you write or change text,
follow this skill, even where the text around it is worded differently. Do not copy a phrase from
the text around it only to match its style. Do not change the name of an item to match the new
wording (dev skill, "One item has one name, everywhere").

## SimOptix's words

Use the names of SimOptix's functions, and the words that drivers use for them, in all text.
Examples are "G-meter", "Headset Eye", "race auto-record", "lap", "corner" and "braking point". Do
not replace one of these words with a more general word, or with a description of how the code
operates.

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
