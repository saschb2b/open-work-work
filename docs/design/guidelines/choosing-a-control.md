---
type: Guideline
title: Choosing a control
description: Which control a setting gets follows from how many states it has.
tags: [settings, controls, game, menu, launcher, editor]
applies_to: [game, menu, launcher, editor]
symbols:
  games/warcraft-3/common/options_controls.h: [optionsControlKind_t, OPT_CHECK, OPT_CHOICE, OPT_VOLUME]
examples: [choosing-a-control.do.html, choosing-a-control.dont.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Choosing a control

## Rule

Count the states the player can leave the setting in. The control follows from that number, never from what the row
above it happens to be.

| The setting has | Control | For example |
|---|---|---|
| two states | [checkbox](../components/checkbox.md) | Vertical Sync |
| three to eight named choices | [pop-up](../components/pop-up.md) | Unit Shadows: Off, Classic, Real-time |
| a range whose steps have no names | [slider](../components/slider.md) | Music |
| a value this screen can't change | [value](../components/value.md) | Custom Keyboard Shortcuts in a running game |
| more to it than one row can hold | its own control, and a [button](../components/button.md) at the end of the row | HDR, and Calibrate |
| a number or name only the player knows | an edit box | Game Port |

The rule holds on every surface. Only the checkbox looks different: the launcher draws it as a switch
(`CL_SetupToggle`), because its rows are wide and read like a phone's.

## Why

A checkbox shows both states at once, says which one is on, and takes one click. A pop-up with Off and On hides the
choice, has to be opened to find out that there are only two, and takes two clicks. Twelve settings were such pop-ups
until 2026-12-22, when the owner asked for checkboxes: two states in a list are "not a good game UX".

Fewer kinds of control also make a page faster to read. The player sees at a glance what can be ticked and what has
to be chosen.

## Do

- Write the words of a checkbox so that they say what a tick gets: "Enhanced Water", "Sound in Background".
- Give a two-state setting that grows a third choice a pop-up. Its cvar and the values people have saved stay.
- Say a condition in the words when there is one: "HDR (after a restart)", "FSR 1 Upscaling (below 100%)".

## Don't

- Don't offer Off and On, Classic and Enhanced, or Yes and No in a list.
- Don't write a question or a negation on a checkbox. "Disable Mouse Scroll" is retail's and stays, new ones say what
  a tick turns on.
- Don't use a slider for a few named steps, or a pop-up for more than eight choices: an in-game list has no scrollbar.

## Related

- [Options pages](../patterns/options-pages.md): how the rows stand on a page
- [Adding a setting](../patterns/adding-a-setting.md): the steps in the code
- [Words](../foundations/words.md): capitals, colons and retail's own strings
