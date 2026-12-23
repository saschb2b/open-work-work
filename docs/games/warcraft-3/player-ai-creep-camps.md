# Which Creep Camp A Computer Goes For

A computer's script asks `GetCreepCamp(min, max, flyers_ok)` for a camp to train on: `common.ai` for a minor one with 0
to 9, for a major one with 10 to 100, and the race scripts with bounds that grow with their army. The answer is one
creep, and the army is sent at it.

Open Work Work put creeps up to 600 from each other into one camp and answered with the camp nearest to the main hall as
the crow flies until [#2139](https://github.com/saschb2b/open-work-work/issues/2139). On Twisted Meadows and Lost Temple
nobody can walk to that one. The army of every computer, Blizzard's scripts included, stood before it for good.

## Measured in 1.29.2

`ai-creep-camps.j` with its `.ai` in `tools/parity/probes/`, 31 scenes on Plunder Isle, the command in its header. The
computer has a Town Hall at its start. A Gnoll is of level 1, a Gnoll Brute of 3, an Ogre Lord of 7. All 53 rows agree:

| The creeps | Asked for | Answer | Scene |
|---|---|---|---|
| a Gnoll, before `CreateCaptains` | 0 to 9 | nobody | 1 |
| the same after it | 0 to 9, 2 to 9 | the Gnoll | 2 |
| a Gnoll, and a Brute farther off | 3 to 9 | the Brute | 3, 4 |
| | 0 to 9, 4 to 9 | the Gnoll | 3, 4 |
| two Gnolls, one nearer as the crow flies, one on foot | 0 to 9 | the one nearer on foot | 5, 6 |
| a Gnoll behind trees where nobody can walk to it | 0 to 9 | nobody, or another one farther off | 7 to 9 |
| an Ogre Lord, and a Gnoll 2000 behind it | 0 to 5 | the Gnoll | 10 |
| an Ogre Lord, and a Gnoll across the map | 0 to 5 | nobody. Without the Ogre Lord the Gnoll | 11, 12 |
| a Harpy Scout, and a Gnoll 2000 behind it | 0 to 9 without flyers | the Gnoll | 13 |
| a Harpy Scout, and a Gnoll across the map | 0 to 9 without flyers | nobody | 14 |
| a Harpy Windwitch of level 3 | 0 to 5 with flyers | nobody | 15 |
| | 0 to 6, 6 to 6 with flyers | the Windwitch | 15 |
| two Gnolls of one camp, the first made the farther one | 2 to 2 | the first | 16 |
| the first dead | 0 to 9 | the second | 16 |
| a third made where the first was | 4 to 9 | the third | 16 |
| the first of two dead, a third made 700 from the second | 0 to 1 | nobody: the two are one camp of level 2 | 17 |
| two Gnolls, the captain's home near the one across the map | 0 to 9 | that one | 18 |
| nearer than another Gnoll one with Permanent Invisibility | 0 to 9 | the other | 19 |
| nearer than another Gnoll one hidden with `ShowUnit` or an invulnerable one | 0 to 9 | that one | 20, 21 |
| nearer than a Gnoll a Gnoll Hut of the creeps | 0 to 9 | the Hut | 22 |
| nearer than a Gnoll a Footman given to the creeps | 0 to 9 | the Footman | 24 |
| nearer than a Gnoll one given to a player | 0 to 9 | the first Gnoll | 25 |
| 12 Gnolls at one place | 0 to 11 | nobody | 23 |
| 13 and 14 | 0 to 11 | the thirteenth | 26, 27 |
| nearer than a Gnoll a Healing Ward of the creeps, or a Gnoll given to them as a summoned unit | 0 to 9 | the first Gnoll | 28, 29 |
| a Gnoll Hut, then a Gnoll 700 from it on either side | 2 to 2 | the Hut: the three are one camp | 30 |
| the Hut destroyed | 2 to 2 | the first Gnoll | 30 |
| a Dark Troll High Priest of level 4 who summoned a Water Elemental of level 4 | 0 to 4 | nobody: the two are one camp | 31 |

`ai-creep-camps-map.j` asks on Twisted Meadows with the map's own creeps, for a minor camp, a major one and any, with
the captain at home and at the farthest start. Then it takes the three nearest creeps away and asks again, 40 times. All
240 rows agree. 183 did not before, and 21 with these rules but the old search for the way, which went through gaps too
narrow for 1.29.2.

## The rules

Read in the code of 1.29.2's `Warcraft III.exe` (image base 0x400000), which the rows bear out:

| Rule | Where |
|---|---|
| Without captains no camp. Else the way from the attack captain to each camp counts, on foot | 0xab4af0, 0xac5b80 |
| It leads to the living creep in the camp's first place, and that creep is the answer | 0xac59f0 |
| A camp is as strong as its creeps' levels together. A flyer's counts twice, unless a net holds it on the ground | 0xac5d50 |
| Of the camps with `min` to `max` the nearest. With none such the nearest weaker one | 0xac5ca1, 0xac5c85 |
| A camp stronger than `max`, or with a flyer when none is wanted, sets a limit: every camp more than 200 cells of 32 units farther than it is out | 0xac5cc6, 0xac6070 |
| A camp is passed over when the player can see none of its creeps for invisibility | 0xac6170 |

The camps are gone through in the order they were made, and the first of equals wins. The way is searched for as for [an
enemy's base](player-ai-enemy-targets.md#the-way-on-foot), with 5000 steps for the first camp and 100 more than the last
way took for the next.

Which creeps make a camp is [the same as for their help in a fight](neutral-creep-guard.md#which-creeps-make-a-camp).

## In the engine

- `ai/g_bot_creep_camp.c`: `G_BotGetCreepCamp`.
- `G_CreepCampJoin` and `G_CreepInCamp` in `units/creep_camp.c`: who is in which camp and in which place.
  `edict_t.camp_slot` is the place, [saved](save-load.md) with the unit.

Tests: `games/warcraft-3/game/tests/t_bot_creep_camp.c` (`wc3_bot_creep_camp.*`) and `wc3_creep_camp.*`.
