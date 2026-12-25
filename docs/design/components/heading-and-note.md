---
type: Component
title: Heading and note
description: Words over a group of settings, and a white line that says what a player could not guess.
tags: [settings, words, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_pages.h: [OPTL_HEADING, OPTL_NOTE]
examples: [heading-and-note.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Heading and note

## Use it for

A **heading** when a page holds more than one group, or when several settings answer the same question. A **note**
when the page has a fact that a player could not guess and should know before they decide.

## Anatomy

| Part | Look | Rule |
|---|---|---|
| Heading | `{colors.label}`, the size of a label | ends in a colon, one line, on the left edge of the settings below it |
| Note | `{colors.value}`, the size of a label | a whole sentence with a full stop, one line, right below what it is about |

A heading stands closer to its group than to what is above it. That gap is what makes the group, there is no line or
box around it.

## Do

- Let the heading start the sentence that each setting ends: "Show me what my allies are planning:", then "Their
  cursors". The settings get short, and nobody has to repeat the subject.
- Put the note where it is needed: "Lower these if the game runs slowly." stands first on its page, "Two players hold a
  copy that shows the whole map." after the setting that has them do so.
- Let the heading say what it can. "Show only my allies what I am planning:" needs no second line that enemies and
  observers see none of it. It had one until 2026-12-25, and a page has few lines.

## Don't

- Don't put a heading over a page with one group. The title has said it.
- Don't explain a setting's words in a note. If they need explaining, the words are wrong.

## Related

- [Words](../foundations/words.md)
- [Options pages](../patterns/options-pages.md)
