---
type: Pattern
title: Menu screens
description: A new screen or dialog, from retail's own if it has one, and from copies of its parts if it has none.
tags: [navigation, menu, game, window]
applies_to: [game, menu]
symbols:
  games/warcraft-3/menu/menu_screen.h: [uiScreen_t]
  games/warcraft-3/common/stb_fdf.h: [UI_CloneFrameTree, UI_TakePlace]
  games/warcraft-3/game/hud/hud_menu.c: [MenuPlace]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Menu screens

## First, look for retail's

Warcraft III 1.29.2 has about eighty layout files. Look through them first (`oww data ls UI/FrameDef/Glue` for the
menus, `UI/FrameDef/UI` for the game), then start 1.29.2 and look at the screen itself (`oww retail`). If it has the
screen, bind its file and give every frame its text and its action. The look is done then.

## If retail has none

| You need | Make it from |
|---|---|
| a few more settings | a line or a group on an [Options page](options-pages.md) |
| something that belongs to one thing on a screen | a [button](../components/button.md) in its row, and a page behind it |
| a page of a new kind | a copy of the page that is most like it, its rows moved with `UI_TakePlace` |
| a whole screen | the frames of the nearest screen: its panel, title, list and buttons |

The map browser is made of the Local Area Network screen, the hotkey editor of the Options screen's own rows. Nobody
has to learn how they work.

## Every screen has

- A **title** that says where the player is, in the words of the button that led there.
- **One way back**, at the place where the other screens have it, and on Escape.
- One button that goes on. It is the right one or the first one, as in retail, and it is grey until it can work.
- Something to read when a **list is empty**: what will be there, or what to do about it.
- A line with the reason when something **went wrong**, in the player's words, and the way to try again.

## Moving between screens

Panels slide in and out as retail's do (`Birth`, `Stand`, `Death`), and clicks wait until they stand. A page change
within a screen is quick and does not move what stays. Nothing else is animated.

## Do

- Open the screen in both editions, at 1280x720 and 1024x768, in English and in German.
- Come back to it after a game. Frames are made anew then, and what the player had chosen has to be there again.

## Don't

- Don't draw a panel, a border or a button in C, and don't ship a layout file of our own.
- Don't stack dialogs. A question over a page is the most there may be.
- Don't build a screen for one setting or one question.

## Related

- [Writing layouts](../../ui-authoring.md): binding retail's files, frame by frame
- [UI system](../../architecture/ui-system.md) and
  [UI flow](../../games/warcraft-3/architecture/ui-flow.md#menu-navigation-flow)
- [Dialog](../components/dialog.md) and [keyboard and hotkeys](../behaviors/keyboard-and-hotkeys.md)
