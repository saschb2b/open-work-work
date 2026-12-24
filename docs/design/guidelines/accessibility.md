---
type: Accessibility
title: Accessibility
description: The floor for everything we draw. Never by color alone, never too small, never out of reach.
tags: [accessibility, readability, game, menu, launcher, editor, website]
applies_to: [game, menu, launcher, editor, website]
symbols:
  games/warcraft-3/common/options_controls.h: [OPTC_SUBTITLES, OPTC_MONO, OPTC_HEALTH_BARS]
sources:
  - resource: https://gameaccessibilityguidelines.com/full-list/
    title: Game Accessibility Guidelines
  - resource: https://www.w3.org/TR/WCAG22/#contrast-minimum
    title: WCAG 2.2, contrast
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Accessibility

What is new must hold all of this. What is retail's stays as it is, and a setting can help where it falls short.

| Rule | How we keep it |
|---|---|
| Never by color alone | A tick, a word or a shape says it as well. An ally's ring is broken, "Denied" is a word |
| Text is large enough | Nothing below `{type.label}`, which is 13 pixels at 720 lines. Our text stands larger than retail's on purpose |
| Text stands out | At least 4.5 to 1 against what is behind it. Gold on our panels has 8 to 1 or more, white 12 to 1 |
| Grey means "not now" | It is the only text allowed to be faint. Nothing a player has to read is grey |
| Everything can be reached | By mouse, by keyboard and by controller ([keyboard and hotkeys](../behaviors/keyboard-and-hotkeys.md)) |
| Targets are large enough | A checkbox is 29 pixels at 720 lines, a list button 42. The words of a checkbox are not part of it |
| Never by sound alone | Speech has subtitles, an attack on the base has a mark on the minimap |
| Nothing flashes | Never more than three times a second, and no large area at all |
| No reading against the clock | What has to be read stays until the player closes it. A single-player game pauses behind a dialog |
| Every language fits | German needs a third more room. Letters the game's font lacks come from [the fallback](../../font-fallback.md) |

## What players can set

| For | Setting |
|---|---|
| Hearing | Subtitles, a slider for each kind of sound, Mono Audio, Audio Mode "Night" |
| Seeing | Gamma, Always show Health Bars, [Health Bars by side](../../games/warcraft-3/health-bar-colors.md), Reforged Player Colors, ally colors on Alt+A |
| Moving | both scroll speeds, no scrolling at the edge, [every hotkey](../../games/warcraft-3/hotkey-editor.md), [controllers](../../games/warcraft-3/gamepad-controls.md) |
| Attention | each mark of ours over the battlefield can be turned off by itself |

These are not on a page of their own. A page called Accessibility would hide Subtitles from everybody who doesn't think
of themselves as needing it.

## Do

- Look at a picture of it in grey. If two things look the same, they need another shape.
- Turn the sound off and play the feature once.

## Don't

- Don't make a feature harder to see as its "off" state. Off is off.
- Don't call a setting by who it is for. Say what it does.

## Related

- [Color](../foundations/color.md) and [type](../foundations/type.md)
- [Battlefield marks](../patterns/battlefield-marks.md)
