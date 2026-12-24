---
type: Pattern
title: Battlefield marks
description: Numbers, words, rings and pointers we draw over the game. Which form for which news, and how to keep them quiet.
tags: [battlefield, game, readability]
applies_to: [game]
symbols:
  games/warcraft-3/game/hud/hud_mine_workers.c: [MINE_LABEL_HEIGHT]
  games/warcraft-3/game/hud/hud_deny_text.c: [G_DenyEvent]
  games/warcraft-3/game/hud/hud_game_timer.c: [UI_HudBlocked, UI_UpkeepNoticeBottom]
  client/cl_peers.c: [CL_ReportPointer]
  client/tr_marks.h: [renderMark_t]
examples: [battlefield-marks.example.html]
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Battlefield marks

The battlefield is the player's. Everything on it moves, fights or can be clicked. A mark of ours takes attention from
that, so it has to tell something the player would otherwise look for.

## Which form

| It says | Form | For example |
|---|---|---|
| how many there are now | a white number over the thing, `{type.mine-count}` high | workers at a gold mine |
| that something has just happened | a word that rises and fades | "Denied" |
| what somebody is about to do | the thing itself, see-through, or a pointer with its icon | an ally's building, an ally's spell |
| what belongs together | a ring on the ground | what an ally has selected |
| a number of the whole game | small text at the clock, not on the battlefield | elapsed game time |

![The number over a gold mine in a game. The yellow +10 is retail's own word that rises and fades.](../../images/v0.11.0/lead-mine-workers.jpg)

## Rules

1. **Never tell what the player can't know.** The fog of war decides, on the server. A mark on something the viewer does
   not see is a cheat for everybody ([fog leaks](../../architecture/fog-leaks.md)).
2. **Shape before color.** A color says which player. What it is has to be seen in black and white: an ally's ring is
   broken, one's own is whole.
3. **Quiet.** Nothing blinks and nothing sounds. What rests fades by itself: an ally's pointer after four seconds, a
   word after one and a half.
4. **Under the HUD.** Buttons, menus and dialogs cover every mark.
5. **One thing at one place.** A mark gives way to what is retail's, such as a health bar or a hero's level. The game
   timer goes down a line while a new upkeep tier is named under the clock.
6. **It can be turned off,** with a setting on Interface, or on Multiplayer if it is about other players.

## Do

- Look at it in a full battle and on snow, grass and water. White with a dark shadow is read on all of them.
- Stop with the game. A paused game keeps its marks, players use the pause to point at things.
- Leave it out in cutscenes. They are a film.

## Don't

- Don't explain a mark with a second one, or with a message.
- Don't put a mark on every unit. Rings around what four allies have selected are the most this picture takes.

## Related

- [Ally plans](../../games/warcraft-3/ally-plans.md#design-decisions)
- [Gold mine workers](../../games/warcraft-3/economy-and-unit-presentation.md#gold-mine-workers),
  [Denied](../../games/warcraft-3/deny-indicator.md#how-it-looks) and the
  [game timer](../../games/warcraft-3/time-of-day.md#game-timer)
- [Color](../foundations/color.md): what a player's color may stand for
