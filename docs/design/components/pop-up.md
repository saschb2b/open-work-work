---
type: Component
title: Pop-up
description: A setting with three to eight named choices. The row shows the one that is chosen.
tags: [settings, controls, dropdown, select, list, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_controls.h: [OPT_CHOICE, OPT_POPUP, optionsMenuItem_t]
  games/warcraft-3/common/options_pages.h: [OptionsPage_PopUp, OptionsPage_Place, optionsPlace_t]
  client/cl_window.c: [MAX_WINDOW_CVAR_STOPS]
examples: [pop-up.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Pop-up

## Use it for

A setting with three or more choices that have names: Particles, FPS Limit, Audio Mode. Two choices are a
[checkbox](checkbox.md). Without names it is a [slider](slider.md).

## Anatomy

| Part | Rule |
|---|---|
| Label | `{colors.label}`, left, ends in a colon, wraps before the column |
| Box | in the page's one column, all boxes the same width, shows the chosen name in `{colors.value}` |
| Arrow | at the right end of the box |
| List | opens under the box and covers what is below it, one line for each choice |

The column is the point of the arrangement. Every pop-up and slider of a screen starts at the same place, however long
the labels are. The boxes used to start where the first label ended, so each page had a column of its own and a long
label pushed the boxes over the dialog's frame.

## States

| State | Look |
|---|---|
| Closed | the chosen name |
| Open | the list, the row under the pointer lit |
| Can't be changed now | the box grey, the name still white, for example HDR's pop-ups while the display shows no HDR |

A click opens the list and a click on a line chooses and closes it. A click elsewhere or Escape only closes the list, the
page stays open. The choice applies at once.

## Do

- Put the choices in an order the player can guess: from least to most, or from off to full.
- Name what the choice looks like, not how it works: "Real-time", not "cascaded shadow maps".
- Use retail's words for retail's steps: `OFF`, `LOW`, `MEDIUM`, `HIGH` are translated in every language.

## Don't

- Don't exceed eight choices. The in-game list has no scrollbar (`MAX_WINDOW_CVAR_STOPS`), and the values share an
  80-byte action.
- Don't start a page with a pop-up. Its box is taller than a line of text and touches the title.

## In code

```c
static optionsMenuItem_t const opt_dynamics[] = {
    { "Wide", 0 },
    { "Normal", 1 },
    { "Night", 2 },
};
[OPTC_AUDIO_MODE] = OPT_POPUP("s_dynamics", 0, "Audio Mode:", opt_dynamics),
```

A list the screen has to make itself (`items` left out) stands in the main menu only: the server writes the in-game
dialog and can't know what is on the player's machine. There are two. `tools/design_settings.py` names them, so that a
row without choices is not one by mistake.

- **Output Device** lists the computer's devices. The box shows the chosen one.
- **Muted Players** lists what the player has gathered, and a pick takes one away. The box shows how many there are ("2
  players", or None) and each line says what a click on it does ("Unmute Foe"), since nothing in the list is chosen.

## Related

- [Layout](../foundations/layout.md): the column and the step from row to row
- [Changes and undo](../behaviors/changes-and-undo.md)
