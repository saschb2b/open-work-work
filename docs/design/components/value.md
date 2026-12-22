---
type: Component
title: Value
description: A setting the player can read but not change on this screen, as a label with its value at the end of the row.
tags: [settings, controls, game]
applies_to: [game]
symbols:
  games/warcraft-3/game/hud/hud_menu_gameplay.c: [UI_ShowGameMenuCustomKeys, UI_ShowGameMenuDifficulty]
examples: [value.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Value

## Use it for

What a running game can't change but a player wants to know: whether custom keyboard shortcuts are on, the
difficulty of a campaign mission.

## Anatomy

| Part | Rule |
|---|---|
| Label | `{colors.label}`, left, ends in a colon |
| Value | `{colors.value}`, its right edge where the column ends |

White means "this is how it is". It is the same white as a pop-up's chosen name and a page's notes.

## Do

- Show the value the game runs with, not the one the main menu holds by now. They differ once somebody changed the
  setting on another machine or in the launcher.
- Leave the row out where it means nothing, as Difficulty in a melee game.

## Don't

- Don't show a grey checkbox or pop-up for this. Grey says "not now", and the player looks for what would unlock it.

## Related

- [Pop-up](pop-up.md) and [checkbox](checkbox.md), for what can be changed
- [In-game Options](../../gameplay-and-sound-options.md#in-game-options)
