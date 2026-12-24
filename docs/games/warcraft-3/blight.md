# Warcraft III Blight

## Scope

Open Work Work owns gameplay Blight as mutable Warcraft game state rather than as an ability-local decal or a shared-engine policy. The WPM `0x20` bit seeds a dedicated 32-unit-cell plane in `games/warcraft-3/game/world/g_blight.c` when the map starts. The shared routing pathmap remains game-agnostic and immutable with respect to runtime Blight; WC3 placement overlays the game-owned current Blight bit when evaluating authored pathing cells. Static obstacle rebakes therefore cannot erase JASS or `Abli` mutations.

The authoritative consumers are:

- `G_IsPointBlighted()` for simulation queries;
- building `requirePlace=blighted` / `preventPlace=blighted` footprint checks;
- `UnitBalance.uhrt=blight` natural hit-point regeneration;
- the JASS `SetBlight`, `SetBlightRect`, `SetBlightPoint`, `SetBlightLoc`, and `IsPointBlighted` natives;
- passive `Abli` Blight Growth.

Blight is global terrain state. The JASS setter natives validate their `player` handle for API compatibility, but the stored field is not per-player; `IsPointBlighted` likewise has no player argument.

## Rasterization and pathing ownership

WC3 Blight is authored on 128-world-unit terrain corners and read per 32-unit cell. The plane, `level.blight.cells`, holds both: the cell on a tile's south-west corner tells whether that corner [shows Blight](#which-corners-show-blight), which the client draws the terrain texture from, the cell on its north-east corner whether [that corner's ground is dirt](#the-ground-under-blight-turns-to-dirt), and the tile's other 14 cells hold its read, which `IsPointBlighted` returns ([What one corner covers](#what-one-corner-covers)). `G_BlightInit()` takes each corner the shared pathing flags mark blighted (each cell carries its nearest corner's Blight, `w3_pathing.c`): it shows Blight as the map has it, and the four tiles round it read blighted. Runtime add/remove operations then mutate only that WC3-owned field, so scripts can both create Blight and clear authored map Blight.

`G_SetBlightPoint`, `G_SetBlightRadius`, and `G_SetBlightRect` count the
32-unit cells `G_PaintBlight` actually changed.
Add operations update existing destructables only when at least one cell
changes; repeated growth ticks over already-blighted terrain skip the
otherwise global `G_BlightUpdateDestructables` edict traversal. Remove
operations still clear the gameplay Blight plane without reversing a
previously blighted destructable tint. Newly spawned destructables get their
initial Blight appearance through `G_BlightInitializeDestructable` in the
normal spawn path, so a no-op add does not need to rescan them. The
`wc3_destructable.blight_{point,radius,rect}_noop_skips_destructable_rescan`
regressions cover unchanged additions and clear/re-add transitions.

The shared `pathmap.terrain`, `pathmap.original`, and `pathmap.data` stay untouched by runtime Blight. WC3 building placement samples shared pathing, then replaces only the Blight predicate with `G_IsPointBlighted()` before applying `preventPlace` / `requirePlace`. Blight does not block movement, so changing it cannot invalidate shared movement heatmaps.

## What one corner covers

Measured in 1.29.2 with `tools/parity/probes/blight-grid.j` (packed as below; both sites, every offset), and covered by
`games/warcraft-3/game/tests/t_blight_raster.c` ([#932](https://github.com/saschb2b/open-work-work/issues/932)):

- **Reading.** Blighting a corner blights the 256x256 of the four tiles round it. `WC3_IsBlightedAt`
  (`games/warcraft-3/common/terrain.h`) reads the cell under the point (in a tile's south-west cell the one east of it,
  in its north-east cell the one west of it) for the server and for the client's placement preview.
- **Removing** (`create-dispel-grid.j`, [#1029](https://github.com/saschb2b/open-work-work/issues/1029)).
  `SetBlight(..., false)`, `SetBlightPoint(..., false)` and a Blight Dispel step clear the four tiles round each corner
  they take, even where a corner of those tiles stays blighted: radius 64 inside a disc leaves a 256x256 hole round
  the nearest corner, radius 192 the union of its circle's holes. Until #1029 a point read blighted while any corner of
  its tile was, so a corner removed inside a disc left no hole.
- **`SetBlightPoint`** takes the corner `(int)(p / 128 + 0.5)` on each axis, a C cast in world coordinates: a point
  west or south of world 0 moves one corner up, even one on a corner. (-512, -1024) blights the corner (-384, -896).
- **`SetBlight`** takes the corner nearest the point, halves rounded away from zero, and round it a filled midpoint
  circle of n = `(int)(radius / 128 + 0.5)` corners. Radii under 192 take the centre alone; n = 2 takes the 12
  corners within two of the centre but the one two to the east. Half-widths of the rows of corners are below.
- **`SetBlightRect`** moves each side to the nearest corner, halves away from zero, and turns the tiles between them: a
  rectangle whose sides meet at one corner turns none (`blight-rect.j`, 14 rectangles laid and cleared). It took every
  tile round a corner inside it, one more to the west and south, until #3092.

Rows of a circle's corners, centre row first:

| n (radius) | 1.29.2 |
| --- | --- |
| 2 (192 to 319) | -2..1, 1, 0 |
| 3 (320 to 447) | 3, 3, 2, 1 |
| 4 (448 to 575) | 4, 4, 3, 3, 1 |
| 5 (576 to 703) | 5, 5, 5, 4, 3, 2 |
| 6 (704 to 831) | 6, 6, 6, 5, 4, 3, 2 |
| 7 | 7, 7, 7, 6, 6, 5, 4, 2 |
| 8 | 8, 8, 8, 7, 7, 6, 5, 4, 2 |
| 9 (1088 to 1215) | 9, 9, 9, 8, 8, 7, 7, 6, 4, 2 |

From n = 3 these are the integer midpoint circle (`d = 1 - n`), corner for corner. Blight Growth paints through
`SetBlight`'s rule, so stock 64-unit steps reach a new ring of corners every second step, as `create-blight.j` shows.
**Clearing leaves the north row** from n = 3 on: `SetBlight(..., false)` and a dispel take every row but the
northernmost, so a hole ends 128 short of its circle to the north. n = 2 clears all of its rows
(`blight-growth-death.j`'s grids for n 2, 3, 4 and 6; `G_BlightTopRow`,
[#2726](https://github.com/saschb2b/open-work-work/issues/2726)).

Not measured: map-authored Blight (read by the same rule) and Dispel Magic's radius (`G_DispelBlightRadius` takes
`SetBlight`'s circle).

## Which corners show Blight

1.29.2 draws Blight by terrain corners, from tiles it counts apart from the cells `IsPointBlighted` reads. Read from the
program (`Warcraft III.exe` 0x733830, 0x732260) and checked against pictures of points, circles, holes and rectangles and
against 961 corners all over Lost Temple (`blight-refused.j`) for
[#3092](https://github.com/saschb2b/open-work-work/issues/3092):

- **A corner shows Blight while all four tiles round it count.** A cleared hole therefore hides every corner beside it:
  4 by 4 of them for one `SetBlightPoint`, and a circle cleared with its own radius leaves nothing.
- **What counts** is wider than what reads blighted. `SetBlightPoint` reads blighted in the four tiles round its corner and
  counts nine, so it shows on that corner and the ones east, north and north-east of it. A rectangle counts one more
  column to the east and row to the north, so it shows from the corner after its western and southern sides. A circle of
  n = 2 is whole here, with the corner two to the east.
- **Not every corner can.** A corner stays as it is, and never turns to dirt, when its ground tile is not `buildable` in
  `TerrainArt\Terrain.slk`, when water stands over it, or at a cliff: when the layers of a cell round it differ, or at the
  side of a ramp, whose middle takes Blight. Points there read blighted all the same. Of 221 corners with Blight on all
  sides 65 stayed for one of these, the other 156 turned.
- **The map's outermost corners** keep what the map gave them. The map's own Blight shows as painted, whatever stands there.

`G_DrawBlight` and `G_CornerTakesBlight` (`g_blight.c`) do this with `W3_CliffCorner` and `W3_DrownedCorner`
(`common/w3_blight.h`), and note what counts in the cell on each tile's south-west corner. Until #3092 the corners painted
showed Blight: a cleared circle left its northernmost row black, a hole was one corner wide, and Blight lay on water and on
the ground beside cliffs.

Not modelled: a flag the program sets on some cells while a map loads (0x8, probably under special terrain doodads) keeps
their corners clear too.

Tests: `wc3_blight_ground.*`, whose rows are 1.29.2's pictures, and `wc3_blight_remove_tiles.*`.

## Blight Growth (`Abli`)

`Abli` is passive and has no command-card cursor. `CAbilityBlightGrowth` resolves the concrete authored alias and uses:

- `DataA` (`Bli1`): radius added each expansion step (64 in stock rows);
- `DataB` (`Bli2`): non-zero creates Blight (`Abgs`/`Abgl`); zero removes Blight (`Abds`/`Abdl`);
- `Area`: maximum radius;
- `Duration`: seconds between expansion steps.

The unit stores the concrete alias, current radius, and next expansion deadline in its `blightGrowth_t` component (`G_GetBlightGrowth`, attached with `G_AddBlightGrowth(ent)`). The state is initialized on unit bind/ability add, cleared on ability removal/unit removal, and uses the restored simulation clock. Per-player `SetPlayerAbilityAvailable` suppression stops expansion without deleting existing Blight; when availability returns, an overdue step may happen immediately, matching Warsmash's disabled-tick behavior.

### The steps of a frame

A script sees every step up to its own moment, one due at that very moment included: `IsPointBlighted` in a timer
0.16 s after a Ziggurat's creation reads its third step. `blight-growth-clock.j` looks, removes the Ziggurat and asks
for another one after 12 delays, and all 132 rows match. Steps ran in the unit update behind the frame's timers until
[#2726](https://github.com/saschb2b/open-work-work/issues/2726): at 0.5 s a removed Ziggurat had grown to 384 where
1.29.2 had 448, and the one created in its place, which needs Blight, was moved to what it found ((-160,1696) instead
of (-288,1824)). The steps now run between the frame's timers with the attacks' hits (`S_BlightFrameDeadline`,
`skills/s_hit_clock.c`). A unit `RemoveUnit` took gets no further step in that frame. Pausing a unit does not stop its
growth. The test is `games/warcraft-3/game/tests/t_blight_growth_clock.c`.

### A dead source

A structure that dies grows on to its Area, and a dead Farm or Town Hall dispels on, until it is removed. Ours stopped
where it died, so an Undead base razed early left less Blight. A dead source no longer protects its Blight from a
dispel. Measured with `blight-growth-death.j`: a Ziggurat and a Farm killed after 0.1 s, and a Farm made beside a
full-grown Ziggurat that had just died. Its two rows at 0.8 s differ, where a step and a tick of a periodic timer fall
together: the one-shot timers of `blight-growth-clock.j` see such a step. Not measured: a site killed before it is
finished, which lays none here.

The implementation intentionally does not erase Blight when the source dies or disappears. `Abli` paints world state; removal is an explicit Blight operation, not reference-counted aura teardown.

Growth is suspended while the unit carries a construction component (`G_GetConstruction(ent)`). If authored `Area` data is reduced while a source is alive, its stored progress is clamped for future growth; previously painted world cells are not removed.

The first step is due when the unit is made, and the next one Duration later. CreateUnit stands the unit it made, and the stand takes the due step (`A_UNIT_STAND` in `CAbilityBlightGrowth`), so a Ziggurat made and removed in one trigger leaves its first step's Blight, as in 1.29.2. A construction site lays none until it is finished: its stand comes at completion. A map-placed unit takes its first step at its first update. `games/warcraft-3/game/tests/t_create_blight.c` covers both steps.

Each step is due Duration after the one before, and an update takes every step it owes
([#933](https://github.com/saschb2b/open-work-work/issues/933)): stock `Abgs` (0.08 s) takes 4 steps in some 100 ms
frames and 5 in others, 800 units a second as in 1.29.2, and paints the last radius once. It took one step a frame
and set the next an interval after that frame, 640 a second. `games/warcraft-3/game/tests/t_blight_growth_cadence.c`
asserts 448 after 0.5 s and the 768 cap after 1 s.

## Blight Dispel keeps a living source's Blight

A Blight Dispel step (`DataB` 0: `Abds` on the Farm, Lumber Mill and Barracks, `Abdl` on the Town Hall) and magical
dispel clear through `G_DispelBlightRadius`. It clears the corners of `SetBlight`'s circle for its radius but keeps
every corner that a living Blight Growth source (`DataB` non-zero) still paints, and every tile with such a corner:
a Farm growing beside a Ziggurat leaves the tiles on the rim of its Blight, though their outer corners are the Farm's.
The sources are gathered once per call (`G_BlightKeepers`), not once per corner.

Measured with `create-dispel-grid.j` ([#984](https://github.com/saschb2b/open-work-work/issues/984)):

- A Farm made 512 from a Ziggurat whose Blight had grown clears none of it, in its creating frame or in the 2 s it
  stands. Blight Dispel steps cleared their whole circle until #984, so a Farm made beside a Ziggurat ate its Blight.
- A Lumber Mill made where a Ziggurat was made and removed earlier in the same frame keeps that Ziggurat's corner.
  `RemoveUnit` frees the unit only at the frame's deferred frees (`G_DeferFreeEdict`), so it still counts as living.
  This is `structure.j`'s "zero" scene ([CreateUnit snap](create-structure-snap.md#measured)).
- One second later, a Lumber Mill made at that point clears the corner.

A dispeller's first step comes in its creating frame, as a creator's does (`A_UNIT_STAND`), and clears the four tiles
round its corner ([What one corner covers](#what-one-corner-covers)). `games/warcraft-3/game/tests/t_create_dispel.c`
covers the living source, the source removed in the same frame, and the source that is gone;
`t_blight_remove_tiles.c` replays `create-dispel-grid.j`'s removal scenes row for row and the tiles a living source
keeps.

## The ground under Blight turns to dirt

1.29.2 changes the terrain tile where Blight comes, for good: cleared Blight leaves dirt where grass was. Measured for
[#3092](https://github.com/saschb2b/open-work-work/issues/3092) with `tools/parity/probes/blight-terrain-type.j`,
`blight-ground.j` and the pictures of `input-blight-dirt.j`:

- **When.** In the moment of `SetBlight` `GetTerrainType` still reads the old tile, 0.02 s later the new one. Blight cleared
  and laid again within one moment turns nothing more. Clearing the Blight, by script or by Blight Dispel, changes
  nothing back.
- **Which tile.** The map's ground tile with the lowest `blightPri` in `TerrainArt\Terrain.slk`. The variance stays.

| Map | Ground of the sites | Under Blight |
|---|---|---|
| Lost Temple | `Ldrt`, `Ldrg`, `Lgrs` and others | `Ldro` |
| Drywater Gulch | `Bgrr`, `Bdsd`, `Bdrg`, `Bdrh`, `Bdsr`, `Bdrr`, `Bdrt` | `Bdrh` |
| Plains Of Snow | `Nsnw`, `Ngrs`, `Nice` | `Ndrd` |
| Forestwalk | `Adrt`, `Arck`, `Avin`, `Agrs`, `Alvd`, `Adrg`, `Agrd`, `Adrd` | `Adrt` |

- **Where.** Each corner that starts to [show Blight](#which-corners-show-blight), and by chance the 24 corners within two
  steps of it that show none and could. A corner already blighted does not roll again, one that was clear for a second
  does. The chances are the Dirt Chance Table in `UI\MiscData.txt`'s `[Blight]` (read in the program at 0x732060):

| Steps along the axes | Key | Chance | Turned round 39 lone corners of Lost Temple |
|---|---|---|---|
| 1 and 0 | `DCT_s1` | 5 % | 5.1 % |
| 2 and 0 | `DCT_s2` | 10 % | 11.5 % |
| 1 and 1 | `DCT_d1` | 5 % | 4.5 % |
| 2 and 1 | `DCT_sd` | 15 % | 12.5 % |
| 2 and 2 | `DCT_d2` | 20 % | 15.4 % |

- **Blight painted in World Editor** lies on that dirt already: all 4530 blighted corners of eleven campaign maps hold the
  map's tile with the lowest `blightPri`. A map's own Blight therefore turns nothing at the start.

`G_TurnBlightedGround` (`g_blight.c`) turns the corners an earlier moment blighted, before the next change of the Blight,
the next `GetTerrainType` (`G_GroundTypeAtPoint`) or the next message to a client. The dirt has its place in the Blight
plane, in the cell on each tile's north-east corner (`WC3_IsDirtCorner`), so saves and clients get it without a field of
its own. The renderer puts the dirt in place of the map's tile and bakes the changed 32x32-tile segments anew
(`w3m/r_war3map_dirt.c`). A cliff paints its own tile over it.

The map editor's Blight brush leaves the ground as it was, where World Editor's puts the dirt.

Tests: `wc3_blight_ground.*` and `renderer_terrain.a_corner_blight_turned_to_dirt_is_drawn_with_it`.

## Trees and other destructables on Blight

1.29.2 draws them with another texture, for good. Measured for
[#3142](https://github.com/saschb2b/open-work-work/issues/3142) with the pictures of
`tools/parity/probes/input-tree-blight.j`, and which ones it takes read from its program (`Warcraft III.exe` 0x6d0d6b,
0x6d98d0, 0x6d9ab0, 0x6d9cf0):

- **The texture** is `texFile` with `Blight` at its end, as `LordaeronSummerTreeBlight` for `LordaeronSummerTree`. Where no such
  file is, the living texture stays: mushrooms, gates, barrels and rock columns look as before.
- **Which ones.** A new destructable asks whether its own point is blighted. As Blight spreads it takes those within its own
  area: within the radius of `SetBlight`, `SetBlightLoc` or an `Abli` source, measured in whole corners from the
  corner nearest to the middle; within 128 on both axes of `SetBlightPoint`'s corner; between the corners nearest to the
  ends of `SetBlightRect`. A tree just beside a circle stays green although the ground under it turns black.
- **A chop** of an Undead worker turns the tree too, away from any Blight.
- **Never back.** Clearing the Blight leaves the dead texture.

`G_BlightMarkDestructable` (`g_blight.c`) sets the mark, which the save has, and `G_SetDestructableBlightImage`
(`g_destructable.c`) the texture. It was a green tint over the living texture, on every destructable whose whole footprint was
blighted. Tests: `wc3_destructable.blight_*`.

## Measured in 1.29.2

Probes in `tools/parity/probes/`, each packed into a flat map and run in retail ([measuring retail](../../retail-measurement.md)):

```sh
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -data "$D/War3xLocal.mpq" -save flat.w3x
build/bin/maptool -script flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/create-blight.j -save create-blight.w3x
python3 tools/oww.py retail create-blight.w3x --result create-blight.txt
```

Each row walks `IsPointBlighted` along the four axes from a point and gives the first distance that is not blighted.

- **`create-blight.j`**: a Ziggurat, a Necropolis and a Haunted Gold Mine made by `CreateUnit`, and a second Ziggurat made and removed at once. In the creating frame each has the Blight of its nearest terrain corner: 128 / 144 / 128 / 144 (+x / -x / +y / -y, 16-unit steps) round the Necropolis at a corner, 160 / 112 / 96 / 176 round the Ziggurat 32 units off one. The removed Ziggurat's Blight stays. Nothing changes through 0.12 s; from 0.16 s it reaches one more corner every 0.16 s, up to Area.
- **`build-blight.j`**: an Acolyte starts a Necropolis on unblighted ground. Its site has no Blight at the construct-start event, nor in the 10 s after.
- **`blight-raster.j`**: `SetBlight` and `SetBlightPoint` once per site. One blighted corner reads blighted over the four tiles round it, and `SetBlight` radii up to 128 take only the nearest corner. Open Work Work read one tile's worth until [#932](https://github.com/saschb2b/open-work-work/issues/932); it grew 64 per 100 ms server frame instead of per 0.08 s until [#933](https://github.com/saschb2b/open-work-work/issues/933).
- **`create-dispel.j`**: a Lumber Mill, a Farm and a Town Hall made by `CreateUnit` on `SetBlight` discs, and a second
  Lumber Mill made and removed at once. It walks the hole each one clears, every 0.04 s: the first in the creating
  frame, then one more corner every 0.16 s.
- **`create-dispel-grid.j`**: every 32-unit cell round Blight Dispel structures, `SetBlight(..., false)` and
  `SetBlightPoint(..., false)` ([Blight Dispel keeps a living source's Blight](#blight-dispel-keeps-a-living-sources-blight)).
- **`blight-terrain-type.j`**, **`blight-ground.j`**: [the ground under Blight](#the-ground-under-blight-turns-to-dirt),
  with `python3 tools/oww.py parity NAME`. The corners beside new Blight that turn too are random in both games, so rows
  that name them differ from run to run.
- **`blight-refused.j`**: `SetBlightPoint` at 961 corners all over Lost Temple, with their ground, cliff level and pathing
  before it and the ground tile after ([which corners show Blight](#which-corners-show-blight)).
- **`blight-rect.j`**: the tiles 14 rectangles turn, on a flat map (`--stock`, made with `maptool -newmap` and `-jassgen`).
- **`blight-growth-clock.j`**, **`blight-growth-death.j`**: [the steps of a frame](#the-steps-of-a-frame) and
  [a dead source](#a-dead-source), both with `python3 tools/oww.py parity NAME --ensure`.
- **`blight-grid.j`**: the tiles `SetBlight` radii 0 to 1200 and `SetBlightPoint` blight, on and off a corner, at a corner on each side of world 0 ([What one corner covers](#what-one-corner-covers)). It has its own `main`, so it is packed with `maptool -script` as above, without a splice.

## Placement and regeneration

Building placement already evaluates every used authored pathing-texture cell. Missing the `blighted` required bit now returns `PLACE_REQUIRES_BLIGHT`, and construction feedback uses the Warcraft `Offblight` key with a fallback message. Arrival-time build revalidation uses the same evaluator, so Blight removed while a worker travels can invalidate the order before payment/spawn.

Natural HP regeneration with `uhrt=blight` queries the current Blight field at the unit position every frame. Aura/Rejuvenation contributions remain separate and can still heal when the unit's natural Blight regeneration is inactive.

## Save/load

Save format 32 writes the final game-owned Blight plane after the level field stream and restores it before entity records. Each unit's Blight Growth scalar state is a component payload in the typed pool section (see [pooled entity state](pooled-entity-state.md#optional-components)). This preserves both script mutations and the expansion progress/deadline of `Abli` sources. The saved byte count must exactly match the Blight grid initialized for the freshly loaded map.

## Client presentation

Every client gets the whole plane, also what its player does not see. 1.29.2 draws new Blight at once on ground in fog and
on ground never seen, dimmed like the ground, and takes it off there at once when the Blight goes
(`tools/parity/probes/input-fog-ground.j`, #2205). Ours does the same, so the mask tells a player no more than the picture
([fog leaks](../../architecture/fog-leaks.md)).

The server publishes the authoritative Blight plane through the existing generic terrain-mask section of the Warcraft III per-frame game datagram. A client receives the initial map plane after `G_ClientBegin`; later point/radius/rect changes dirty affected rows first, then a per-client background sweep resends the next band every `BLIGHT_SWEEP_INTERVAL` frames with at most `BLIGHT_SWEEP_BYTES` of payload, wrapping at the last row, so a dropped unreliable datagram still converges. Each chunk carries the grid origin, dimensions, 32-unit cell size, and a contiguously packed row range in the shared `MSG_EncodeRLE`/`MSG_DecodeRLE` codec with FOW (`[init][runs...]`, plus a raw bitpack escape with init byte `2`), so a large initial plane can span frames without widening `entityState_t` or starving the existing weather/tint payload. Dirty and sweep bands start from the full contiguous/remaining run and shrink to fit, so coherent Blight covers far more rows per band than the old bitpack density; when RLE overflows (alternating masks cost ~1 byte per bit), the bitpack escape bounds one row at `1 + (W+7)/8` bytes and dirty/sweep progress never stalls. The client validates the payload before resizing its mask and rejects grids over `TERRAIN_MASK_MAX_CELLS` cells (`common/terrain_mask.h`, 2048x2048); `G_BlightInit` checks the same limit, logs `Blight grid WxH exceeds datagram dimensions` and leaves that map without a Blight grid rather than build one the client would drop. The grid is the map's `war3map.w3e` tiles times four (128-unit tiles, 32-unit cells), so a 480x480-tile map is 1920x1920; 480 tiles is the widest side seen in a map. The limit was 1024x1024 until Gaias Retaliation (480x256 tiles, 1920x1024 cells): every chunk failed with `CL_ParseFrame: invalid terrain-mask RLE 1920x1024 ...` although its payload was valid, and since the mask is the last section of the frame datagram, the rest of each such message was dropped with it. That message names a header the client refused, not only a bad payload; check `width*height` against the limit first.

The target model renders Blight as terrain texture selection rather than as a square decal, preserving irregular transitions: the map tileset resolves through `UI\\WorldEditData.txt` to the tileset-specific `TerrainArt\\Blight\\*_Blight.blp` atlas; each 128-unit terrain corner selects Blight, cliff-associated, or normal ground texture; four effective corners drive normal atlas transition selection. Constraints: gameplay Blight stays a 32-unit authoritative state, visual composition stays renderer-owned with no second pathing representation, and missing textures are reported rather than silently replaced.

- `CL_ParseFrame()` assembles chunks into a persistent generic client `terrainMask_t` and exposes it through `viewDef_t.terrain_mask` with one assignment; incoming bits are compared against existing cells and bump generation only on change; WC3 contributes its Blight interpretation through `CL_GameModifyBuildPathing()`;
- the WC3 terrain renderer recomputes all 128-unit corners and active flags from the full synchronized 32-unit plane on generation change, counts emitted tiles and allocates exactly six vertices each, builds a dedicated Blight terrain layer with the normal terrain shader, and draws it after normal ground layers but before cliffs; solid tiles use the atlas's opaque variation and partial tiles use its authored alpha edge masks via `SetTileUV()`. Authored W3E Blight remains visible without falling back to normal ground;
- the placement preview lets WC3 overlay the synchronized Blight bit on each footprint sample before applying required/prevented flags; the server remains authoritative when the order arrives;
- [destructables on Blight](#trees-and-other-destructables-on-blight) get their dead texture from the server, as the image of their entity;
- not drawn yet: the green puffs of 1.29.2 over Blight (`UI\MiscData.txt` `[Blight]`: `PuffModel` `Environment\BlightDoodad\BlightDoodad.mdl` for 3 s, asked every 2.5 s with a chance of 0.7 % a corner), and Blight on the minimap, dark blue there (about 16, 32, 128).

## Verification

Regression tests cover WPM-seeded Blight, runtime add/remove, survival across `CM_BakeStaticObstacles()`, Blight-mask snapshot restore, runtime building placement, Blight-only regeneration, all five JASS natives, authored non-stock `Abli` expansion/availability from both TFT `DataA1`/`DataB1` and ROC `Data11`/`Data12` columns, save/load of world, source, and destructable state, destructable one-way presentation, and preservation of the existing image/tint presentation channels.

After building, run at least:

The test runner treats a trailing `*` as a prefix matcher, so use the suite-specific prefixes below rather than a substring glob.

```sh
make test-wc3-engine WC3_PATTERN='wc3_building.blight_*'
make test-wc3-engine WC3_PATTERN='wc3_combat.blight_*'
make test-wc3-engine WC3_PATTERN='wc3_api.blight_*'
make test-wc3-engine WC3_PATTERN='wc3_save.blight_*'
make test-wc3-engine WC3_PATTERN='wc3_pathfinding.blight_*'
make test
```

For one runtime trace of the server-to-renderer path, build/run with `WC3_DEBUG_BLIGHT=1`. The log should show a `growth tick` line, a server `datagram` row range with its sweep flag, and a renderer `cache generation` line.

Manual campaign/custom-map verification should also exercise `SetBlight*`/`IsPointBlighted`, an Undead building crossing a Blight boundary, a damaged `uhrt=blight` unit walking on/off Blight, and stock `Abli` expansion timing.

## Cliff Boundaries

The game shows no Blight at a cliff ([which corners show Blight](#which-corners-show-blight)). The renderer asks the same
question (`W3_CliffCorner`) of every corner a mask has, on every mask generation, since the map editor paints a mask of its own.
A cell without ground (`R_TileHasGround`) gets no Blight either way. `renderer_terrain.blight_preserves_cliff_corners` covers
spread and a subsequent generation. See
[map renderer cliff ownership](architecture/map-renderer.md#shared-normal-welding-and-undead04).
