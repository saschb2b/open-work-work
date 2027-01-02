---
type: Behavior
title: Changes and undo
description: A change applies at once, OK keeps it, and Cancel and Escape take it back.
tags: [settings, behavior, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/menu/screens/options_controls.c: [OptionsMenu_KeepSettings, OptionsMenu_PutBackSettings, OptionsMenu_SetKept]
  games/warcraft-3/menu/menu_render.c: [UI_PopupKey]
  games/warcraft-3/game/hud/hud_menu.c: [MenuSetBack]
  client/cl_window.c: [CL_WindowFinishCvarTransaction, CL_WindowEscapeCommand]
sources:
  - resource: tools/oww.py retail
    title: Measurements in Warcraft III 1.29.2, 2026-12-13 to 2026-12-22
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Changes and undo

## The rule

| The player | What happens |
|---|---|
| changes a control | it applies at once, to be seen and heard |
| OK | the change stays, also after the next start |
| Cancel | everything changed since the start of the visit goes back |
| Escape | the same as Cancel, one step at a time |

So a player can try a setting without fear, and there is no Apply button and no question about unsaved changes. 1.29.2
works the same way (measured on its Gameplay page).

## What a visit is

| Where | It begins | OK and Cancel lead to |
|---|---|---|
| Main menu | when Options opens. All pages belong to it, so Cancel takes back the changes of every page | the main menu |
| Game | when a page opens. Each page is its own visit | the list of pages |
| Game, a page behind a [row button](../components/button.md#kinds) | when the button is pressed, inside the visit of the page with the row | that page |

HDR Calibration and Reforged Graphics are the pages of the last kind, the second in the main menu too. HDR's Cancel takes back only what was changed on it, so the HDR a player
has just ticked on Video stays ticked. Its OK hands the changes to Video, whose Cancel can still take them back.

What only a restart or a new window can change says so: HDR has it in its words, and Display opens the window anew when
the player presses OK.

A page that writes a file at once is no part of the visit. Hotkeys is the only one. Its OK and Cancel both lead back to
Gameplay, and the setting it switches on with the file stays (`OptionsMenu_SetKept`).

## One step at a time

Escape undoes the last thing the player opened, never more than that:

1. an open list closes, its setting unchanged
2. a page goes back to where it came from
3. the list of pages goes back to the game menu, the game menu to the game

Typing in an edit box is no step of its own in the main menu: Escape there leaves the screen and what was typed is
dropped, as in 1.29.2.

## Do

- Give a new page the shared OK and Cancel. Both screens then handle its changes without any code of the page.
- Lead a page back to what opened it: the list, or the page with the row button.
- Show the restored value on the control as well, before the page slides away.

## Don't

- Don't ask "Are you sure?" for something Cancel can take back. Ask before what can't be taken back: deleting a save,
  leaving a running game.
- Don't write `config.cfg` while the player is still trying things.

## Related

- [Client windows](../../architecture/client-windows.md#server-authored-cvar-controls): how the client remembers a
  page's values
- [In-game menu](../../games/warcraft-3/in-game-menu.md#escape): where Escape goes from each page
