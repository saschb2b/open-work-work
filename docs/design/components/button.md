---
type: Component
title: Button
description: Starts something or opens a page. Its hotkey is the white letter in its words.
tags: [navigation, game, menu, launcher]
applies_to: [game, menu, launcher]
symbols:
  games/warcraft-3/common/options_keys.h: [OptionsPage_Hotkey, OptionsPage_KeyFree]
  games/warcraft-3/game/hud/hud_menu_options.c: [EscRowButton]
  games/warcraft-3/menu/screens/options_hotkeys.c: [HK_BuildButton]
examples: [button.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Button

## Use it for

Opening a page, starting something, closing a dialog. A button never holds a setting.

## Kinds

| Kind | Where | Size |
|---|---|---|
| List button | opens a page from a list, all of them the same width below each other | retail's full button |
| OK and Cancel | the bottom of a dialog, OK left | two halves of a row |
| Row button | at the end of the row it belongs to, opens the page about that one setting, which leads back here | as tall as a pop-up |

A row button's words are as large as the row's label and centered. A full button's words are placed for its height and
sat on the lower edge of the small one.

## States

| State | Look |
|---|---|
| Ready | words in `{colors.label}`, the hotkey in `{colors.hotkey}` |
| Under the pointer | retail's glow |
| Pressed | the words move a little down and right with it |
| Not now | words in `{colors.disabled}`, no hotkey |

## Hotkeys

Every list button has a letter, white in its words. No two on one screen share it. `OptionsPage_Hotkey` keeps the
letter the words mark if it is free, and else takes the first free one, because retail's translations use other
letters than ours. More in [keyboard and hotkeys](../behaviors/keyboard-and-hotkeys.md).

## Do

- Name the page or the act: "Hotkeys", "Calibrate". Verbs for acts, nouns for pages.
- Put the page about one setting behind a row button, not into the list. HDR Calibration was a seventh button beside
  the pages it is a part of.

## Don't

- Don't add a button to a list that is full. Options has six, and its box in the main menu holds six
  ([limits](../patterns/options-pages.md#limits)).
- Don't show a button that does nothing. Retail's Network button opened a page with nothing in it and is hidden.

## Related

- [Dialog](dialog.md), whose bottom holds OK and Cancel
- [Launcher](../../first-run-setup.md#how-it-looks), whose pills and Play button have their own look
