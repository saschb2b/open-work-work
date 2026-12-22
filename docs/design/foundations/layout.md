---
type: Layout
title: Layout
description: One left edge, one column for the controls and retail's own steps from line to line.
tags: [layout, tokens, settings, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_pages.h: [optionsArt_t, optionsPlace_t, OptionsPage_Hang, OptionsPage_Place, OptionsPage_Say]
  games/warcraft-3/game/hud/hud_menu_options.c: [EscArt]
  games/warcraft-3/menu/screens/options_pages.c: [OptionsMenu_Art]
tokens:
  layout:
    dialog-width: "0.288"
    dialog-height: "0.432"
    dialog-grow: "0.048"
    dialog-inset: "0.035"
    line-width: "0.216"
    control-width: "0.125"
    label-width: "0.08725"
    check-step: "0.024"
    row-step: "0.028625"
    group-gap: "0.01125"
    menu-control-width: "0.1775"
    menu-check-step: "0.029"
    menu-row-step: "0.03925"
code:
  games/warcraft-3/game/hud/hud_menu.c:
    layout.dialog-grow: HUD_OPTIONS_GROW
examples: [layout.do.html, layout.dont.html]
sources:
  - resource: UI/FrameDef/UI/EscMenuOptionsPanel.fdf
    title: Warcraft III 1.29.2, the in-game Options dialog
  - resource: UI/FrameDef/Glue/OptionsMenu.fdf
    title: Warcraft III 1.29.2, the main menu's Options screen
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Layout

## Units

Warcraft III measures its interface in shares of the screen, not in pixels: 0.6 units are the whole height. So 0.001 is
1.2 pixels at 720 lines and 1.8 at 1080, and everything grows with the window. A 4:3 picture is 0.8 units wide, a wider
one shows more to the sides.

## One column

A page has two vertical edges, and every line keeps to them:

- Headings, labels, notes and checkboxes start at the left edge, `{layout.dialog-inset}` from the dialog's frame.
- Every pop-up and slider ends where the line ends and is `{layout.control-width}` wide, so they start below each other
  too. A line is `{layout.line-width}` wide, which leaves as much room on the right as on the left.

A label has what is left, `{layout.label-width}`, and wraps there. It never moves its control.

The main menu's page has the same two edges with more room. The controls start where retail's Resolution row has its
pop-up and are `{layout.menu-control-width}` wide.

**A control never hangs from the end of its label.** That was the fault behind boxes that ran over the dialog's frame:
each page had a column of its own, as far right as its first label was long.

## Steps

| From | To | In the game | Main menu |
|---|---|---|---|
| checkbox | checkbox | `{layout.check-step}` | `{layout.menu-check-step}` |
| row | row | `{layout.row-step}` | `{layout.menu-row-step}` |
| group | next heading | `{layout.group-gap}` more | 0.02 more |

A row is a label with a slider or pop-up beside it. Rows are measured from middle to middle, so a label of two lines,
as German has them, leaves the rows in step.

These are retail's own distances. The code reads them from the layout files (`EscArt`, `OptionsMenu_Art`) and has no
number of its own. Do the same: take the gap between two of retail's rows of that kind.

## The dialog

The in-game Options dialog is `{layout.dialog-width}` wide and `{layout.dialog-height}` high for its list and all of its
pages. That is `{layout.dialog-grow}` more than retail's, for our larger text and the fuller pages.

## Do

- Look at the page at 1280x720 and at 1024x768, in English and in German.
- Leave the space empty when a page is short. Even steps look calm, spread rows look unfinished.

## Don't

- Don't write a coordinate in C for a frame retail's file can give a place to.
- Don't center settings, and don't indent a setting below its heading. The gap makes the group.

## Related

- [Options pages](../patterns/options-pages.md): the order of lines on a page, and how much fits
- [Writing layouts](../../ui-authoring.md)
- [Screens other than 4:3](../../architecture/ui-canvas.md)
