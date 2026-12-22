---
type: Component
title: Slider
description: A setting with a range whose steps have no names, such as a volume or a speed.
tags: [settings, controls, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_controls.h: [OPT_VOLUME, OPT_SPEED, OPT_GAMMA, OPTIONS_GAMMA_BRIGHT]
  games/warcraft-3/common/options_pages.h: [OptionsGammaNotch]
examples: [slider.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Slider

## Use it for

A range the player sets by ear or by eye: volumes, scroll speeds, gamma. If the steps have names, it is a
[pop-up](pop-up.md).

## Anatomy

| Part | Rule |
|---|---|
| Label | `{colors.label}`, ends in a colon |
| Track | in the page's one column and as wide as a pop-up |
| Knob | shows the value, nothing is written beside it |
| End words | only where left and right could be mixed up: Dark and Bright, minus and plus, in `{colors.value}` |
| Notch | marks one value worth returning to, as gamma's 1.0 |

More is always on the right.

## States

| State | Look |
|---|---|
| Live | retail's track with its blue knob |
| Can't be changed now | track and knob grey, the knob kept where it is. Game Speed in a game of several players |

The value follows the knob while it is dragged, so a volume is heard and gamma is seen. A volume at the left end is
off: there is no second switch beside it.

## Do

- Let the default be a place the player can find again: an end, the middle or a notch.
- Give the range two ends that are both usable. The scroll speeds go from 200 to 2600 world units a second, not to 0.

## Don't

- Don't write the number beside the track, unless a player needs it to compare. HDR's peak in nits is one.
- Don't add a checkbox that turns the same thing off. Retail's Sound and Music boxes went for that reason.

## In code

```c
[OPTC_MUSIC_VOLUME] = { "s_musicvolume", OPT_VOLUME, 0.18f, "Music:" },
```

The kind holds the range: `OPT_VOLUME` is 0 to 1, `OPT_SPEED` and `OPT_GAMMA` have their ends at the top of
`options_controls.h`. A new range is a new kind, mapped once for each screen.

## Related

- [Layout](../foundations/layout.md)
- [HDR Calibration](../../video-and-graphics-options.md#hdr-calibration), whose slider bends its scale around the common
  peaks
