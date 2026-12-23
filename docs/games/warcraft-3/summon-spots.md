# Where a summoned unit stands

The unit an ability or an item makes stands at a spot its `AbilityData.slk` row gives, and leaves it only when something
is in the way. Measured in 1.29.2 for #3110 with `tools/parity/probes/summon-spots.j`. Before that Open Work Work
searched rings sized by the unit's selection circle. Trees near the unit pushed a Wand of Illusion's illusion up to 700 away.

## The rule (1.29.2)

| Summon | Spot | Facing | Code |
|---|---|---|---|
| No target: Feral Spirit, Water Elemental, Summon Bear, Quilbeast and Hawk, Scout, Phoenix, Spirit of Vengeance, the figurines, Book of the Dead, Mechanical Critter | The row's `Area` (200 in stock data) ahead of the caster | The caster's | `S_SummonAbilityAhead` |
| Wand of Illusion (`AIil`) | Beside the point `Area` ahead of its **target** (below) | The target's | `illusion_step_aside` |
| Storm, Earth, And Fire | `Area` (128) from the hero: the first of DataA 90° to the left, each next one 120° clockwise | The hero's | `brewmaster_split_start` |
| Split Lava Spawn | `Area` ahead of its parent | The parent's | `lava_spawn_split_think` |
| Dark Portal, Inferno (`ANin`, `AUin`) | The point of the cast | The caster's | `dark_portal_spawn`, `inferno_impact` |
| Serpent Ward, Force of Nature, Pocket Factory | The point of the cast | 270° | `S_SummonAbilityAt` |

- **A taken spot.** The unit goes through the [free-spot search of `CreateUnit`](unit-placement-cells.md)
  (`S_PlaceSummon`): 32-unit rings round the point, each from its south-west corner. Units, buildings and trees block.
  Several units of one cast follow each other through the same search, so two Spirit Wolves stand side by side.
- **The illusion never takes the point.** It starts with the second ring, or the third for a unit four pathing cells
  wide, and passes over ring corners, so a Footman's illusion stands 176 ahead and 48 to the side on open ground.
  `G_FindUnitSpotBeside` walks it.
- **Force of Nature** fells every tree in its `Area` first, also more than the DataA Treants it makes: rank 1 felled
  four trees for two Treants. The Treants then stand at the point, not where the trees were.
- **The caster's surroundings do not matter**, only those of the point. A hero between two Farms or inside a wood
  still gets its wolves ahead.

## Units a death leaves

`Assp`, `Aspd`, `Aspy`, `Aspt` and `Asod` (Spawn Spiderling, Spider, Hydra, Hydra Hatchling, Skeleton) make DataA units of
the type DataB when their carrier dies ([#3155](https://github.com/saschb2b/open-work-work/issues/3155),
`tools/parity/probes/death-spawns.j`). Ours took them for spells that read `UnitID`, which these rows leave out, so a
Nerubian or Hydra died and left nothing.

- They come inside the kill, on the carrier's side and turned as it was. Each has its summon event at once.
- They stand beside the body, by the free-spot search round its place with the body still in the way.
- They are ordinary units: not summoned, without a timed life, with full life and no order.
- `KillUnit` and any damage do it, `RemoveUnit` does not.

`spawn_at_death` (`skills/s_summon.c`) answers `A_DEATH`. Still different: a carrier that was given a second such ability
gets the added one's units first in 1.29.2, last here. Tests: `wc3_death_spawns.*`.

## Pitfalls

- 1.29.2 reports 199.8 where 200 is meant: positions are cut to a quarter of a unit. Open Work Work keeps 200.
- `Area` is the distance, not a radius, for every summon in the first three rows. Campaign copies and custom maps set it per
  rank.
- A turn may stop 2° short, so an Infernal faces 88° for a caster ordered to look north.

## Open

- Illusions cast one after the other on the same unit fill the spots in another order than ours (`TODO` in
  `G_FindUnitSpotBeside`).

Tests: `games/warcraft-3/game/tests/t_summon_places.c`. Related: [illusions](illusions.md),
[where a trained or sold unit leaves](unit-exit-spot.md).
