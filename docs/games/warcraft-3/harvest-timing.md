# Harvest timing

How long a worker's chop and trip take, measured in 1.29.2 (December 2026). The harvest flow itself is in
[economy and unit presentation](economy-and-unit-presentation.md#gathering-contract).

## Chopping a tree

One chop cycle follows the worker's Harvest ability and its own swing, not the attack animation's length:

1. The swing starts. The tree loses the ability's `DataA` life, and the worker gains that much lumber, at the
   worker's `dmgpt1` (UnitWeapons.slk).
2. The backswing (`backSw1`) plays out. A worker that now carries its capacity (`DataB`, plus Lumber Harvesting
   research) leaves for the drop-off.
3. Otherwise the next swing starts `Dur` after this one began. If the swing is longer than `Dur`, it starts at once.

| Worker | Ability | `dmgpt1` | `backSw1` | `Dur` | 1.29.2 chop period | Open Work Work |
|---|---|---|---|---|---|---|
| Peasant, Peon | Ahar, 1 a chop, 10 a trip | 0.433 (Peasant) | 0.567 | 1.1 | 1.10 s | 1.1 s |
| Ghoul | Ahrl, 2 a chop, 20 a trip | 0.39 | 0.44 | 1.35 | 1.35 s | 1.4 s (100 ms ticks) |

Open Work Work counts the waits in server ticks of 100 ms, so a Ghoul's 1.35 s takes 14 ticks.

The code is `ai_swing`, `ai_backswing` and `harvest_cooldown` in `games/warcraft-3/game/skills/s_harvest_lumber.c`.
`ai_swing` swaps the move to the backswing without `unit_setmove`, so the attack animation is not picked again in
mid-swing. The test is `games/warcraft-3/game/tests/t_lumber_chop_period.c`. Before
[#1673](https://github.com/saschb2b/open-work-work/issues/1673), the cooldown waited all of `Dur` after the attack
animation ended. A Peasant then chopped every 2.0 s and took a 22.8 s trip, against 1.29.2's 13.9 s.

### Measured

A local probe scene on the walkback map logged each change of tree life, `IsUnitHidden`, `GetUnitCurrentOrder` and
the player's resources every 0.05 s. It used one Peasant on a tree 640 from a Town Hall, and one Ghoul on a tree 640
from a Necropolis:

| Worker | First chop after arrival | Chop period | Leaves after its last chop |
|---|---|---|---|
| Peasant, 1.29.2 | about 0.45 s | 1.09 to 1.10 s | 0.60 s |
| Ghoul, 1.29.2 | about 0.43 s | 1.34 to 1.35 s | 0.45 s |
| Peasant, Open Work Work | 0.5 s | 1.1 s | 0.6 s |
| Ghoul, Open Work Work | 0.4 s | 1.4 s | 0.5 s |

The Peasant's lumber trip took about 14.0 s in 1.29.2 and 14.7 s here. Part of the rest is where the worker stops
at the tree: 128 from the tree's centre in 1.29.2, 99 here. During the return walk, 1.29.2 reports the
`returnresources` order (852017) and Open Work Work reports `harvest`
([#1721](https://github.com/saschb2b/open-work-work/issues/1721)).

## Mining gold

A Peasant's gold trip takes 4.9 to 5.0 s in 1.29.2 and 4.0 s here
([#1674](https://github.com/saschb2b/open-work-work/issues/1674)). Both stay 1.0 s inside the mine. In 1.29.2 a
harvesting Peasant walks its first trip at 190. From its first deposit on, it walks every leg at another speed, and
that speed depends on the site:

| Mine from the Town Hall | Leg | First trip | Later trips |
|---|---|---|---|
| (0, 1024) | 610 | 190 | 227.9 (1.2 times) |
| (768, -64) | 358 | 190 | 194.7, rising to 195.6 |
| (640, 320) | 337 | 190 | 189 |
| (512, 576) | 245, at 45 degrees | 190 | 139.1, falling to 133.3 |

A plain move order along the same 45-degree leg, with the hall and mine there or not, walks at 190. So does any
unit's move on open ground, at any heading. The rule is not known yet.
