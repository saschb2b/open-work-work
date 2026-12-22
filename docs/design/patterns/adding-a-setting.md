---
type: Pattern
title: Adding a setting
description: From the question whether it should be one to the pictures of both screens.
tags: [settings, how-to, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_controls.h: [optionsControlId_t, options_controls, OPT_CHECK]
  games/warcraft-3/common/options_pages.h: [OPT_LINE]
  common/cvar.c: [CVAR_ARCHIVE, CVAR_UI, CVAR_USERINFO]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Adding a setting

## Should it be one?

A setting hands a decision to the player. That costs a line on a page with little room and a moment of everybody who
reads it. So ask first:

- Would players choose differently, and know why? Then it is a setting.
- Is one answer right for nearly all of them? Build that answer and leave the choice out.
- Is it for finding a fault, or for one person in a thousand? A cvar without a line is enough.
- Does it add something to 1.29.2? It gets one switch and is on from the start
  ([additions are opt-out](../guidelines/additions-are-opt-out.md)).

## The steps

1. **The control** follows from the number of states ([choosing a control](../guidelines/choosing-a-control.md)).
2. **The page and the place** on it follow from what it answers ([options pages](options-pages.md#which-page)).
3. **The words** are retail's if it has them ([words](../foundations/words.md)).
4. **The cvar** is registered in `common/cvar.c` with `CVAR_ARCHIVE | CVAR_UI`, and `CVAR_USERINFO` as well if the game
   acts on it and not the client. Its default is what a new player gets.
5. **The row**: an id in `optionsControlId_t`, below the comment that names its page, and its line in
   `options_controls[]` with the same default.
6. **The place**: `OPT_LINE(OPTC_…, 0)` in the page's list in `options_pages.h`. Now it is in both screens.
7. **The book**: `oww design --write` puts it into the [table of every setting](options-pages.md#every-setting).
8. **The pictures**: look at the page in both screens, with the commands below.

For a checkbox that is two lines of code and one cvar. There is nothing to draw, to place or to restore.

## What is tested already

| Test | Fails when |
|---|---|
| `wc3_options_pages.*` in `wc3-engine` | a pop-up has fewer than three choices, a setting is on no page or on two, a line runs over the frame, over OK or into another |
| `menu_options_layout.*` in `menu` | the same in the main menu, or the control does not set its cvar |
| `commands.options_cvars*` in `commands` | the cvar is not kept, or not open to the in-game dialog |
| `commands.the_shipped_config*` in `commands` | `config.cfg` gives a new player something else than the table says |
| `oww design` | the table on the options page is out of date |

So a new setting needs tests only for what it does.

## Look at it

```sh
python3 tools/oww.py shot menu_options --size 1280x720 --do 'uiclick QualityButton; wait 3; shot quality'
python3 tools/oww.py shot 'Maps/(2)PlunderIsle.w3m' --size 1280x720 \
  --do 'wait 6; cmd menu; wait 1; cmd wc3_menu_options; wait 1; cmd wc3_menu_options_quality; wait 1; shot quality'
```

## Changing one later

- **Another default** reaches only new players, since everybody else has the old value in `config.cfg`. A `cvarretired`
  line in the shipped file brings it to them once ([changed defaults](../../architecture/runtime.md#changed-defaults)).
- **A third choice** makes a checkbox a pop-up. Keep the cvar and the two values it had.
- **Taking one away** takes the line, the row, the cvar and the table's entry. Say on the page about the feature why.

## Related

- [Options pages](options-pages.md): order, limits and the table
- [How the pages are built](../../options-pages.md)
