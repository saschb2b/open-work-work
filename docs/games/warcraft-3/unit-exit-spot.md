# Where a trained or sold unit leaves its building

A unit that a building trains, a shop sells, an Altar revives or a Tavern awakens appears at a spot beside its
producer. `SP_FindUnitExitPosition` (`games/warcraft-3/game/core/g_spawn.c`) finds that spot for every caller: training
(`skills/s_train.c`), sales (`units/g_stock.c`), Awaken (`skills/s_awaken.c`), revival, and workers that leave a
building (`units/g_building.c`).

## The rule (1.29.2, measured for #1775)

- **Centre.** The centre of the 32-unit cell containing the producer's origin. A building on a cell corner
  uses the cell to its north-east, `(x + 16, y + 16)`.
- **Walk.** `G_WalkRingsFrom` in 32-unit steps out to 31 rings. Start one ring beyond half the shorter
  texture dimension in cells. This is the ring walk of `CreateUnit`'s free-spot
  search ([where CreateUnit puts a unit next to units](unit-placement-cells.md)): each ring starts from its
  south-west corner, goes east along the south row, north up the east column, west along the north row and south
  down the west column, and tests each spot after its step.
- **A spot fits when** all three of these hold:
  - it lies outside every cell of each building's pathing texture, the unbuildable border included (`pathtex`, all
    channels);
  - the ground is pathable for the unit's collision;
  - its [square of pathing cells](pathing-footprint.md) is clear of other blocking walkers' squares.
- **The first spot that fits is used**, and the unit faces away from the producer's origin.

The texture rule sets the first ring. A 12x12 Barracks or Tavern lets units out on ring 7, 208 south of the origin.
A 16x16 Castle lets them out on ring 9, 272 south. The rule does not depend on the producer's facing.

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
- **Overlapping circles can leave a free cell.** On open ground in `unit-exit-camp.j`, add a second Farm for
  food and pause a Footman at (2340,-2180) beside k2 and another at (3047,-2148) beside k3. The first is
  20 east and 52 south of the first exit. Its two rows end just below the Troll's three rows. Retail keeps
  (2320,-2128) there, where the old circle check skipped to (2384,-2128). At k3 the Footman is 23 east and
  20 south and holds cells in the Troll's row. Both games skip three spots to (3120,-2128).
  See `t_exit_occupied.c`.
- **Block the south row to distinguish the ring centres.** Ring 6 around the south-west cell starts
  at the same (-176,-208) as ring 7 around the north-east cell. Paused Trolls at offsets
  (-144,-208), (-48,-208), (48,-208) and (144,-208) force the sale to (+240,-208). Blocking the east
  side too gives (+240,+240). Only the larger ring reaches those corners. See `t_exit_sides.c`.
- **Read the SELL callback before the unit walks.** At Lost Temple's (1792,-960), `unit-exit-camp.j`
  and sale c in `tavern-hire-view.j` both give (1680,-720) with the trees present. Remove the trees
  and hold (1776,-1168) and (1872,-1168) with idle Trolls and the exit becomes (1872,-720).
  The earlier 288-cell `CreateUnit` comparison agreed on every fit. The search order explains #2191.
  Later movement can change the result of sampling the same unit three seconds after the sale.

## Moving buyers

- In the four-sale replay on `8e3a58bfe`, the buyer at (1366.65,-1212.67) blocks (1392,-1168)
  for sales b and d. Both use (1424,-1168). Retail accepts (1392,-1168) with the buyer at
  (1411.659,-1219.516) at b, one cell farther south. The probe's `Tv_Round` adds 0.5 before
  truncating, so it prints -1168 as -1152 and -720 as -704.
  Pause the invulnerable buyer and the sold units, then put the buyer at the first point before b
  and the second before d. Both engines give x=1424 at b and x=1392 at d. Use the original replay
  for c. With the paused buyer at the first point, retail refuses the Camp order and ours accepts it.
- The Footman chases the Berserker at (1196,-1247). Its old route ran from (1584,-1104) to
  (1328,-1232), cutting across the first hire's square. Counting the two-cell chaser's footprint
  against the hire moves the turn to (1360,-1232). The buyer clears the row before b and d.
  The original `tavern-hire-view.j` matches all 133 observations, including the Camp sale.
  The buyer's exact position and facing still differ. See [the controls](neutral-shops.md)
  and `t_pawn_queue.c`.

## What still differs

- `CreateUnit` puts some buildings elsewhere than 1.29.2 (#2125), so a unit leaving such a building lands elsewhere
  too, even when its offset is right.
