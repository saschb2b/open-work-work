# Warcraft III Fog And Cinematic Visibility

> This document covers gameplay fog of war (exploration/current sight). Atmospheric distance mist from `SetTerrainFogEx` is a separate renderer/environment system; see [Environmental Terrain Fog](environmental-fog.md).

## Contract

Camera position, fog state, and entity visibility are independent systems. Camera natives move the gameplay camera without changing
fog, while fog natives can reveal or mask remote terrain without moving the camera.

Open Work Work represents Warcraft's three fog states with the existing per-player `explored` and `visible` planes:

| JASS state | `explored` | `visible` | Meaning |
| --- | ---: | ---: | --- |
| `FOG_OF_WAR_MASKED` | 0 | 0 | unexplored |
| `FOG_OF_WAR_FOGGED` | 1 | 0 | explored without current sight |
| `FOG_OF_WAR_VISIBLE` | 1 | 1 | explored with current sight |

`G_FowClearVisible()` clears current visibility without clearing exploration. A temporary visible reveal therefore naturally becomes
fogged after the modifier stops when no normal sight source still covers the area.

## The black mask and the dark mask

How never-explored (`FOG_OF_WAR_MASKED`) ground draws depends on the map. `war3map.w3i` flag `0x0010`, World
Editor's "Masked areas are partially visible" (`WESTRING_MAPFLAG_USEDARKMASK`; every melee map must set it,
`WESTRING_NOTMELEE_NODARKMASK`), turns the black mask into a dark one. Issue #513 settled it with a 1.29.2 probe:
`(2)BootyBay.w3m` with its `war3mapMap.blp` replaced by one magenta picture and a script that holds the camera on the
Goblin Laboratory and steps the whole map through the states, run with the flag set and on a copy with it cleared.
Same pixels in every phase:

| State | Minimap (magenta 255) | 3D ground (seen 127,101,92) | What shows in 3D |
|---|---|---|---|
| visible (a `VISIBLE` fog modifier) | 255 | 127,101,92 | everything |
| fogged (after the modifier stopped, or `SetFogStateRect FOGGED`) | 192 | 52,43,50 | terrain, doodads, the neutral building |
| never explored, flag set | 96 | 12,10,9 (x 25/255) | terrain, doodads, the neutral building (x 0.134) |
| never explored, flag cleared | 0 | 0 | nothing |
| never explored after `FogMaskEnable(false)`, either map | 192 | 52,43,50 | as fogged |

An enemy Barracks, a Footman and a Neutral Hostile Ogre created on never-explored ground showed in no masked phase.
With the flag the minimap drew the mines, neutral buildings and creep camps at full brightness over never-explored
ground; without it, none. `IsFogMaskEnabled()` returned true on the flagged map: the flag is not `FogMaskEnable`.
`SetFogStateRect(VISIBLE)` alone does not hold: with no sight source the ground falls back to fogged at the next
update, which is why the probe used a modifier.

Open Work Work:

- **Game.** `G_FowDarkMask()` reads the flag from `level.mapinfo`; `G_FowAuthorMask()` (every frame, before
  `G_FowUpdate`) sets `RDF_DARKMASK` on every view, so a load or another map never keeps a stale mask. It also sets
  `RDF_NOMINIMAPFOG` while the player's `iseedeadpeople` is on ([chat cheats](chat-cheats.md#iseedeadpeople)).
  `G_FowPlayerSeesMasked()` lets the snapshot (`G_SnapshotCanSeeEntity`) carry static scenery and Neutral Passive
  buildings on never-explored ground when the view's mask is dark or `RDF_NOFOGMASK`; targeting, selection and
  triggers keep `G_FowPlayerCanSeeEntity`. Such a building carries no minimap contact (its marker is the contact), and
  the markers themselves (`G_RunMinimapMarkers`) exist only on a map with the flag.
- **Renderer.** `R_SelectMinimapFogTexture` draws the minimap without fog under `RDF_NOFOG` or `RDF_NOMINIMAPFOG`
  (protocol 56). `R_FogMaskMode(rdflags)` gives `u_fogMask`: `RDF_NOFOGMASK` wins and draws masked ground as fogged
  (0), `RDF_DARKMASK` dims it (2), else black with models discarded (1). The levels live in `BZ_FOW_TERRAIN_GLSL`,
  `BZ_FOW_OBJECT_GLSL` and `sd_minimap_fog`.
- **Snapshot cost.** On a flagged map every doodad is a snapshot candidate from the start, as on a fully explored map;
  the snapshot tiers keep on-screen entities and drop far scenery first when it is full (commit `05d23a06d` has why
  unexplored scenery was kept out before: the black mask hid it).
- **Not settled.** Whether Neutral Hostile buildings show under the dark mask; the probe had none. The dimmed
  building's 3D level (x 0.134) is within 7% of the `(32,32,48)/255` the object shader uses; the fogged object level
  measured x 0.32 to 0.49 against the shader's `(64,64,96)/255`.
- Tests: `games/warcraft-3/game/tests/t_fog_dark_mask.c`, `tests/test_renderer_fog_dark_mask.c`.

## The boundary tint

1.29.2 darkens the ground along the border marked in `war3map.w3e`, one colour
per fog state from `UI\MiscData.txt [FogOfWar]`: `BoundaryTerrain=230,0,0,0` where the ground would draw visible
(25/255 of it left, the dark mask's level), `FoggedBoundaryTerrain=170,16,16,32` where fogged, the same as
`FoggedTerrain`. Models have `BoundaryObject=255,0,0,0` and `FoggedBoundaryObject` = `FoggedObject`. The native
`EnableWorldFogBoundary` ("Boundary Tinting") turns it off and on; `CinematicModeBJ` turns it off for a cinematic and
back on after. It is drawing only: `tools/parity/probes/boundary-sight.j` (a Gryphon Rider near Lost Temple's west
edge) reads every point out to the world's edge visible, not masked, in both games (issue #1676).

Measured at 1024x768 on Footman Wars X (computers in slots 2 to 12, camera at the start): stone outside the edge
measured 19 in 1.29.2 and 13 here, 134 inside in both, and the edge in the same place, a straight world line that
ramps over about 12 px, one 32-unit fog cell at that camera.

Open Work Work:

- **Game.** `EnableWorldFogBoundary(false)` sets `RDF_NOFOGBOUNDARY` on the views (only the local player's under
  `GetLocalPlayer`, as `FogEnable`); protocol 72.
- **Renderer.** `R_FogBoundary()` (`r_war3map_bounds.c`) gives the playable area in the fog texture's coordinates,
  the space `v_texcoord2` is in; `R_SetSceneLight` copies it into `tr.scene.fogBounds` with the fog grid's size
  (`fogTexels`), or zero under `RDF_NOFOGBOUNDARY`, in a view without the world, or without fog data. The edge is the
  map's own: `SetCameraBounds` moves the minimap's area, not this one. `BZ_FOW_BOUNDARY_GLSL` ramps the weight over
  one fog cell centred on the edge, and `apply_fow_terrain` scales the visible colour by `1 - weight x 230/255`. The
  ground's program draws cliffs and water too, so they are tinted with it.
- **Models.** 1.29.2 tints a model as a whole, by where it stands (issue #1766). Measured with
  `tools/parity/probes/boundary-models.j` on the probe map's west edge, fog off at noon:

  | Tree outside the edge | 32 | 56 | 60 | 64 | 96 to 512 |
  |---|---|---|---|---|---|
  | Scale 1 | lit | lit | lit | black | black |
  | Scale 0.5 | lit (16 to 56) | lit | | black | |
  | Scale 2 | | | | black | black |

  Model origin determines the tint, independent of scale. A second flat-map sweep (#2334) used `LTlt` at scale
  0.6 with fog and the mask disabled, noon locked, and boundary tint enabled. Offsets below are signed distances
  from the corresponding playable edge. Negative values are inside.

  | Tree edge | −1 | 0 | +1 | +63 | +64 |
  |---|---|---|---|---|---|
  | West and south | lit | lit | lit | lit | black |
  | East and north | lit | black | black | black | black |

  `R_W3BoundaryObject` (`r_war3map_bounds.c`) gives those black models weight 1. West and south start half a
  tile outside the playable rectangle. East and north start at its maximum coordinates. A view with boundary
  tint off or a model carrying `RF_NO_BOUNDARY_TINT` gives weight 0. `apply_fow_object` multiplies visible colour
  by `1 - weight`, as
  `BoundaryObject=255,0,0,0` requires. Fogged and masked models keep the fog's colours. Single draws pass the weight
  as `u_boundary`. Instanced units carry it in their draw record's second texel, z. Both reach the fragment as
  `v_texcoord2.z` beside the fog coordinate.

  **Measured in 1.29.2 (#2653).** On a flat 64×64 TFT map spanning ±4096, place trees at the original west,
  south, east and north edges (−3328, −3584, 3328, 3072). Lock noon, turn off fog and mask, set camera bounds
  to the world and shoot the southwest and northeast corners at 1280×720. Keep the camera, pathing and script
  fixed. Each row starts from the original west/east/south/north widths of 6/6/4/8 tiles.

  | Edit | Lit trees | Black trees |
  |---|---|---|
  | None, or only W3I margins to 7/5/5/7 | West, south | East, north |
  | Move only W3E `mapedge` to 7/5/5/7 | East, north | West, south |
  | Keep `mapedge` and add a `boundary` border of 7/5/5/7 | None | All four |
  | Clear `mapedge` with no painted border | All four | None |

  The ground moved with the trees' tint. `R_W3BoundaryWorld` finds the outer rectangle of tiles with both
  flags clear. Each tile uses its southwest vertex (water word bit 14 and ground flags bit 7 in W3E v11).
  The last vertex row and column start no tiles. Map loading, retiling and edits to either flag invalidate
  the cached rectangle. The first fog view rebuilds it. This rectangle cannot describe isolated painted
  patches or irregular cuts. The ground ramp and the model thresholds above are unchanged.
  `R_MinimapWorld` still uses the live view rectangle or W3I margins for the picture, clicks and camera box.
- **Point effects.** At the south edge in #2334, a normal `LTcr` crate drew black outside. The same
  `crates0.mdx` used as a point effect and the stock WheelBarrel effect each kept their colour. Inside the edge,
  and outside with boundary tint disabled, both forms kept their colour. Under normal fog and the dark mask
  the ordinary crate was dim and the effects were absent. Making the cells visible again restored the same
  boundary behaviour. The game sets `EF_NO_BOUNDARY_TINT` in the recipient's snapshot for live persistent
  point art in Birth or Stand. The client maps it to `RF_NO_BOUNDARY_TINT`, and the renderer applies it to the
  same boundary weight on both model paths. Fog visibility stays with `G_EffectInSnapshot` (#2138). Attached
  effects, detached Death sequences, and internally timed one-shots keep their existing treatment. Their
  boundary appearance was outside the measured cases.
- **Units never stand there.** 1.29.2's `CreateUnit` outside the playable area puts a ground unit 48 inside the edge
  and a flyer on it (same probe).
- **Particles and ribbons.** At the south edge, the Dragonhawk missile's particle-only PRE2 effect kept its
  visible colour 150 units inside and outside in both engines. The moving Wyvern spear's RIBB tail stayed
  visible 240 units inside and outside, and stopped when the spear held still. These observations used fog
  disabled in both engines and a boundary-off control with the same tracks. The spear's own geoset is point
  effect geometry and stays lit outside, including at rest.
- Tests: `games/warcraft-3/game/tests/t_world_fog_boundary.c`, `tests/test_renderer_fog_boundary.c`,
  `tests/test_renderer_view_fog_boundary.c`, `tests/test_renderer_boundary_models.c`,
  `tests/test_mdx_instance_boundary.inc`.

## Doodads hidden in fog

`Doodads\Doodads.slk` column `showInFog` (World Editor "Art - Show in Fog") is 0 for 38 stock doodads: the ambient
life (`AObd` birds, `AWfs` and `ZW*` fish, `LOfl` flies, `NObt` bats, `NWwh` whale), the floating wreckage, the
`YO*` fires, traps, banners and the `YOlb` Lightning Bolt, `YZef` Energy Field, `DOch` chains and cracks. 1.29.2 draws
such a doodad only while its own cell is visible to the player; on fogged ground and on never-explored ground under the
dark mask it is not drawn. Every other doodad draws there as scenery.

Measured in 1.29.2 (issue #1316) with `tools/parity/probes/doodad-show-in-fog.j` on an empty map
(`maptool -newmap`, flat, z 0, dark-mask flag set) whose `war3map.doo` (version 8, subversion 11) holds five rows of
nine doodads at x = 128, 320, 384, 448, 512, 576, 640, 704, 768: `YOlb` at y = 384, `YOtf` at 192, `YObb` at 0 (all
`showInFog=0`), `LOh1` at -192 and `LObr` at -384 (`showInFog=1`). Run it with
`python3 tools/oww.py retail MAP --size 1280x720 --do "wait 13; shot a; wait 12; shot b; wait 12; shot c; wait 12; shot d; wait 4"`;
the log `CustomMapData/doodad-fog.txt` gives each column's state at y = 0 (V visible, F fogged, M masked):

| Phase | Fog at y = 0 | `showInFog=0` rows drawn | `showInFog=1` rows drawn |
| --- | --- | --- | --- |
| A: `VISIBLE` modifier, radius 512 | `VVVVVVMMM` | the six visible columns | all nine |
| B: radius 256 | `FVFFFFMMM` | x = 320 only | all nine |
| C: no modifier, a Footman at (-1100, 0) | `VVFFFFMMM` | x = 128 and 320 | all nine |
| D: `FogMaskEnable(false)` | `VVFFFFFFF` | x = 128 and 320 | all nine |

Open Work Work: `G_FowDoodadHidesInFog()` (`g_fow.c`) keeps such a doodad out of `G_FowPlayerCanSeeEntity`'s explored
pass and out of `G_FowPlayerSeesMasked`, so the snapshot sends it only while its cell is visible
(`wc3_doodad_show_in_fog.*`). Not measured: whether `visRadius` (50 for nearly every doodad) widens the cell test.
The same probe showed that retail's radius modifiers lit other cells than ours, now matched
([radius modifiers](#radius-modifiers); #1401).

**Doodads still in fog.** `animInFog` (World Editor "Art - Animate in Fog") is 0 for 429 of the 469 stock doodads. In
the same probe 1.29.2's `LObr` braziers burned only on cells the player saw; on fogged and dark-masked cells they stood
drawn but unlit, without their flame (#1400). Fog is per player and the doodad's frame is shared, so
`G_CustomizeEntity` (`g_main.c`) sets `EF_MDX_EMISSION_PAUSED | EF_MDX_ANIMATION_PAUSED` in the snapshot of each player
for whom `G_FowPointState` of the doodad's cell is not visible: no new particles, global sequences held
(`wc3_doodad_anim_in_fog.*`). Not measured: which frame retail's still doodad shows, and whether it resumes where it
stopped; ours keeps its sequence frame.

## Open ground

On a flat empty map centred at (0,0), `tools/parity/probes/sight-range.j` checks the first
hidden point every 16 units (#1152). In 1.29.2 a Peasant at x = 0, 48 or 96 loses sight
at +768 and −656 at midnight, +896 and −784 at noon. Moving to x = 144 shifts both edges
east by 128. The source and queries use whole terrain tiles, with the low edge included.
The radius rounds to the nearest tile. Each visible tile fills two rows of two existing fog
cells, so network rows and direct fog writes retain their resolution.

`tools/parity/probes/open-disk.j` counts visible tiles across all four quadrants for eight
units by day and night. Flying units cover a midpoint circle. Ground units have fourfold
rotational symmetry. At night a Mortar Team and a Flying Machine both see nine tiles east.
Nine rows north, the Mortar Team sees two tiles west but only one east. The Flying Machine
sees two each way. The ground pattern rotates through the other quadrants. This measurement
isolates open ground from the separate shadow cast by terrain and trees.

## Sight through neighboring trees

On `(4)LostTemple.w3m`, pack `tools/parity/probes/forest.j` and use
`python3 tools/oww.py retail MAP --fullscreen --result forest.txt` (#1142). A Peasant at
(1600, −6400) checks every 16 units east after one second. The cliff level is 4 throughout.
In 1.29.2 the first hidden point was 576 units away at midnight and noon. Clearing the grove
except the tree at (2048, −6336) kept both readings. Removing that last tree moved the edge
to 704 at midnight and 832 at noon.

For the partial cover check (#1171), set X=1600, Y=−6400 in `sight-range.j`. At x offsets
0, 48, 96 and 144, the first hidden point north from the fixed origin is always +768 at
midnight and +896 at noon. West shifts by one tile after the second sample. The east edge
stays at +576. `grove-grid.j` checks the surrounding 14×13 tiles at two adjacent source
positions with the full grove, then a single tree and cleared ground. Snap the cast origin
before looking up the cached spans. Cast far enough to include the last tile, then intersect
the shadow mask with the same footprint used on an empty map.

**Trees shade per tile, by a walk outward from the viewer** (#1189, measured 2026-12-14).
`tools/parity/probes/grove-pair.j` clears the grove around (1600, −6400) and plants one or two
trees diagonally behind each other, at (+256, +256) and (+384, +384) from (1536, −6400), then
the same pair moved half a tile east, north and both. In 1.29.2 all four pairs, and each near
tree alone, cast exactly the same shadow at midnight and at noon, the far tree adds nothing, and
the shadow is the whole quadrant beyond the near tree's tile, not a cone: every tile with
x ≥ +2 and y ≥ +2 tiles from the viewer's tile is dark except the tree's own.

The rule that reproduces all three probes point for point (`G_FowCaptureTreeReach` in `g_fow.c`):

- a tree blocks only the terrain tile that holds its origin, whatever its pathing footprint;
- tiles are walked quadrant by quadrant, outward from the viewer's tile;
- a tile on the viewer's row or column is lit when its inner neighbour passes sight;
- a tile on the viewer's diagonal is lit when its inner diagonal neighbour passes sight;
- any other tile is lit only when both its inner neighbour along the longer axis and its inner
  diagonal neighbour pass sight;
- a lit tile passes sight on unless a tree stands in it; the viewer's own tile always passes.

This walk only darkens tiles. The open-ground footprint, the octant shadowcast for higher cliffs
and for units with an occluder height and the rim pass below are unchanged, and trees no longer
enter `level.fow.blocked`. Footprints and segment tests fit none of the probes (the closest
earlier attempts missed 18 to 66 points). Tests: `t_tree_tile_sight.c` holds pair E and the full
grove of `grove-grid.j`.

**Every occluder destructable shades by the same walk** (#1614, measured 2026-12-14).
`tools/parity/probes/occluder-pair.j` (run with `python3 tools/oww.py parity`) clears the grove
around a paused Peasant at (1600, −6400) at noon and puts one destructable per second near
(1792, −6144): a tree, the rocks YTlb (2×2 pathing) and Ytlc (4×4), the column LTrc (4×4), the
crystal ITcr (8×8), the gates LTg1 and LTg3 (occluder height 400), and a 3×3 of ±32 offsets for
the tree, YTlb and Ytlc. Each `OCC` row is 19 points 64 apart. In every one of the 38 scenes retail
blocks exactly the one tile holding the destructable's origin, whatever its footprint or
height, so `G_FowBlocksByTile` sends trees and every non-unit destructable with an occluder
height to the walk. Before that an occluder blocked its footprint plus a one-cell halo, 24 to 52
points off behind one rock. Tests: `t_occluder_tile_sight.c` (scenes 3 and 6).

Retail moves a destructable onto the pathing grid when it is placed (#1639,
[the pathing grid](breakable-destructables.md#the-pathing-grid)), so the tile the probe's `POS` rows
report is the moved one. Ours does the same, and both probes match retail on all 779 rows. Before
the grid, 12 `occluder-pair.j` scenes were off because the unmoved origin sat in another tile.
`tools/parity/probes/occluder-snapped.j` creates each destructable where retail put it, so it
isolates the tile walk from the grid; the tests place each destructable the same way.

The three probes are whole map scripts, so `tools/oww.py parity` cannot run them. Pack each with
`maptool -script "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -j PROBE.j -save PROBE.w3m`
(`sight-range.j` with X=1600, Y=−6400), measure retail with `python3 tools/oww.py retail PROBE.w3m
--result PROBE.txt`, and run ours with `python3 tools/oww.py shot Maps/PROBE.w3m --home DIR --frame 2500`
(the result lands in `DIR/warcraft-3/CustomMapData/`; 1000 frames end before `grove-pair.j`'s 19
scenes). Compare the `PAIR`, `GRID` and `RANGE` lines; all three must stay identical.

Not measured (#1614): whether retail walks higher cliffs and units with an occluder height the
same way. Lost Temple's cliffs are plateau edges with no isolated raised tile, so a probe there
cannot tell a tile walk from the shadowcast; both keep the shadowcast with a `TODO` in `g_fow.c`.

The shadowcast lights the near face of an obstacle. The pass that lights the rest of the rim
used to treat each newly lit cell as another source. That let neighboring blockers carry light
to the sight limit in scan order. A rim cell now looks back toward the viewer for direct sight
within one tile plus the two canopy margins. Cached spans still contain only runs of visible cells.

## Sight from a shot

On Lost Temple a Giant at (1600, −2400), cliff level 2, cannot see the ground at
(1600, −1910), level 3, in either game. Removing nearby destructables leaves that
result unchanged. In scene 2 of `taunt-reach-2.j`, pausing just the three northern
Archers for three seconds keeps them and their ground hidden in 1.29.2. Within a
second of unpausing them, both are visible (#2317). This is a poor test of the
cliff shadow shape (#1614). Use a lone viewer and sample the ground without combat.

`python3 tools/oww.py parity tools/parity/probes/shot-sight.j --record` isolates
one Archer. At 1.9 s, before damage, retail lights the launch tile and its west,
south and southwest neighbours. Removing the Archer at 2.1 s leaves that patch
visible through 5.2 s. With `[Misc]` overrides `FoggedAttackRevealRadius=512` and
`FogFlashTime=1` in an imported `war3mapMisc.txt`, the centre row spans nine tiles
instead of two and goes dark at 4.5 s. The observed lifetime differs from the
configured seconds in both runs.

`throw_missile` calls `S_RevealShot` on a unit-targeted shot. If the victim's
player cannot see the launch point, the existing saved area timer applies the
map's radius and duration (stock 200 units and 3 seconds). The `Aatk` origin
distinguishes ordinary sight from Far Sight's detection. Shared vision receives
the patch. Neither the shooter nor the missile must remain alive. The timer uses
the configured duration directly. Test with `wc3_shot_sight.*`.

## Sight of the dying

A killed unit's owner sees on, as far as before, for the type's `death` seconds in `UnitData.slk`, a Hero's and a
building's too (`dead-sight.j`, `dead-sight-far.j`, #3185). 1.29.2 renews the sight every 0.4 s, so it ends at the next
such moment: a Footman's (3.04) after 3.1, a Far Seer's (2.1) after 2.3, a Farm's (2.34) after 2.7, a Flying Machine's
(2.67) after 2.7, a Peasant's by night (3.34) after 3.5. The sight of a unit removed, hidden or moved away ends within
0.4 s. `DyingRevealRadius` (500) of `MiscData.txt` showed nowhere, not for the killer's side either.

`G_StartAuthoredUnitDeath` sets `death_deadline` for every type, and `G_FowScanSources` counts a dead unit until then
(`G_DyingUnitSees`). Ours went dark with the killing blow. Test: `wc3_shot_sight.the_dying_see_until_their_death_is_over`.

## Direct Trigger Reveals

`SetFogStateRect`, `SetFogStateRadius`, and `SetFogStateRadiusLoc` write directly into the authoritative player fog grid through
`G_FowSetStateRect()` and `G_FowSetStateRadius()`.

- `MASKED` clears `visible` and `explored`.
- `FOGGED` clears `visible` and sets `explored`.
- `VISIBLE` sets both planes.

The operations reuse the existing server fog-grid resolution and dirty-row network path. They do not maintain a second cinematic
exploration map. With `useSharedVision`, the same state is also applied to viewers receiving the source player's shared vision.

An enemy building needs its own sight history (#1108). Pack `tools/parity/probes/unseen-building.j` onto
`(4)Borderlands.w3m` and capture the Barracks every three seconds after `unseen-ready.txt`.
In 1.29.2 the model and its minimap square agree at all seven steps.

| State | Enemy Barracks |
| --- | --- |
| Initial mask, then `FogMaskEnable(false)`, then mask restored and direct `FOGGED` | Hidden throughout |
| `VISIBLE` after sight expires, then direct `FOGGED` | Remembered in both |
| Direct `MASKED`, then `FOGGED` | Hidden, then remembered again |

A control that wrote `VISIBLE` and immediately overwrote it with `FOGGED` left the Barracks unknown.
`G_FowUpdate` records viewers in the building's `vision->seen` just before retiring the previous sight
plane. Replacing the building on the same explored cell starts with no viewers. Only a remembered
enemy building follows the explored plane in fog, and it is drawn there [as it was last seen](last-seen-buildings.md).
Neutral Passive landmarks keep their terrain rule: they are known on explored ground, seen or not.
Hover still requires current sight.

Spell reveals are not direct writes: a direct `VISIBLE` write lasts only to the next fog update, which ends every
server frame and rebuilds the visible plane. Far Sight, the Flare Gun and the Crystal Ball keep a thinker that holds
its player (`s.player`) and area (`collision`) until `spawn_time`, and `G_FowApplySpecialReveals()` writes each one
again after unit sight in every update (`G_FowIsAreaReveal()`, `g_fow.c`). Only Far Sight's was, so the Flare's and
the Crystal Ball's areas read fogged; in `tools/parity/probes/reveal-spells.j` 1.29.2's Flare Gun area is still
visible three seconds after the shot. Test: `wc3_reveal_thinker_fog.*`.

## Per-Unit Shared Vision

`UnitShareVision(unit, player, true)` adds that player to the unit's persistent `shared_vision` recipient mask. During
`G_FowUpdate()`, the unit's ordinary day/night sight is rasterized for the union of its normal owner/alliance viewers and
its explicit per-unit recipients. Passing `false` removes only that explicit relationship. This is deliberately separate
from `ALLIANCE_SHARED_VISION`: sharing one unit does not expose the owner's other units or change alliance state.

The relationship is saved with the unit, follows the unit as it moves, and is idempotent because it is represented as a
player bit rather than a reference count. Removing the unit naturally removes the sight source. `UnitShareVision` does not
create a fog modifier, force camera movement, or grant true sight/detection; entity invisibility continues through the
existing per-viewer visibility policy. The NightElf06 `UnitShareVisionBJ(true, gg_unit_Utic_0055, udg_Player)` campaign
reveal therefore works through the generic sight pipeline rather than a Tichondrius-specific exception.

## Fog Modifiers

`CreateFogModifierRect`, `CreateFogModifierRadius` and `CreateFogModifierRadiusLoc` write once as soon as the
native has filled in the shape. `FogModifierStart` writes again and registers the handle for future
`G_FowUpdate()` calls. `FogModifierStop` and `DestroyFogModifier` remove that registration. Neither undoes
the first write. The initial write reaches the owner's shared-vision recipients when requested.

Started modifiers apply the same three-state cell writer after normal unit sight:

- `VISIBLE` keeps terrain explored and currently visible;
- `FOGGED` keeps terrain explored while suppressing current sight in the modifier area;
- `MASKED` keeps the modifier area unexplored while active.

Stopping a `VISIBLE` modifier stops forcing current vision but does not erase the exploration it already created, so the normal
`VISIBLE -> FOGGED` transition is preserved.

### Measured in 1.29.2

DotA 6.83c immediately destroys the visible rectangles and circles it creates for the two base owners.
It never starts those modifiers. The shared rectangle from (-7040, -7680) to (7040, 7168) leaves most
of the battlefield explored. The Scourge buildings therefore use the ordinary fogged building rule.

For #1096, pack `tools/parity/probes/minimap-start.j` onto `(4)Borderlands.w3m` with `maptool -script`
and run it with `python3 tools/oww.py retail`. Read `CustomMapData/minimap-ready.txt` after two seconds.
Player 6 shares vision with Player 0 and reveals the Barracks of Player 7, absent from the map's player list.

| Player 0 at the Barracks | 1.29.2 and Open Work Work |
| --- | --- |
| Before creation | Masked |
| Immediately after creation and after destruction | Visible |
| Two seconds later, also at the separate location-based radius | Fogged |

Both the absent and listed enemy's Barracks draw red squares. The two groups of script-created wolves
draw green [camp markers](minimap-markers.md#strategic-markers-mines-neutral-buildings-and-creep-camps).
On this classic map `PLAYER_NEUTRAL_AGGRESSIVE` and slot 12 name the same owner.
Run `python3 tools/oww.py test wc3-engine 'wc3_minimap_start.*'` to check the native calls,
the next fog update and the viewer's building contact.

### Disabled modifiers and small rectangles

Pack `tools/parity/probes/fog-modifier-create.j` onto `(2)BootyBay.w3m`. Run
`python3 tools/oww.py retail MAP --result modifier-create.txt`. The first three groups each test a rectangle,
a radius and a location-based radius with both flags off, then with both on. None is started.

| Before creation | Requested | Immediately | At 1 s and 5 s |
| --- | --- | --- | --- |
| Masked | FOGGED | Fogged | Fogged |
| Visible | MASKED | Masked | Masked |
| Masked | VISIBLE | Visible | Fogged |

For #1115 a 102×204 rectangle centred at (-4096,1024) leaves its own centre masked but reveals
(-4160,960). Moving the centre east in steps of 528 varies the alignment by 16 per step. Across
16 rectangles every centre stayed masked and only samples 4 and 12 (zero-based) missed at offset
(-64,-64). All 256×512 controls revealed their centres. With width 192 and height 512, started
and unstarted modifiers agreed at the centres. Sampling every 16 units located the lit interval.
Both ends round down to multiples of 128 and the upper end is excluded. Thus negative coordinates
need floor division, and a rectangle whose edges snap together writes nothing. The internal fog
writer takes inclusive 64-unit cells. Direct `SetFogStateRect` is a separate path.

### Radius modifiers

A started `CreateFogModifierRadius` writes whole terrain tiles (#1401, measured 2026-12-14). Its centre snaps
down to the tile that holds it and its radius rounds down to whole tiles: 100 and 448 write what 0 and 384 do.
`IsVisibleToPlayer` is the same everywhere inside a tile. Footprints, tile offsets from the centre tile:

| Radius in tiles | Tiles lit |
| --- | --- |
| 0 (radius under 128) | none |
| 1 | the 2x2 block around the centre tile's south-west corner: x and y in {-1, 0} |
| 2 | that 2x2 block plus the four tips (0, 2), (-2, 0), (2, 0), (0, -2), with (1, 0) and the rest of row 1 dark |
| 3 and more | the flying-unit sight circle of the same radius ([open ground](#open-ground)), without its northmost row |

So radius 512 lights x = -512 to 640 on the centre's row and y = -512 to 512 on its column. A circle whose
predecessor was stopped and destroyed leaves that one's tiles fogged around its own footprint.

Probe: `python3 tools/oww.py parity tools/parity/probes/fog-modifier-radius.j --record` splices 25 circles
(radius 64 to 896, centres on tile corners and offset by (37, 45), (64, 64), (100, 20) and (-37, -45)) into
`(4)LostTemple.w3m`, measures retail through `tools/oww.py retail` and compares all 400 rows with ours.
`tools/parity/probes/fog-state-radius.j` does the same for direct `SetFogStateRadius` (visible and fogged),
`CreateFogModifierRadiusLoc` and started `FOGGED` modifiers: all write the same tiles, and a direct visible write
has turned fogged by the next fog update. `tools/parity/probes/reveal-spells.j` casts Far Sight (600 and 1800, on a
tile corner and offset by (37, 45)) and the Flare Gun (1800) at midnight: they light the same tiles as a modifier of
their area.

Open Work Work: `G_FowSetModifierTiles()` (`g_fow.c`) writes those tiles into the 32-unit grid for modifiers and,
through `G_FowSetStateRadius()` and `G_FowApplyModifierImmediately()`, for the two `SetFogStateRadius` natives and the
reveals of Far Sight, the Flare Gun and the Crystal Ball, with the one- and two-tile shapes as the measured
`g_fow_small_modifier` table (`wc3_fog_modifier_radius.*`, `wc3_reveal_spell_tiles.*`). Not measured: `MASKED`
radius writes (same writer here) and the Crystal Ball (same writer as the Flare Gun here).

## Camera And Consumers

Camera movement does not call the fog API, and fog state changes do not call camera APIs. Maps that want a cinematic pan and reveal must
request both actions explicitly.

The server's existing `G_FowPlayerCanSeeEntity()` remains the foreign-entity visibility gate. Known gameplay invisibility is evaluated there per viewer: owners/shared-vision allies keep access to their invisible units, while hostile viewers need a detector covering the target. Permanent Invisibility (`Apiv`) and Shadow Meld (`Ashm`/`Ahid`) have dedicated saved state; Sorceress Invisibility/Wind Walk and hidden wards retain `RF_HIDDEN`, but only those recognized invisibility states participate in this visibility policy. Snapshot customization clears `RF_HIDDEN` only for a viewer who is allowed to see that invisible entity, leaving the authoritative entity flag untouched. This deliberately avoids treating cargo, mine workers, revival/training placeholders, and other non-invisibility uses of `RF_HIDDEN` as revealable. The same viewer-specific predicate gates selection, automatic hostile acquisition, attack continuation, and unit-target spell validation. Far Sight's saved timed thinker and passive detector abilities contribute true sight through the shared query.

`IsUnitHidden` follows the same split: it is true for `RF_HIDDEN` only when `S_UnitUsesInvisibilityRenderFlag` says
the flag is not invisibility (`api_unit.h`). 1.29.2 answers false for a Footman under Invisibility and for a
Blademaster in Wind Walk, true after `ShowUnit(u, false)` and for a unit loaded into a Zeppelin
(`tools/parity/probes/unit-stealth-cargo.j`, #1686). Test: `wc3_hidden_not_invisible.*`.

Its questions are ordered cheapest first, and every one only reads. When the viewer sees the cell (or sees all units), the answer is
"not invisible to this viewer"; only a fogged unit asks the Faerie Fire scan (`G_FowFaerieFireRevealsUnit`) and then whether it is
hidden. Snapshot building asks this about every edict for every client, and three times per human player with the replay recorder's
two views, so asking Faerie Fire first cost a status scan per visible unit (#1269; `wc3_snapshot_visibility.*` counts the scans).

### Shadowcast visibility cache

When blockers are present, `G_FowRevealCircle()` caches the shadowcast-visible
cell list by source cell, quantized sight radius, and blocker generation. Sources
that remain in the same fog cell can replay those cells without repeating the
recursive shadowcast. A blocker rebuild changes the generation, and map FOW
shutdown clears the cache. The LRU cache is bounded to 256 entries and 262,144
cell indices (1 MiB), with 8 bytes of capture scratch per FOW cell;
allocation failure falls back to the normal shadowcast. The blocker rim is
still evaluated each update because it depends on the combined visible grid
from all current sources. `wc3_perf_log 1` reports cache hits and misses for
live workloads.

The client receives current and explored fog as separate planes, so world fog and minimap fog consume the same authoritative state while the minimap camera box continues to derive from camera state independently.

The WC3 model renderer applies gameplay fog after the shaded/unshaded material branch. This is required for unshaded doodad and model layers: their lighting bypass must not bypass fog of war. A zero fog texture sample discards the fragment, hiding it in unexplored terrain; nonzero samples attenuate its RGB according to the fog texture. Entities authored with `RF_NO_FOGOFWAR` use the renderer's white fog texture and remain unaffected by this mask. The fog sampler is declared third in the model shader, so the shader loader assigns it texture unit 2, where the world frame binds the fog texture; no explicit sampler assignment is needed.

Day/night sight-radius selection consumes the server-owned clock documented in [time-of-day.md](time-of-day.md); fog must not derive a
second clock from `level.time`.

### Night Elf Ultravision (`Reuv`)

A completed Ultravision research (at the Hunter's Hall, or granted via `SetPlayerTechResearched`
/ the Ultravision glyph) makes eligible **units** retain at least their authored daytime sight
radius at night. The existing sight calculation uses the owner's researched level and the unit's
`UnitBalance.upgrades` (`Upgrades Used`) list containing `Reuv`; it excludes authored structures,
including uprooted Ancients. Units without that upgrade, and other players' units, keep their
normal night sight. A custom unit may opt in through the same upgrade list. The daytime radius is
unchanged, and an authored night radius larger than the day radius is never reduced.

There is no second cached vision stat: the next normal `G_FowUpdate()` incorporates research
completion, JASS grants/revocation, ownership changes and new units. Its existing owner, alliance
and `UnitShareVision` viewer masks propagate the improved sight without awarding the research to
allies. Terrain blockers, current-versus-explored fog, and invisibility/detection continue to use
the existing paths: Ultravision is **not** true sight and does not reveal invisible enemies.

## Asking the fog from JASS

`tools/parity/probes/spawn-sight.j` on Lost Temple samples the ground in the same callback
and one second later (#1136). In 1.29.2 both `CreateUnit` at midnight and `CreateUnitAtLoc`
at noon reveal the Peasant's position and the next four samples east at 128-unit intervals.
Player 2 receives Player 0's shared sight immediately. Player 1 stays masked. Only creation
adds this sight synchronously, at the final placement. Moving, transferring, removing,
hiding or showing the unit leaves that callback's previous ground sight intact. The regular
fog pass replaces it. The separate `IsUnitVisible` result for neutral viewers does not grant
them ground sight.

`G_FowUpdate` maintains terrain sight for all 24 playable slots. A player can receive shared
vision even if the map has no start position for that slot. `client_connected` controls network
deltas independently. The four neutral players receive no ordinary terrain sight.

Pack `tools/parity/probes/terrain-viewers.j` onto `(4)LostTemple.w3m` and run
`python3 tools/oww.py retail MAP --fullscreen --result viewers.txt` (#1143). Each pair gives
the start and destination a second after each action. M, V and F mean masked, visible and fogged.

| Action | Player 0 | Computer 1 | Absent ally 2 | Each neutral |
| --- | --- | --- | --- | --- |
| Before creation | MM | MM | MM | MM |
| Player 0 creates a Peasant | VM | MM | VM | MM |
| Move to the destination | FV | MM | FV | MM |
| Transfer to 1 | FF | MV | FF | MM |
| Remove the Peasant | FF | MF | FF | MM |
| Give each neutral a Peasant at the start | FF | MF | FF | MM |

Slot 5 is the fourth group, between slot 2 and the neutrals. It reads MM for those six
samples. Giving it a Peasant at the destination and sharing with player 0 changes its pair
to MV and player 0's to FV. No connection is needed at either end of a shared sight grant.

For a unit hidden by `ShowUnit`, `IsUnitVisible` reads the viewer's terrain visibility at the unit's origin
(#2451). The unit remains hidden from rendering and targeting. Stealth still uses detection.

`IsUnitVisible` has a special case for the four neutral viewers (#1117). Pack
`tools/parity/probes/neutral-sight.j` onto `(4)LostTemple.w3m` and run
`python3 tools/oww.py retail MAP --fullscreen --size 800x600 --result neutral-grid.txt`.
The first bit is the Forest Troll Berserker's sleep state. Each group that follows gives
unit visibility for a near and a distant Peasant, then terrain visibility at the same two
points. The groups are for players 0, 1, 2 and 24 through 27.

In 1.29.2 all neutral groups read `1100` from creation through sleep, waking, transfer to
slot 25, removal of the only Troll and hiding the distant Peasant with `ShowUnit`.
The owner's `1111` becomes `1010` on hiding. Players 1 and 2 read `0000` throughout.
This exception belongs to the unit query. It gives no terrain sight or combat orders.

`IsVisibleToPlayer`, `IsFoggedToPlayer`, `IsMaskedToPlayer` and their `IsLocation*` forms read
`G_FowPointState` (`games/warcraft-3/game/world/g_fow.c`), which gives each point exactly one `WC3_FOG_STATE_*` for a
player:

- **Visible**: the cell is in the player's current sight; or the point is known and `FogEnable(false)` is on.
- **Fogged**: the point is known and out of sight with fog on.
- **Masked**: the point is not known.

A point is **known** once explored or while `FogMaskEnable(false)` is on. `FogEnable(false)` alone leaves
never-explored ground masked. A point outside the fog grid is never explored, though `G_FowWorldToCellX` clamps
such a point to the edge cell for every other caller. The dark mask (`masked_area_are_partially_visible`) only
changes the picture: Lost Temple sets it and still answered masked. Fog flags are per client
(`RDF_NOFOG`, `RDF_NOFOGMASK`); a player with no client reads its grid alone.

Measured in 1.29.2 on Lost Temple with `tools/parity/probes/fog-state-natives.j` (issue #762). One footman sat at
(0, 0); F = (2000, 2000) was never seen, and O was 1000 past `GetWorldBounds()`. Each cell gives
visible/fogged/masked; the `IsLocation*` forms agreed every time.

| Step | F | Footman's point | O |
| --- | --- | --- | --- |
| start | masked | visible | masked |
| `FogMaskEnable(false)` | fogged | visible | fogged |
| mask on, `FogEnable(false)` | masked | visible | masked |
| both off | visible | visible | visible |
| both on | masked | visible | masked |
| a VISIBLE fog modifier over F | visible | visible | masked |
| modifier stopped and destroyed | fogged | visible | masked |
| explored, `FogMaskEnable(false)` | fogged | visible | fogged |
| explored, mask on, `FogEnable(false)` | visible | visible | masked |

```bash
D=$(cat .wc3data)
build/bin/maptool -script "$D/Maps/(4)LostTemple.w3m" -data "$D/War3.mpq" -data "$D/War3x.mpq" -j tools/parity/probes/fog-state-natives.j -save fog-state-natives.w3x
python3 tools/oww.py retail fog-state-natives.w3x --result fog-state-natives.txt --timeout 180
grep -o 'PR [^"]*' build/retail/fog-state-natives.txt
```

The probe's own `main` sets no camera bounds, so `bj_mapInitialPlayableArea` is only 512 by 256 there: place
probe points by coordinates or `GetWorldBounds()`, not by the playable area. Test:
`games/warcraft-3/game/tests/t_fog_state_natives.c`.

## FogEnable, FogMaskEnable, afterUnits, and MAP_FOG_HIDE_TERRAIN (1.29.2 measured, #2794)

Measured in 1.29.2 on a flat 64×64 TFT map (`maptool -newmap`) with `war3map.w3i` `0x0010` set and on a copy with
`0x0010` cleared, keeping the left half explored (fogged) and the right half never-explored (masked) with enemy
Footmen, enemy Barracks, a Neutral Hostile Ogre and Neutral Passive Goblin Laboratories:

| Setting | Explored half (terrain, minimap, enemy units) | Never-explored half (terrain, minimap, enemy units) | `IsUnitVisible` / `IsUnitFogged` / `IsUnitMasked` (left / right) |
| --- | --- | --- | --- |
| `FogEnable(true)`, `FogMaskEnable(true)` | fogged; enemy unit hidden | masked (dark if `0x0010`, else black); enemy/creep hidden | `010` / `001` |
| `FogEnable(true)`, `FogMaskEnable(false)` | fogged; enemy unit hidden | drawn as fogged; enemy/creep hidden | `010` / `010` |
| `FogEnable(false)`, `FogMaskEnable(true)` | fully lit; enemy unit visible | **still masked** (dark or black) on 3D & minimap; enemy/creep hidden | `100` / `001` |
| `FogEnable(false)`, `FogMaskEnable(false)` | fully lit; enemy unit visible | fully lit on 3D & minimap; enemy/creep visible | `100` / `100` |

- **`FogEnable(false)` without `FogMaskEnable(false)`:** Retail clears fog only on explored ground. Never-explored
  terrain, models, minimap cells, and enemy/neutral units stay masked. Open Work Work previously returned `TEX_WHITE`
  from `R_GetFogOfWarTexture` / `R_SelectMinimapFogTexture` and exposed all units via `G_FowPlayerSeesUnits` on
  `RDF_NOFOG` alone. `R_FogMaskMode` now distinguishes `R_FOG_MASK_BLACK_NOFOG` (3) and `R_FOG_MASK_DARK_NOFOG` (4),
  skipping the fog texture only when both `RDF_NOFOG` and `RDF_NOFOGMASK` are set (`RDF_NOMINIMAPFOG` still clears
  the minimap alone for `iseedeadpeople`), and `G_FowPointIsVisible` / `G_FowPlayerCanHoverEntity` /
  `G_FowPlayerCanSeeEntity` read the explored plane when `RDF_NOFOG` is active without `RDF_NOFOGMASK`.
- **`IsUnitFogged` and `IsUnitMasked`:** Implemented in `api_unit.h` (previously stubbed to `false`) to match the
  non-visible unit's terrain fog state, while returning `false` for visible units and neutral viewers.
- **Modifier `afterUnits` (`CreateFogModifierRect`/`Radius`/`RadiusLoc`):** Measured in 1.29.2 with a `FOGGED` or
  `MASKED` modifier over Player 0's own Footman: `afterUnits = false` (which `CreateFogModifierRectBJ` and
  `CreateFogModifierRadiusLocBJ` pass) applies before unit sight so own/allied units still illuminate the area, while
  `afterUnits = true` applies after unit sight and suppresses unit sight. `G_FowUpdate` now runs `after_units == false`
  modifiers before `G_FowScanSources` and `after_units == true` modifiers after `G_FowApplySpecialReveals`.
- **`MAP_FOG_HIDE_TERRAIN` and `SetMapFlag` in `config()` vs. `main()`:** Measured in 1.29.2:
  - `SetMapFlag(MAP_FOG_ALWAYS_VISIBLE, true)` in `config()` starts the map with `IsFogEnabled() == false` and
    `IsFogMaskEnabled() == false`; calling `SetMapFlag` in `main()` or later does not change live fog.
  - `SetMapFlag(MAP_FOG_HIDE_TERRAIN, true)` in `config()` (or Lobby Visibility: Hide Terrain) disables the `0x0010`
    dark mask (`G_FowDarkMask()` returns `false`), hiding unexplored terrain, neutral buildings and minimap markers.
  - `G_RunMapConfig` resolves `config` via `jass_hasfunction(level.vm, "config")` instead of literal
    `strstr(..., "function config")` so tabbed/spaced headers in custom maps still run `config()` and
    `G_GameOptionsAfterConfig()`.
- Tests: `games/warcraft-3/game/tests/t_fog_visibility_parity.c`, `tests/test_renderer_fog_dark_mask.c`,
  `tests/test_renderer_fow.c`.

## Known Gaps

This change intentionally does not alter unrelated compatibility areas that need broader evidence:

- `FogEnable` / `FogMaskEnable` keep their global behavior; how `FogMaskEnable(false)` and the map's dark mask
  combine is in [the black mask and the dark mask](#the-black-mask-and-the-dark-mask).
- Ghost/Ghost Visible are not yet normalized into the player-aware invisibility path. Shadow Meld now uses dedicated unit state with the same owner/shared-vision/detector visibility query as Permanent Invisibility, Sorceress Invisibility, Wind Walk, and explicitly hidden ward mechanics.
- `FOW_CELL_SIZE` is unchanged.
- Camera Z-offset native parity is separate from fog-state handling.

## Verification

The WC3 API tests cover:

- all three direct fog states through rect/radius/radius-location natives;
- `useSharedVision` propagation;
- per-unit `UnitShareVision` recipient isolation, revocation, idempotence, and save persistence;
- a same-turn `VISIBLE` start/stop still recording exploration;
- a temporary `VISIBLE` modifier falling back to `FOGGED`;
- active `FOGGED` and `MASKED` modifiers;
- Far Sight true sight and player-local Permanent Invisibility visibility are covered by the spell/ward regression suite.

Runtime campaign validation should additionally check that a camera-only pan into unexplored terrain remains masked and that a
cinematic reveal can show a remote area without coupling camera movement to fog mutation.

The headless renderer model suite also checks that the generated fragment shader applies fog after the unshaded lighting branch,
discards zero fog samples, and that the fog sampler resolves to texture unit 2 for both regular and instanced model programs.
