---
type: Typography
title: Type
description: Fonts and sizes on each surface, and the smallest text we allow.
tags: [type, tokens, readability, game, menu, launcher, editor, website]
applies_to: [game, menu, launcher, editor, website]
tokens:
  type:
    title: "0.015"
    button: "0.013"
    label: "0.011"
    menu-label: "0.013"
    mine-count: "0.03"
    editor-title: "14px"
    editor-body: "13px"
    editor-small: "11.5px"
code:
  games/warcraft-3/game/hud/hud_mine_workers.c:
    type.mine-count: MINE_LABEL_HEIGHT
  editor/edp_theme.h:
    type.editor-title: EDP_FONT_TITLE
    type.editor-body: EDP_FONT_BODY
    type.editor-small: EDP_FONT_SMALL
sources:
  - resource: UI/FrameDef/UI/EscMenuTemplates.fdf
    title: Warcraft III 1.29.2, the in-game menu's text templates
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Type

## Game and main menu

The font is the one the player's Warcraft III names in its skin file, Friz Quadrata in most languages. Sizes are in
[FDF units](layout.md#units), a share of the screen's height, so text grows with the window.

| Token | Used for | At 720 lines | At 1080 lines |
|---|---|---|---|
| `{type.title}` | a dialog's or page's title | 18 px | 27 px |
| `{type.button}` | the words of a full button | 16 px | 23 px |
| `{type.label}` | everything on a dialog's page | 13 px | 20 px |
| `{type.menu-label}` | everything on a main-menu page | 16 px | 23 px |
| `{type.mine-count}` | a number over the battlefield, read at a glance | 22 px | 32 px |

The last one is a floating text, whose height is a share of the whole picture: 0.03 of 720 lines are 22 pixels. The
others are FDF units, in which the picture is 0.6 high: 0.015 are 18 pixels.

A page has one size below its title. Importance is said with place and color, not with a third size.

Our text stands a little larger than 1.29.2's on purpose, for readability. So a line that fits in retail may wrap here,
and a page needs more room than retail's file gives it. Measure at 1280x720, the smallest window most people use.

## Launcher

Noto Sans for reading, the game's font for the logo's fallback, Play, headings and pills. On its 720-line page body
text is 16 pixels, small text 15 and labels 14 in capitals. It grows with the window and never gets smaller than 16
pixels at 720 lines.

## World Editor

Pixels at the desktop's scale: `{type.editor-body}` for text, `{type.editor-title}` for a panel's title,
`{type.editor-small}` for badges and key hints.

## Website

Cinzel for headlines, Inter for text, JetBrains Mono for code, 16 pixels at a line height of 1.6.

## Do

- Read the size from the frame you copy. Its template has it.
- Let a long label wrap. The row stays where it is ([layout](layout.md#steps)).

## Don't

- Don't shrink text to make it fit. Shorten the words, or give the group a page of its own.
- Don't set text in capitals in the game. Retail doesn't, and it costs a third more room.

## Related

- [Font fallback](../../font-fallback.md): letters the game's font lacks
- [Text line breaking](../../text-line-breaking.md)
- [Accessibility](../guidelines/accessibility.md)
