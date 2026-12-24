# Scripted Doodad Animation

## Contract

Warcraft III doodads are map scenery rather than JASS handles.  Scripts control them by type and area through:

```text
SetDoodadAnimation(x, y, radius, doodadID, nearestOnly, animName, animRandom)
SetDoodadAnimationRect(rect, doodadID, animName, animRandom)
```

The map's `war3map.doo` placement owns each doodad's type, position, variation, scale and facing. Open Work Work represents those placements as `SVF_STATIC_SCENERY` edicts. The `data.Doodads` row comes from `Doodads\Doodads.slk` **plus map-local `war3map.w3d` edits and custom IDs** when present. Original-object edits are applied before custom IDs inherit their parent rows; the original global SLK data is not mutated.

Changing a doodad animation is presentation state only.  It does not turn the doodad into a destructable and does not change its pathing footprint.

## Map placement height

Ordinary nonfloating doodads with `W3_PLACE_FIXED_Z` (bit 4 of the `war3map.doo` flags) use the
record's absolute Z. Without the bit, map spawn takes Z from `CM_GetHeightAtPoint` at the placement
XY. That query reads the ground under water. `G_SpawnEntities` applies this rule to known doodad
rows before spawning them. Floating doodads retain their record Z. Special terrain doodads use their
own footprint and terrain path, and destructables such as bridges have a separate spawn path.

The #1943 probe used `D000` inherited from `YOtf` with the stock Forcewall model. It placed the same
three record heights (−128, 0, +128) on dry ground at 0, raised ground at 128, and a bed at −192 under
a water surface at 6.4. The retail rows with flags 2 followed the ground. Flags 6 and scripted effects
with explicit Z kept the three authored heights. A wheelbarrow at record Z 160 followed the ground
with flags 2 and kept 160 with flags 6. Static effects at Z 128, 256 and 384 served as screen-space
height references. `wc3_doodad_placement_height.*` tests the map spawn path.

## Runtime Flow

```text
JASS SetDoodadAnimation*
    -> match map doodads by rawcode and radius/rect
    -> resolve requested sequence from the registered MDX model
    -> assign the sequence and begin at its authored first frame, set EF_FRAME_CLOCK
    -> advance it through the normal server animation clock
    -> looping sequence, or any stand: draw the next variant (animRandom) and begin at its first frame
    -> other non-looping sequence: hold the authored final frame, clear EF_FRAME_CLOCK and stop spawning new PRE2 particles (existing particles drain normally)
    -> renderer: an EF_FRAME_CLOCK doodad's frame advances at render rate between two snapshots
```

`animRandom=false` keeps the model's first matching sequence. `animRandom=true` draws one of its
[numbered variants](unit-animation-properties.md#numbered-variants) by rarity, anew for every loop, and so does the stand of
a doodad placed on the map: a geyser's "Stand 2" (rarity 2) bursts in one stand of five (#2977). Ours repeated the first.

## Stands replay

1.29.2 replays a doodad's stand when it ends, also when its MDX marks the sequence non-looping (`G_DoodadAnimationEnd`
returns before the hold for any sequence whose primary tag is `stand`). Two measured cases:

- Undead07's `YZef` Energy Field (`Stand` 267..567, non-looping) stays up.
- Tree Tag 6.94's four `YOlb` Lightning Bolts (`Doodads\Cinematic\Lightningbolt`) keep flashing at the obelisks. Both
  stands are non-looping and 300 ms long (`Stand` 333..633, `Stand Alternate` 833..1133), and all three material
  layers' `KMTA` alpha reaches 0 on the last frame, so holding that frame showed one flash and then nothing.

Other sequences, including one-shot `Death` animations, still hold their last frame; this keeps the Prologue01
banner's terminal Death pose. 22 stock doodads have a non-looping stand, among them `ZWbg`/`IWbg` bubble geysers
(`Stand` 136667..144667), `JZif`, `ZZcd` and the `stand hit` sequences of `BPtw`, `GPsh` and the `YP*` props. Only
`YZef` and `YOlb` are measured against retail; the rest follow the same primary-tag rule. To list them, extract each
`Doodads\Doodads.slk` model and read `SEQS` (name, interval, flags bit 0 = non-looping).

## Render-rate frames

The server advances `s.frame` once per tick, 100 ms of game time, and the renderer draws between the two latest
samples. That sampled a 300 ms stand at three points: Tree Tag's `YOlb` bolt went 333, 433, 533 and back to 333,
its layer alpha (read at the newer sample alone) sat on the transparent first frame for a whole tick of every three,
and the pose lerped backwards from 533 to 333. 1.29.2 shows the bolt in every frame (#1317).

1.29.2 plays animations every rendered frame, so the game marks a running doodad with `EF_FRAME_CLOCK` and the renderer
advances its frame between the samples (owner decision, 2026-12-14). The server stays authoritative for which
sequence plays, when it starts or changes and when it holds:

| Owner | Does |
|---|---|
| `G_DoodadSetAnimation` (spawn's Stand, `SetDoodadAnimation*`) | sets `EF_FRAME_CLOCK` with the sequence |
| `G_DoodadAnimationEnd` | clears it when a non-looping sequence holds its last frame (a stand replays and keeps it) |
| client `V_AddClientEntity` | copies it to `RF_FRAME_CLOCK`, as every other `EF_` bit |
| client `CL_AddEntities` | puts a clock entity on the moving list, so `CL_UpdateMovingEntity` copies both samples back every frame: the scene entity is reused between snapshots and the renderer writes the drawn frame into it |
| `R_AdvanceFrameClocks` (`games/warcraft-3/renderer/mdx/r_mdx_clock.c`) | when both samples lie in one MDX sequence, draws `oldframe + lerpfrac * step`, the step forward across the loop when the newer sample is smaller; writes it to `frame` and `oldframe` so every track reads one frame |

- **Pure interpolation of two samples**, so pause (the scene is not rebuilt, and a second render of the same frames
  stays put), game speed (`lerpfrac` is scaled by `CS_TICK_MSEC`), save/load (the bit rides the raw edict record, save
  220) and a late-joining LAN client (a first snapshot has `prev == current`) need nothing more. No new field: the
  speed is in the samples.
- **Samples in two sequences** (a script changed the animation) are drawn as before, the poses lerped by value.
- **`MDLX_FrameHeld`** replaces the renderer's `oldframe == frame` "held" test: an `RF_FRAME_CLOCK` entity is never
  held, so particles and ribbons keep emitting although both frames are equal.
- **Doodads only.** Units, effects and destructables keep the sampled frames: their orders restart and blend
  sequences mid-play, where a step back inside one sequence is a restart, not a loop, and their long sequences
  interpolate well enough by pose. A script that restarts the very sequence a doodad already plays is drawn as running
  forward to the end and over the loop within one 100 ms tick instead of cutting to the start.
- **Known limit:** the server's wrap drops the overshoot (`M_MoveFrame` resets to `interval[0]`), so a sequence that
  is not a multiple of 100 ms loops in whole ticks (250 ms plays in 300 ms) and the last stretch of each loop is drawn
  slower. The `YOlb` stand is exactly 300 ms.

Tests: `frame_clock.*` (`tools/oww.py test renderer-model 'frame_clock.*'`), `wc3_doodad_frame_clock.*` and
`net.entity_delta_carries_the_frame_clock_flag_on_and_off` and
`client_entities.a_frame_clock_entity_gets_its_two_samples_every_frame`. In a game, a probe copy of a stock map with
three `YOlb` placed by the editor's [scripted control](../../editor/scripted-control.md) (`ed_choose YOlb`,
`ed_place x y`, `ed_save`) shows the bolt in a burst of `screenshot N` shots spread over the tick; a plain
`screenshot` lands right as a snapshot arrives (`lerpfrac` near 0) and biases a burst towards one phase.

The special animation names `show` and `hide` toggle doodad presentation without changing pathing.  The retail `soundon`/`soundoff` special names are still outside the current doodad-audio implementation.

## Prologue01 Banner Behavior

The original `Prologue01` map does **not** kill or animate the `ncp3` Circle of Power unit when a tutorial waypoint is reached.  Its completion trigger runs the abort action, which contains:

```jass
call SetDoodadAnimationRectBJ( "death", 'LOo2', gg_rct_Spot01 )
call SetUnitColor( udg_Circle01, GetPlayerColor(Player(PLAYER_NEUTRAL_PASSIVE)) )
```

`LOo2` is the separate banner/flag doodad placed in the middle of the Circle of Power.  Its authored `Death` sequence removes the banner and emits the smoke puff seen in retail.  The Circle unit remains and is recoloured independently.

The Circle's completed appearance is a separate `SetUnitColor` operation. Prologue01 initializes each checkpoint Circle as `PLAYER_COLOR_LIGHT_GRAY`, then changes it to the neutral-passive player's color after the banner Death animation starts. The Circle remains owned by its original map player; only the MDX replaceable team-color presentation changes.

The same pattern is used for the later tutorial waypoint banners and the final objective (`gg_rct_SpotVictory`).

This distinction matters when debugging the scene: `CircleOfPower.mdx` animation traces cannot observe the banner transition because the transition belongs to the `LOo2` doodad model.

Doodad model lookup uses both `dir` and `file` for RoC rows whose `file` is a short name: `dir\file\file.mdx` (for example `Doodads\LordaeronSummer\Plants\Wheat\Wheat.mdx`). Rows whose `file` already contains a path use that path directly. A numeric variation suffix is considered only when `numVar > 1`; when that suffixed asset is absent, lookup falls back to the unsuffixed base model. The earlier file-only resolver produced bare names such as `Wheat.mdx` and empty models on RoC maps.

## Verification

Automated coverage should verify:

- rectangle filtering changes only matching doodad rawcodes inside the rect;
- `nearestOnly` changes one nearest matching doodad inside the radius;
- `show`/`hide` are presentation-only;
- non-looping sequences hold their final authored frame, except stands, which replay;
- looping sequences wrap to their authored start;
- a running doodad carries `EF_FRAME_CLOCK` and a held one does not.

Runtime verification for `Maps\Campaign\Prologue01.w3m` is to reach `gg_rct_Spot01`: the centre banner should play its death transition and smoke, while the Circle of Power ground marker remains.

## Custom Doodads and Rexxar Zone Boundaries

`war3map.w3d` is a separate doodad **object-data** file, not the `war3map.doo`
placement list and not `war3map.w3b` (destructables). Its modification records
use the simple field/type/value layout followed by a four-byte end marker, as
in `war3map.w3b`; they do not include the level/data-pointer integers used by
`war3map.w3a`. The game reads both original and custom rows, resolves the
`dfil` (model file) and
`dvar` (model variation count) changes through map-local typed rows, and then
spawns each placed doodad using the already-existing MDX model pipeline.

The extracted Rexxar campaign map report identifies custom IDs `D00E` and
`D001` derived from `LOfl`, with a `dfil` override pointing at
`Doodads\Dungeon\Props\Forcewall\Forcewall.mdl`. This is **map data**, not a
hardcoded type-to-asset mapping. `.mdl` and `.mdx` model suffixes resolve to
the renderer's `.mdx` filename. If the selected model is missing from the
active game archives/imports, adding a custom ID will not supply the missing
asset; check mounted archives before treating that as a rendering defect.

For special terrain doodads, the renderer separately resolves `pathTex` from
`Doodads.slk` and map-local `war3map.w3d` edits to find the footprint that
suppresses generated cliff faces across the full footprint and fits each model vertex to W3E height.
See [special terrain geometry](terrain-tiles-and-water.md#special-terrain-doodad-geometry-630).
A custom ID may inherit through another
map-local custom ID before reaching a stock doodad row. The renderer follows
that parent chain and bounds traversal by the number of map-local rows, so
cyclic object data fails lookup instead of hanging map registration.
Cave materials may select separate cliff and overlay UV channels. See
[cave material UV channels](terrain-tiles-and-water.md#cave-material-uv-channels-630)
for the `UVAS`/`UVBS` contract and regression coverage.
The renderer's bounded reader uses the same simple W3D modification layout as
the game parser: field ID, type, value, trailing object ID. The local OrcX01
version-1 data puts `PathTextures\4x4SimpleSolid.tga` immediately after `dptx`
and its string type. Reading two nonexistent level/data-pointer words used to
strip the first eight bytes of that path. Empty strings are valid explicit
path overrides; the minimum modification width is 13 bytes. Tests cover a
stock-shaped path record, an empty path followed by a scalar modification,
unaligned fields, and every truncated prefix of the latter record.

Run `make test-renderer-model` for these parser and
cutout checks. The cutout test installs its own memory imports so filtered
`build/bin/test_renderer_model 'wc3_terrain.*'` runs are independent of model
test order.

OrcX01's Forcewall MDX has no geoset vertices: its appearance comes from two
`PRE2` particle emitters using `Textures\Clouds8x8ModBlight.blp` and
`Textures\ForceField.blp`. The renderer queues PRE2 particles through
`MDLX_RenderParticleEmitters`. `MDX_CalculateBounds` normally rebuilds bounds
from geoset vertices, which collapses a particle-only model to a zero-size box
and can cull its plume when the emitter anchor is outside the view. For models
without vertices, preserve the authored `MODL` box and derive a conservative
sphere radius from its half-extents when the authored radius is zero. This lets
both the entity culler and MDX culler retain particle-only models.

The original zone transition itself is **not** activated by the doodad model.
Its JASS script polls tripwire rectangles and queues a fade/transition; this
visual path is separate from the script and the SaveGame/ChangeLevel pipeline.
The normal W3I/WTS destination loading UI and JASS-controlled camera fades
already have independent owners, so no Rexxar-specific client code is required.

Only `dfil` and `dvar` W3D fields are applied by this initial support. Other
object-editor doodad overrides (including per-variation tint, pathing, and
render flags) still require an evidence-driven extension. Forcewall particle
textures and authored bounds are confirmed in the base `War3.mpq`; other
effects still require inspection of their own model data.

### Validation

- A `.w3d` custom ID with `dfil` must render its custom MDX rather than fall
  through to a missing stock-SLK row.
- A custom row inherits base doodad fields, including `walkable` and `numVar`.
- Original-object edits affect derived custom rows but not the global SLK.
- A per-map overlay is discarded on map replacement; absent `war3map.w3d`
  leaves standard doodad resolution unchanged.
- A model with `dvar > 1` probes the authored numbered MDX variant and falls
  back to the unsuffixed model if that variant is absent.
- On an actual Rexxar map, compare Forcewall geometry/animation and loading
  presentation with retail, and validate tripwire JASS separately.
