---
type: Component
title: Checkbox
description: A setting with two states. Its words say what a tick gets.
tags: [settings, controls, toggle, switch, game, menu]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_controls.h: [OPT_CHECK, OPT_UNCHECK]
  games/warcraft-3/common/options_pages.h: [OptionsPage_Line, OPTF_BESIDE]
examples: [checkbox.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Checkbox

## Use it for

Every setting with exactly two states, and nothing else ([the rule](../guidelines/choosing-a-control.md)).

## Anatomy

| Part | Taken from | Rule |
|---|---|---|
| Box | retail's `TooltipsCheckBox` | first on the line, never at its end |
| Words | retail's `TooltipsLabel` | right of the box, `{colors.label}`, wrapped before the end of the line |

Checkboxes stand below each other, one step apart (`{layout.check-step}`). Where a screen is wide enough for two, a
second one may stand beside the first (`OPTF_BESIDE`), if the two belong together, like Mono Audio and Sound in
Background. On a narrower screen it goes below by itself.

## States

| State | Look |
|---|---|
| Off | an empty box |
| On | a gold tick |
| Can't be changed now | a grey box, the tick kept, the words still gold |

The state is the tick, not a color. A click on the box flips it. The change applies at once, and
[Cancel](../behaviors/changes-and-undo.md) takes it back.

## Do

- Group checkboxes that answer the same question under a [heading](heading-and-note.md) and let each finish its
  sentence: "Show during a game:", then "Elapsed game time".
- Store 1 for a tick (`OPT_CHECK`). `OPT_UNCHECK` is there for retail's one negated box.

## Don't

- Don't write a colon after the words: they are the choice, not the label of one.
- Don't make one box switch two things. Give each its own.

## In code

A row of `options_controls[]` and a line on a page. The box, its words and its action come from the builder:

```c
[OPTC_VSYNC] = { "r_vsync", OPT_CHECK, 0, "Vertical Sync" },
```

## Related

- [Pop-up](pop-up.md), for three choices and more
- [Adding a setting](../patterns/adding-a-setting.md)
