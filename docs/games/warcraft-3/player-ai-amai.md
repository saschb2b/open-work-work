# AMAI, a computer the community wrote

[AMAI](https://github.com/SMUnlimited/AMAI) is a stronger computer that players put into their maps. Its scripts run on
the same natives as Blizzard's and use far more of them, so it shows gaps in our [player AI](player-ai.md) that the
stock scripts never reach. This page is about version 3.8.1. Nothing of it is in this repository or in the game.

## A game with it

AMAI replaces `Scripts\common.ai`, the four race scripts and `Scripts\Blizzard.j` inside a map. `oww match` does that
to its private copy ([computer against computer](match-runner.md)). Unpack the release under `build/`:

```bash
A=build/amai/Scripts/TFT
tools/oww.py match "Maps/FrozenThrone/(2)EchoIsles.w3x" undead elf --minutes 40 --games 6 \
  --import "Scripts/common.ai=$A/common.ai" --import "Scripts/undead.ai=$A/undead.ai" \
  --import "Scripts/elf.ai=$A/elf.ai" --import "Scripts/Blizzard.j=$A/Blizzard.j"
```

For AMAI against 1.29.2's scripts take `$A/vsai/Blizzard.j` in place of `$A/Blizzard.j` and add
`Scripts/undead2.ai=$A/vsai/undead2.ai` and `Scripts/elf2.ai=$A/vsai/elf2.ai`. Even teams then play AMAI and odd teams
the stock script, which in `oww match` is the first slot against the second. The sides swap slots with every seed, so
side A is AMAI in the games with an even seed only.

## What it needs

| What AMAI does | 1.29.2 | Ours |
|---|---|---|
| Waits in functions that an expression calls: `set x = f()`, `return f()`, `if a and f()` | Goes on after the wait | [The same](jass-timers.md#a-sleep-inside-an-expression) since [#3393](https://github.com/saschb2b/open-work-work/issues/3393). Its build, training and expansion jobs ended at the first such wait before |
| Makes texts in the computer's script with `I2S`, `SubString`, `GetObjectName` and others | [Another text or none](player-ai.md#vm-and-lifecycle-contract), unless the map's script had made the same one before it started the computer's | Right in every script |
| Takes units away from the engine with `RemoveGuardPosition` to look for ways, buy, heal and harass | Leaves them alone | [The same](player-ai-released-units.md) |
| Ends a retreat when `CaptainIsHome` is true | True within reach of home, also for an empty group | [The same](player-ai-captain-walk.md) |
| Names its Heroes' skills through `SetHeroLevels` | Heroes learn them | The same ([player AI](player-ai.md#phase-7-melee-and-advanced-tactics)) |
| Asks `GetEnemyExpansion` for a target | Never finds a Human or an Orc expansion | [Finds them](player-ai-enemy-targets.md#where-1292-goes-wrong) |

AMAI's notes advise against 1.29 to 1.31, among other things because Heroes learn no skills there and it cannot chat.
In 1.29.2 the Heroes of a stock script do learn theirs (`ai-hero-skills.j`, `ai-stock-heroes.j`). AMAI's own workaround
was not measured. The missing chat fits the fault with the texts.

## Its log

AMAI traces what it does (`trace_on` in its `common.ai`). A match log holds the lines as `WC3 AI[slot]: ...`, several in
a row without a line break. What the common ones mean, read in its script:

| Line | Meaning |
|---|---|
| `NO RESOURCES unit X`, `NO RESOURCES expand X` | The next thing on its build list has to wait for gold, lumber or food. Written on every pass, so it is the most common line of a healthy game too |
| `CANNOT BUILD unit X` | A requirement is missing: a building, a Tavern or camp it can reach, room at the shop |
| `Need to Creep Mine` | It is time to expand and creeps guard the mine it chose |
| `Expansion Not Found`, `No valid expansions`, `No mine available` | No mine is left that is free, has more gold than two halls cost and is not one where it just lost a hall |
| `No peon available for expansion` | `GetExpansionPeon` answered nobody |
| `Expansions not evaluated yet` | Its first pass over the mines, with hidden workers as path finders, still runs |
| `No unit to buy item so end job` | No Hero alive that has a free slot, is near enough to the shop and has nothing else to do |
| `I Want a Tavern Hero` | It draws a Hero from the Tavern. `No Tavern Available` or `Tavern not usable` follows when it cannot |

None of them points to a fault by itself. A fault shows in what stays away for minutes: no `Expansion Running`, no
`RACIAL ATTACK`, a count that only one line keeps adding to, or thousands of gold under a build list that does not move.

## Measured

Echo Isles, both sides with Insane's double income, 40 minutes. Echo Isles has four gold mines besides the two at the
start.

**AMAI against AMAI**, Undead against Night Elf, 2026-12-23. Before #3393, with seed 2, the Undead had 58 food in minute
13 and 39 in minute 25, with 17887 gold they never spent, and none of six earlier games had a winner. After it, seeds 1
to 6, one was won (seed 2 by the Undead, 30:37):

| Minute | Food, Undead and Night Elf | Gold mined | Buildings |
|---|---|---|---|
| 10 | 77, 66 | 9790, 9207 | 18, 18 |
| 20 | 98, 76 | 18988, 17118 | 24, 20 |
| 30 | 98, 74 | 27027, 20038 | 27, 18 |
| 40 | 70, 40 | 31061, 20038 | 23, 13 |

The Night Elf digs out two mines in every game and finds no other after minute 25, because the Undead hold or have
emptied the rest.

**AMAI against 1.29.2's Insane script**, seeds 1 to 8, four with AMAI as the Undead and four as the Night Elf:

| | AMAI won | Stock won | Undecided |
|---|---|---|---|
| 2026-12-23 | 1: seed 2 (38:22) | 1: seed 7 (29:30) | 6, the stock script ahead by score in five |
| 2026-12-24, after changes to [routes](route-fields.md), [the home army](player-ai-home-army.md) and [gathering](player-ai-gathering.md) | 3: seeds 1 (32:42), 3 (19:33) and 8 (19:44) | 2: seeds 5 (37:40) and 7 (38:30) | 3, the stock script ahead in two |

The later series, averaged over the games still on at that minute:

| Minute | Games | Food, AMAI and stock | Gold mined | Gold in hand | Score |
|---|---|---|---|---|---|
| 5 | 8 | 40, 33 | 4928, 5442 | 756, 2274 | 16814, 15127 |
| 10 | 8 | 70, 49 | 9568, 11443 | 240, 3820 | 39950, 37550 |
| 20 | 6 | 85, 52 | 19500, 23166 | 1117, 7494 | 84403, 72644 |
| 30 | 6 | 69, 58 | 24865, 31114 | 730, 7189 | 124256, 107370 |
| 40 | 3 | 33, 74 | 30137, 35281 | 47, 8841 | 136753, 151200 |

So AMAI turns its gold into an army two fifths larger than the stock script's by minute 10. Two of its three wins in the
later series came before minute 20. In a longer game it pays more upkeep, mines less and runs out first. A computer that
is to beat Insane has to win with the lead it has around minute 10, or keep digging.

## Left open

- AMAI has only played Undead against Night Elf here, and only on Echo Isles.
- The same games in 1.29.2 have not been measured. Its scripts run there with the wrong texts described above.
