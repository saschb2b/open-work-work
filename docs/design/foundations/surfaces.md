---
type: Guideline
title: Surfaces
description: The five places a player meets, and what decides the look of each.
tags: [game, menu, launcher, editor, website]
applies_to: [game, menu, launcher, editor, website]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Surfaces

Find out first which surface you are on. It decides where the look comes from, and how much of it is yours to decide.

| Surface | What it is | The look comes from | Drawn by |
|---|---|---|---|
| Game | the HUD, dialogs and marks on the battlefield | retail 1.29.2's frames, textures and race skins | the game module writes it, the client draws it |
| Main menu | the screens before and between games | retail's glue screens and the edition's 3D scene | `games/warcraft-3/menu/` |
| Launcher | the window a player starts from | this project, dark glass with the edition's accent | `client/cl_launcher*.c` |
| World Editor | the map editor | this project, Obsidian Dark or Studio Light, with World Editor's words and icons | `editor/`, `games/warcraft-3/editor/` |
| Website | product pages and this design system | this project, charcoal with an ice blue or amber accent | `web/` |

## Game and main menu

Warcraft III is the design system here, and 1.29.2 is its reference. Ours begins where retail has no answer.

- Take the frame, the place, the color and the word from retail's data. The [UI rules](../../ui-authoring.md) say how:
  bind the original layout files, copy a frame where another of its kind is needed, read distances from the file.
- What retail has keeps retail's look and place, also when you would do it differently.
- What is ours must look as if it had always been there. A player should not be able to tell which row of a page
  is new.
- Both editions, all four races and every language use the same code. Try Reign of Chaos and German before you call it
  done.

## Launcher

A modern game launcher, after Blizzard's own app (the owner's model). Its palette and sizes are in
[color](color.md) and [type](type.md), everything else under
[how it looks](../../first-run-setup.md#how-it-looks). It borrows the game's art, font and sounds from the player's own
installation and has to look right without them.

## World Editor

World Editor's data, words, icons and shortcuts, in a modern layout. Mappers know the words, so keep them. The themes
are tokens in `editor/edp_theme.h`: a panel never names a color of its own.
See [the platform](../../editor/platform.md) and [the World Editor pages](../../editor.md#pages).

## Website

Product pages in the launcher's colors, documentation in MkDocs' theme. The rules are under
[product page colors](../../website.md#product-page-colors).

## Related

- [Choosing a control](../guidelines/choosing-a-control.md): the same rule on every surface
- [Additions are opt-out](../guidelines/additions-are-opt-out.md): what we may add to retail's game at all
