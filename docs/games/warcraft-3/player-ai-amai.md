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
side A is AMAI in the games with an even seed only. Mend one function of AMAI's `common.ai` first, or
[the stock script's Heroes learn nothing](#hero-skills).

## What it needs

| What AMAI does | 1.29.2 | Ours |
|---|---|---|
| Waits in functions that an expression calls: `set x = f()`, `return f()`, `if a and f()` | Goes on after the wait | [The same](jass-timers.md#a-sleep-inside-an-expression) since [#3393](https://github.com/saschb2b/open-work-work/issues/3393). Its build, training and expansion jobs ended at the first such wait before |
| Makes texts in the computer's script with `I2S`, `SubString`, `GetObjectName` and others | [Another text or none](player-ai.md#vm-and-lifecycle-contract), unless the map's script had made the same one before it started the computer's | Right in every script |
| Takes units away from the engine with `RemoveGuardPosition` to look for ways, buy, heal and harass | Leaves them alone | [The same](player-ai-released-units.md) |
| Ends a retreat when `CaptainIsHome` is true | True within reach of home, also for an empty group | [The same](player-ai-captain-walk.md) |
| Names its Heroes' skills through `SetHeroLevels` | Heroes learn them, with [AMAI's workaround](#hero-skills) and without | The same |
| Asks `GetEnemyExpansion` for a target | Never finds a Human or an Orc expansion | [Finds them](player-ai-enemy-targets.md#where-1292-goes-wrong) |

AMAI's notes advise against 1.29 to 1.31, among other things because Heroes learn no skills there and it cannot chat.
The missing chat fits the fault with the texts.

## Hero skills

AMAI's notes say that Heroes learn no skills in 1.29 to 1.32.8, because `SetHeroLevels` is broken there. Its scripts
work around that where `JASS_MAX_ARRAY_SIZE` is above 8192, as in 1.29.2 and here (`skillfix` in `common.ai`): the
callback also calls `SelectHeroSkill` itself.

1.29.2 needs no such help. A computer's [24 melee Heroes](player-ai.md#phase-7-melee-and-advanced-tactics) learn what
the callback answers, there and here. A Human computer's first Hero, raised one level at a time from 1 to 10
(`ai-stock-heroes.j`), does so under every set of scripts but one:

| Scripts | Skills learned by level 10, in both engines |
|---|---|
| 1.29.2's own | 10 |
| AMAI as it is | 10 |
| AMAI with `skillfix` off | 10 |
| 1.29.2's `human.ai` on AMAI's `common.ai`, as in `vsai/human2.ai` | 0 |
| The same with `skillfix` off, or with `hero_unit[fixnum]` | 10 |

The 0 is a fault in AMAI's `SkillArrays`, the callback for the stock scripts. With `skillfix` on it answers 0 and calls
`SelectHeroSkill` for `hero_unit[1]` to `[3]`, which only AMAI's own scripts fill. It puts the Hero it means under its
rawcode, [past the end of the array](custom-map-script-contracts.md), where nothing is kept. So the stock computer that
plays against AMAI has Heroes without skills. `hero_unit[fixnum]` in all those places mends it. The function works that
number out already and does not use it.

The workaround has a price when a Hero gains several levels at once. Each question then learns its skill twice, and the
list gets out of step: AMAI's second Hero, raised from 5 to 10, had 3 points left in 1.29.2.

To see the 0, let the probe's computer play these scripts. AMAI asks the player for a language first, and a
single-player game stands still meanwhile, so give it a copy of `Blizzard.j` with `string language = "English"`:

```bash
tools/oww.py parity ai-stock-heroes --ensure --import "Scripts/Blizzard.j=build/amai/English.j" \
  --import "Scripts/common.ai=$A/common.ai" --import "Scripts/human.ai=$A/vsai/human2.ai"
```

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
| 2026-12-23, the stock script's Heroes [without skills](#hero-skills) | 1: seed 2 (38:22) | 1: seed 7 (29:30) | 6, the stock script ahead by score in five |
| 2026-12-24, the same after changes to [routes](route-fields.md), [the home army](player-ai-home-army.md) and [gathering](player-ai-gathering.md) | 3: seeds 1 (32:42), 3 (19:33) and 8 (19:44) | 2: seeds 5 (37:40) and 7 (38:30) | 3, the stock script ahead in two |
| 2026-12-25, its Heroes with their skills | 1: seed 5 (24:46) | 4: seeds 1 (39:15), 3 (34:06), 6 (37:59) and 7 (28:14) | 3, AMAI ahead in all |

Only the last one is a fair match. Averaged over the games still on at that minute:

| Minute | Games | Food, AMAI and stock | Gold mined | Gold in hand | Score |
|---|---|---|---|---|---|
| 5 | 8 | 40, 34 | 4935, 5428 | 853, 2090 | 16197, 15129 |
| 10 | 8 | 69, 51 | 9737, 10978 | 328, 3546 | 38381, 36963 |
| 20 | 8 | 82, 56 | 19899, 21016 | 1077, 6736 | 81622, 71920 |
| 30 | 6 | 72, 70 | 25891, 25872 | 329, 3334 | 118690, 102766 |
| 40 | 3 | 63, 64 | 30886, 26910 | 125, 1067 | 150961, 122503 |

So AMAI turns its gold into an army a third larger than the stock script's by minute 10 and still loses more games than
it wins. All four of the stock script's wins came after minute 28, when AMAI's gold was gone and its army shrank. A
computer that is to beat Insane has to win with the lead it has around minute 10, or keep digging.

## Left open

- AMAI has only played Undead against Night Elf here, and only on Echo Isles.
- The same games in 1.29.2 have not been measured. Its scripts run there with the wrong texts described above.
