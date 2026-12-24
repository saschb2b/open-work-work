# What A Computer Is Told Of Its Enemies

A computer's script asks the engine whom to attack. `common.ai`'s `SingleMeleeAttack` goes for `GetMegaTarget` first, an
enemy far weaker than itself, then for `GetEnemyExpansion` unless `IsTowered` says no, and with siege units for
`GetEnemyBase`, which `AnyPlayerAttack` looks for with `StartGetEnemyBase` and `WaitGetEnemyBase`. `GetExpansionFoe` is
who stands at the mine it wants next.

Open Work Work knew town halls alone until [#2139](https://github.com/saschb2b/open-work-work/issues/2139). With an
enemy's last hall gone `GetEnemyBase` was null, `AttackMoveKillA(null)` only sleeps, and the winner's army stood at home
for the rest of the game while the enemy's other buildings kept him in it.

## Measured in 1.29.2

`ai-enemy-targets.j` with its `.ai` in `tools/parity/probes/`, 44 scenes on Plunder Isle, the command in its header. The
computer has a Town Hall at its start, and its enemy what the row says.

### GetEnemyBase

| The enemy has | Answer | Scene |
|---|---|---|
| a Farm far off, a Barracks nearer, a Footman nearest | the Footman | 1 |
| a Footman 3066 away as the crow flies and 6600 on foot, another 5441 and 5200 | the second | 2 |
| a Footman behind trees, where nobody can walk to him | nobody, or the Farm far off | 3, 4 |
| nearer than its Farm a Shade, a Footman hidden with `ShowUnit` or an invulnerable one | the Farm | 5, 6, 9 |
| nearer than its Farm a Gryphon Rider, a paused Footman, a Healing Ward | that one | 7, 10, 11 |
| only its Farm, with a creep and a shop nearer | the Farm | 8 |
| a Footman near the computer's second Town Hall, a Barracks not as near to its first | the Footman | 12 |
| a Farm, and the computer has a Barracks but no hall | nobody | 13 |
| a Farm, and is the computer's ally | nobody | 14 |

### GetEnemyExpansion

The Gold Mines can be hit here, unlike the game's own, and hold 12500 gold where nothing else is said:

| The enemy has | Answer | Scene |
|---|---|---|
| a Town Hall at one mine | nobody | 21 |
| two, each at its mine | the one at the natural mine | 22 |
| the same, with 5000 gold left in one of the mines | the one at the other mine | 23, 24 |
| a Town Hall at one mine, a Farm or a Farm and a Guard Tower at another | the Town Hall | 25, 26 |
| two Town Halls, and another enemy with two that are nearer | the first enemy's (the other one's mines could not be hit) | 28 |
| two Town Halls, one of them 1100 from its mine | nobody | 29 |
| two Town Halls with the mines as the game makes them, invulnerable | nobody | 30 |
| two Haunted Gold Mines and nothing else | one of them | 31 |
| two Entangled Gold Mines, each with a Tree of Life | a Tree of Life | 32 |

### GetMegaTarget

Asked 11 s after the scene began. A Footman weighs 2, his level in `UnitBalance`:

| The computer has | The enemy has | Answer | Scene |
|---|---|---|---|
| 10 Footmen | a Town Hall and 3 Footmen | the hall | 33 |
| 10 Footmen | a Town Hall and 5 Footmen, or 3 and 2 Guard Towers | nobody | 34, 35 |
| 10 Footmen | 3 Farms | nobody | 36 |
| 9 Footmen, 20 Peasants or 4 Paladins | a Town Hall | nobody | 37 to 39 |
| 4 Paladins of level 2 | a Town Hall | the hall | 40 |
| 12 Footmen | a Town Hall and 8 Footmen; another enemy one and 2 | the second one's hall | 41 |
| 10 Footmen, and its ally 10 | a Town Hall and 15 Footmen; another enemy one and 2 | the second one's hall | 42 |
| 9 Footmen, and its ally 10 | the same | nobody | 43 |
| 10 Footmen, after `SetWatchMegaTargets(false)` | a Town Hall and 3 Footmen | nobody | 44 |

### IsTowered

Yes for a Farm with two Guard Towers behind it, 600 and 1100 away, and with one of them its owner's ally's (scenes 16 and
20). No with one, with the second 1300 away, with two Scout Towers and with two Footmen (15, 17 to 19).

## The rules

Read in the code of 1.29.2's `Warcraft III.exe` (image base 0x400000), which the rows above bear out:

| Native | Rule | Where |
|---|---|---|
| `StartGetEnemyBase` | lists every unit and building that can be hit, of the players it is not passive to, creeps left out | 0xac3ec0, 0xabaa60 |
| `WaitGetEnemyBase` | true until the list is through, one unit each 0.1 s, the newest first. Hidden, invisible and dead ones are skipped at once | 0xac2040 |
| `GetEnemyBase` | the unit with the shortest way on foot to any hall of the computer, among equals the oldest. Known while the search still runs | 0xab4bb0, 0xabe380 |
| `GetEnemyExpansion` | of each enemy with buildings within 1000 of two gold mines or more, the building at the richest one, a hall before others. Of several enemies the one with the shortest way to the attack captain. Mines and buildings that cannot be hit do not count | 0xabe460, 0xabe5c0, 0xabe3e0 |
| `GetMegaTarget` | looked for every 10 s from `CreateCaptains` on: when the computer weighs 20 or more, and with the players who help it more than all its enemies, the hall of the first enemy by slot who weighs less than half of the computer alone | 0xabdc80, 0xabde30, 0xabeb60 |
| `IsTowered` | two finished buildings with a weapon within 1200, the unit itself counted, of its owner and those who help him | 0xab5900, 0xab4400 |
| `GetExpansionFoe` | of the units that can be hit within 1500 of [the mine](player-ai-expansion.md#which-mine-it-takes), creeps too, the one with the shortest way on foot from it | 0xac77e0 |

What weighs: a unit its level in `UnitBalance`, a Hero 4 and half his level, a worker nothing. Of buildings only an
enemy's, Guard, Cannon, Watch and Spirit Tower and Ancient Protector 3, an Orc Burrow 1, Halls of the Dead and Black
Citadel 4.

### The way on foot

A way is searched for from the computer's end, its hall or its captain, to the unit (0x7fd610), over squares of 64 to
512 units as for [a building site](ai-build-site.md#the-rule). It takes up to 5000 steps for the first and 100 more than
the last way took for the next hall of the same unit (0x8a2270, 0xac22d4).

It wants the room of a mover two cells of 64 wide. What lies under either end does not bar it: the ground of a building,
or the path cells a unit's collision takes, with their far edge, are open for the search (0x8b7b30, 0x8bc900). A flyer
in the midst of trees is still out of reach, because the trees beside it stand. `ai-ways.j`, with a pair of a Gnoll and
a Footman near and another one 5200 off, asks `GetCreepCamp` and `GetEnemyBase`, and all 12 rows agree:

| Round the near pair | Answer | Scene |
|---|---|---|
| nothing | the near pair | 1 |
| a ring of path blockers | the far pair | 2 |
| a ring with a gap of 64 units | the far pair | 3 |
| a ring with a gap of 128 units | the near pair | 4 |
| nothing, but a blocker on its very spot | the near pair | 5 |
| a ring, and a blocker on the captain's spot | the far pair | 6 |

Open Work Work searched from the unit's end and let the way through any gap until #2139. On Twisted Meadows a [camp
behind trees](player-ai-creep-camps.md#measured-in-1292) passed for the nearest one.

## Where 1.29.2 goes wrong

- **`GetEnemyExpansion` never finds a Human or an Orc expansion.** The game makes every Gold Mine invulnerable, and the
  native counts only mines that can be hit, so it knows Haunted and Entangled ones alone (scene 30 against 22 and 31).
  "Deny player an expansion" in `SingleMeleeAttack` is dead against half of the races. Ours counts Gold Mines as well.
- **`GetEnemyBase` answers with any unit that happens to be nearest.** The code means to take other units only while no
  hall has been found, but looks at the computer's own hall there in place of the enemy's (0xac22de, 0xac22f3). So an
  army can go for a scout on its way. Ours answers the same, because Blizzard's scripts were played with it.
- With two empty mines that can be hit and no hall `GetEnemyExpansion` reads through a null pointer (0xabe5c0, read and not
  tried). Ours answers nobody.

## In the engine

- `ai/g_bot_enemy.c`: the natives, `G_BotEnemyTick` once a frame before the script runs.
- `G_BotWalk` in `ai/g_bot_route.c`: the way, on a grid of the whole map that every computer shares. It reads the static path
  cells tile by tile as a search gets there, and again once a building or a tree has come or gone.
- `botEnemies_t` in `ai/bot_state.h`: the list, the nearest so far and the mega target. A running search is
  [saved](save-load.md) and goes on after the load.

Tests: `games/warcraft-3/game/tests/t_bot_enemy.c` (`wc3_bot_enemy.*`), and `t_bot_expansion.c` for `GetExpansionFoe`.

## Left open

In scene 27 the enemy has three Town Halls with 12500, 8000 and 10000 gold at their mines. 1.29.2 answered nobody there
and ours the first hall. Asked 45 more times about the same three halls and nothing else, 1.29.2 answered the first hall
every time. What sets the one scene apart is not known.

1.29.2's search also goes through an open Way Gate: the cell with the gate is one step of length 2 from its partner's
(read, not tried). Ours does not, so on a map with Way Gates it can take a place for farther off than 1.29.2 does.
