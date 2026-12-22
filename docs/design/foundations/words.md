---
type: Voice
title: Words
description: Retail's own strings first, then short plain words in the same shape everywhere.
tags: [words, settings, game, menu, launcher, editor]
applies_to: [game, menu, launcher, editor]
symbols:
  games/warcraft-3/common/options_controls.h: [COLON_PARTICLES, UNIT_SOUNDS]
  games/warcraft-3/common/options_pages.h: [KEY_MULTIPLAYER]
examples: [words.do.html, words.dont.html]
sources:
  - resource: UI/FrameDef/GlobalStrings.fdf
    title: Warcraft III 1.29.2, the interface's words in the player's language
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Words

## Retail's words first

Look in retail's `GlobalStrings.fdf` before you write a word (`oww data grep "Particles" UI`). If it has the word for
the same thing, use its key. The player then reads it in their own language, and it matches the rest of the game. Keys
work everywhere a text does: `COLON_PARTICLES` is "Particles:" in English and "Partikel:" in German.

Our own words are English in every language. That is one more reason to need few of them.

## Shape

| What | Capitals | Ends with | Example |
|---|---|---|---|
| Title of a page | every word | nothing | Image Quality Options |
| Button | every word | nothing | Previous Menu |
| Label of a pop-up, slider or value | every word | a colon | Render Scale: |
| Checkbox that is a setting's name | every word | nothing | Vertical Sync |
| Checkbox that finishes its heading | first word only | nothing | Elapsed game time |
| Heading | first word only, or a name | a colon | Show during a game: |
| Choice in a list | first word, or a name | nothing | Real-time |
| Note | a sentence | a full stop | Lower these if the game runs slowly. |

## Say

- What the player gets: "Sound in Background". How it works belongs in the documentation.
- The condition, in brackets behind the name: "HDR (after a restart)".
- The same name everywhere. A setting is called the same in the main menu, in the game, in the launcher and in the
  manual.
- American spelling, as retail writes: color, armor, center.

## Don't say

- What the player already knows from where they are: on the Sound page it is "Music", not "Music Volume".
- "Enable", "Use" or "Show" before a name. The tick says so.
- Two names for one thing. "Graphics" and "Video" were two pages nobody could tell apart, so one is Image Quality now.
- Anything in a joking or pushing tone, and no exclamation mark.

## Length

A label has room for about 16 letters in the game before it wraps, a checkbox for about 34. German needs a third more.
If the words do not fit, look for a shorter word before you look for more room.

## Related

- [Choosing a control](../guidelines/choosing-a-control.md)
- [Heading and note](../components/heading-and-note.md)
