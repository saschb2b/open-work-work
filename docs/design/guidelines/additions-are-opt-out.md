---
type: Guideline
title: Additions are opt-out
description: What we add to 1.29.2 for comfort is on from the start, and one switch turns it off.
tags: [settings, game, multiplayer]
applies_to: [game, menu]
symbols:
  games/warcraft-3/common/options_controls.h: [OPTC_GAME_TIMER, OPTC_MINE_WORKERS, OPTC_DENY_INDICATOR, OPTC_SHARE_PLANS, OPTC_HOST_TRANSFER]
sources:
  - resource: docs/project-decisions.md
    title: Owner decision of 2026-12-22
generated: { by: claude-code/claude-opus-5-6, at: "2026-12-22" }
---

# Additions are opt-out

## Rule

A feature that only adds to what 1.29.2 shows is on for everybody and has one switch in Options. The player who does not
want it turns it off, and it stays off. A feature whose results a menu screen lists has its switch on that screen, under
the list, where a player who wonders about a row finds it.

The [owner decided](../../project-decisions.md#beyond-retail) this on 2026-12-22: such features enrich the game so much
that nobody should have to find them first.

## What counts as one

| It | From the start | For example |
|---|---|---|
| adds something to see that retail doesn't show | on | worker count, game timer, "Denied", allies' plans |
| goes on where retail gives up | on | [a LAN game whose host is lost](../../architecture/host-migration.md) |
| does unseen what a player may forget to do | on | [a solo game saves itself](../../games/warcraft-3/automatic-saves.md) |
| changes what a key or a click does | off | Quick Cast, a drag box that leaves workers out |
| changes how the whole game looks | off | Modern HUD, Reforged Player Colors |
| costs frames | off | Enhanced Lighting, Anti-aliasing |
| is one more thing to choose for a game | not chosen | [Computer (Hard) and (Master)](../../games/warcraft-3/master-computer.md) |
| changes the rules, the numbers or the AI | never | 1.29.2 decides those |

A choice for a game stands in the list retail has for it, at the place where a reader looks for it, with its name and
nothing else marking it. Retail's rows keep their order and do what they did. The list of computers goes from the weakest
to the strongest, so Hard stands between Normal and Insane, and Master after Insane. A row of ours below Insane that
plays weaker than Insane would break the one thing the list says. Everybody in the lobby sees such a choice. A checkbox
"stronger computers" in Options, which the others in a game would never know of, would not do that.

If you are not sure which one it is, ask the owner before you build it.

## With other players

- One switch is enough. A player sees what the others show without anybody agreeing to it first. The first version of
  the allies' plans needed both sides, so one player turned it on and saw nothing.
- What tells others something about a player needs an opt-out of its own: "My cursor, orders and selections".
- Opting out is not announced to anybody.

## Do

- Let the default live in one place, the cvar. A new player and one who has played for a year get the same
  ([changed defaults](../../architecture/runtime.md#changed-defaults)).
- Make "off" complete. The game sends nothing for it and the picture is 1.29.2's again.

## Don't

- Don't announce a new feature with a pop-up in the game. The launcher's What's New is the place.
- Don't offer levels of it (few, some, all). Give each part its own switch if players want one without the other.

## Related

- [Adding a setting](../patterns/adding-a-setting.md)
- [Battlefield marks](../patterns/battlefield-marks.md)
