# Where a trained or sold unit leaves its building

A unit that a building trains, a shop sells, an Altar revives or a Tavern awakens appears at a spot beside its
producer. `SP_FindUnitExitPosition` (`games/warcraft-3/game/core/g_spawn.c`) finds that spot for every caller: training
(`skills/s_train.c`), sales (`units/g_stock.c`), Awaken (`skills/s_awaken.c`), revival, and workers that leave a
building (`units/g_building.c`).

## The rule (1.29.2, measured for #1775)

- **Centre.** The centre of the 32-unit pathing cell south-west of the producer's origin, `(x - 16, y - 16)`. A
  building's origin is a cell corner.
- **Walk.** `G_WalkFreeSpotRings` in 32-unit steps out to 31 rings. This is the ring walk of `CreateUnit`'s free-spot
  search ([where CreateUnit puts a unit next to units](unit-placement-cells.md)): each ring starts from its
  south-west corner, goes east along the south row, north up the east column, west along the north row and south
  down the west column, and tests each spot after its step.
- **A spot fits when** all three of these hold:
  - it lies outside every cell of each building's pathing texture, the unbuildable border included (`pathtex`, all
    channels);
  - the ground is pathable for the unit's collision;
  - it is farther from every unit than their two collisions together. A spot that only touches a unit is taken.
- **The first spot that fits is used**, and the unit faces away from the producer's origin.

The texture rule sets the first ring. A 12x12 Barracks or Tavern lets units out on ring 6, 208 south of the origin.
A 16x16 Castle lets them out on ring 8, 272 south. The rule does not depend on the producer's facing.

| Measured (offsets from the producer's origin) | 1.29.2 | Before #1775 |
|---|---|---|
| Barracks, Footman 1 and 2 (collision 31) | -176,-208; -112,-208 | -192,-192; -128,-192 |
| Tavern, Hero 1, 2 and 3 (collision 32) | -176,-208; -80,-208; 16,-208 | -192,-192; -128,-192; -64,-192 |
| Castle, Peasant (collision 16) | -240,-272 | -256,-256 |

Probe: `tools/parity/probes/unit-exit-spot.j`. It needs `--import war3map.w3u=FILE`, the same as
`tavern-hire-view.j` (the stock opens at 0 s). Tests: `games/warcraft-3/game/tests/t_unit_exit_ring.c`.

## Pitfalls

- **A moving buyer confounds a sale's spot.** The probe's buyer Footman east of the Tavern walked onto the exit row
  between sales, and 1.29.2 put Hero 2 224 east instead of 96. Keep the buyer north of the shop and log its position
  at each sale.
- **Footmen have collision 31, not 16.** Read the collision from `UnitData.slk` before reasoning about spacing.

## What still differs

- In `tavern-hire-view.j`, 1.29.2 lets the Mercenary Camp's Troll out at (1680,-720), on the camp's north side. The
  camp is at (1792,-960), beside the Tavern. Ours uses (1776,-1200), on the south row. That cell is walkable and
  buildable in both games (`IsTerrainPathable`), and no unit stands within 700 of the camp. The site causes it, not
  the Tavern. `unit-exit-camp.j` gives the same miss with the Camp alone there, and matches retail with a Camp alone
  on open ground and with a Camp next to a Tavern. In the isolated sale the buyer stands at (1904,-784)
  in both games. Removing trees and occupying the two south slots with idle Trolls still separates the
  first sale (1872,-720 versus 1584,-784, #2191). Neither the later walk nor earlier sales are necessary
  for that difference. These observations do not establish a doodad exclusion rule.
- In the original four-sale replay on `adbb97e28`, Tavern sales a and d match. At b the Footman stands
  at (1415,-1188.5) in Open Work Work. Its collision of 31 blocks (1392,-1168) for the Naga's collision
  of 32. The first free spot is (1488,-1168). At d the Footman has moved to (1342.5,-1224.7) and the
  same search accepts (1392,-1168). Log exact positions when diagnosing these rows. The probe's
  `Tv_Round` adds 0.5 before truncating, so it prints -1168 as -1152 and -1200 as -1184.
- `CreateUnit` puts some buildings elsewhere than 1.29.2 (#2125), so a unit leaving such a building lands elsewhere
  too, even when its offset is right.
