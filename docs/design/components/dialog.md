---
type: Component
title: Dialog
description: The framed box over the running game, one height for a list and all of its pages.
tags: [game, window, modal, panel]
applies_to: [game]
symbols:
  games/warcraft-3/game/hud/hud_menu.c: [HUD_OPTIONS_GROW, MenuPlace, MenuSetBack]
  games/warcraft-3/game/hud/hud_window_state.c: [UI_HudBlocked]
examples: [dialog.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Dialog

## Use it for

What a player opens during a game and closes again: the game menu, Options, Save, Allies. The main menu has panels in
place of dialogs, which slide in and out.

## Anatomy

| Part | Rule |
|---|---|
| Frame | retail's `EscMenuBackdrop`, nothing of the content touches or crosses it |
| Title | centered, `{colors.value}`, always at the same place |
| Content | starts `{layout.dialog-inset}` right of the frame and ends as far from the other side |
| OK and Cancel | at the bottom, always at the same place. A list has its way back there |

The Options list and all of its pages share one height, 0.432 of the screen's 0.6. When a page change moved the frame,
the pointer was suddenly over another button.

## Behavior

- Escape goes one step back, as Cancel does: from a page to its list, from the list to the game menu
  ([changes and undo](../behaviors/changes-and-undo.md)).
- The HUD behind a dialog takes no clicks. What the HUD draws over the world where the title stands, such as the
  elapsed game time, is left out while the dialog is open (`UI_HudBlocked`).
- In a single-player game the dialog pauses the game, in a multiplayer game it does not.

## Do

- Check the longest page and a long language. German wraps where English fits on one line.
- Give a page that does not fit another page beside it, by topic.

## Don't

- Don't shrink the text or the steps to make room. The text is larger than retail's on purpose.
- Don't grow the dialog for one page.

## Related

- [Layout](../foundations/layout.md): the sizes and steps
- [Client windows](../../architecture/client-windows.md): how the game sends a dialog to the client
