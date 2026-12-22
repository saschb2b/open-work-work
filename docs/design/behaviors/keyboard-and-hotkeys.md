---
type: Behavior
title: Keyboard and hotkeys
description: The white letter in a button's words presses it. Escape goes back. A controller reaches everything.
tags: [keyboard, controller, behavior, game, menu, launcher, editor]
applies_to: [game, menu, launcher, editor]
symbols:
  games/warcraft-3/common/options_pages.h: [OptionsPage_Hotkey, OptionsPage_KeyFree]
  client/cl_window.c: [CL_WindowKeyEvent, CL_WindowGamepadNavigate]
  games/warcraft-3/menu/menu_main.c: [M_KeyEvent, M_GamepadNavigate]
  client/cl_launcher_draw.c: [LD_FOCUS]
sources:
  - resource: tools/oww.py retail
    title: Measurements in Warcraft III 1.29.2, 2026-12-13 to 2026-12-22
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Keyboard and hotkeys

## The keys

| Key | In the game | Main menu | Launcher |
|---|---|---|---|
| A white letter | presses its button | shown, and not read yet ([#3372](https://github.com/saschb2b/open-work-work/issues/3372)) | |
| Escape | one step back | one step back | closes a dialog |
| Enter | in an edit box, the button it belongs to | the same | presses what has the focus |
| Arrows, Tab | the camera and subgroups | | move the focus |
| D-pad | the nearest button that way | the same | the same |
| A and B on a controller | click, Escape | the same | the same |

The World Editor uses a desktop program's keys: Ctrl+S, Ctrl+Z, Delete ([its page](../../editor/shell.md)).

## Which letter

- A letter of the words themselves, white inside the gold ones: `|CffffffffV|Rideo`.
- No two buttons that are visible together share one.
- Retail's letter stays where retail has the button. Translations have their own, so never write one down in C.
- A new button takes the letter its words mark if it is free, and else the first free letter (`OptionsPage_Hotkey`).
- A button without a free letter has no white one. It is better to show none than one that does something else.

## Who gets the key

1. an open list: Escape closes it
2. an edit box that is being typed in: every letter and digit
3. the dialog in front, which lets nothing through to what is behind it
4. the game: orders, groups, the camera

## Do

- Make everything reachable without a mouse. The D-pad goes to whatever can be clicked, so a new control needs no code
  for it, as long as it is a real button, checkbox, slider or pop-up.
- Show the focus only after a key or the controller moved it. The launcher's ring is `{launcher.focus}`. A mouse has
  its own pointer and needs no ring.

## Don't

- Don't give a setting a key of its own. `Alt` for formations and the like are the game's own keys, and the player can
  change those on the Hotkeys page.
- Don't take a key the player may have bound. New keys go into `share/config.cfg`, where a player can change them.

## Related

- [Changes and undo](changes-and-undo.md): what Escape takes back
- [Hotkey editor](../../games/warcraft-3/hotkey-editor.md) and [custom keys](../../games/warcraft-3/custom-keys.md)
- [Controllers](../../games/warcraft-3/gamepad-controls.md)
