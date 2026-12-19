# Warcraft III MDX Event Objects

For main-menu camera passes and the meteor/transparent-layer regression history, see
[main-menu rendering](main-menu-rendering.md).

Warcraft III MDX `EVTS` records are renderer-owned presentation events.  They
fire when an animation crosses an authored event key; gameplay simulation does
not need a network entity for the child presentation they create.

## Contract

An event object's first three name characters select its event family.  Classic
Warcraft data leaves the fourth character as a separator and uses the remainder
as the row key.  For example:

```text
SPNxSomeSpawn
    ^^^^^^^^^ row key in Splats\SpawnData.slk
```

`MDLX_EventObjectId()` owns that parsing and trims padding from the row key.
`MDLX_EventKeyCrossed()` owns sequence/global-sequence timing, including wraps.
`R_UpdateEntityPresentation()` consumes those events before world-entity
frustum culling, but only for client-visible entities and only in the color
pass.  The shadow-map pass must not play sounds or create duplicate children.
Entity-camera scenes keep their event clocks separately from game edict numbers
and initialize reused table slots completely. Releasing a middle instance compacts
the table by copying its last entry; the next allocation must zero that old tail
before assigning the new identity, or cameras share particles and inherit an old
event clock. Regression coverage lives in `renderer_view.entity_camera_particle_scenes_follow_instance_lifecycle`
and `renderer_game.reused_camera_event_slot_starts_with_fresh_clock`.

Entity-camera scenes keep their event clocks separately from game edict numbers
and draw retained `SPN` children in the source model's camera view. Each live
camera entity supplies a stable, unique `renderEntity_t.instance_id`; that key
is independent of both the model and the synthetic entity number, so two
instances of one model do not share an event clock or retained child. Replacing
an instance ID's model clears that instance's retained children. Camera event
clocks grow to accommodate each distinct live presentation ID. Owners release
an ID when its presentation instance is destroyed; release also removes retained
`SPN` children and the retained particle scene for that instance. Map registration
and renderer shutdown clear any remaining clocks and particle scenes. FDF frame
slots receive generated IDs and release them when templates are cleared, so
recycled frame addresses cannot resume stale event clocks. Glue and campaign
backgrounds release their static IDs when their presentation is reset. Isolated
camera particles are stored per instance, so concurrently rendered menu scenes
cannot share particles or advance one another's particle time. Retained particle
scenes are invalidated when an instance keeps its ID but changes model or entity
generation; persistent scenes also require paired allocation/free imports and a
nonzero instance ID. UI entities use
synthetic numbers, so sharing the
edict-indexed clock can reseed an event on every frame; omitting the camera
child pass makes one-frame effects such as the main-menu Infernal meteor
disappear immediately after spawning. Persistent layout portraits use stable IDs
derived from layer and frame number and release those IDs when an empty layer
packet clears the layout; ordinary packet replacement preserves the clocks.
Transient window portraits use a per-window namespace and release it when the
window is replaced or closed.

Particle sprite UVs use the BLP top-down row convention. The billboard quad maps
its top edge to V=1, so the selected atlas cell reverses its V endpoints before
upload. This keeps generic MDX and weather particle sprites upright while
leaving authored UV frame selection unchanged.

Current runtime consumers are:

| Prefix | Data source | Behavior |
|---|---|---|
| `SND` | `UI\SoundInfo\AnimLookups.slk` -> `AnimSounds.slk` | Play the authored animation sound at the animated event node. |
| `SPN` | `Splats\SpawnData.slk` | Spawn the row's `Model` at the animated event-node transform and play sequence 0 once. |
| `SPL` | `Splats\SplatData.slk` | Create a renderer-owned terrain splat at the animated event-node position, using the authored texture-atlas life/decay ranges and colour phases. |
| `FPT` | `Splats\SplatData.slk` | Use the same SplatData path for footprint event objects; placement comes from the animated event-node transform. |
| `UBR` | `Splats\UberSplatData.slk` | Create a renderer-owned terrain splat at the animated event-node position and apply the authored birth/pause/decay colour phases. |

Entity-camera scenes retain and draw `SPN` children for the owning model instance.
`SPL`, `FPT`, and `UBR` are terrain effects, so an event from an entity-camera
scene does not create a world decal; the renderer emits a bounded diagnostic
instead of allowing a menu or portrait event to leak into the map.

Warsmash uses the same `SPN` lookup chain: `EventObjectEmitterObject` loads
`Splats\SpawnData.slk`, reads the row's `Model`, and `EventObjectSpn` creates an
independent model instance at the event node's world location/rotation/scale,
plays sequence 0, and hides it after that sequence reaches its end:

- <https://github.com/Retera/WarsmashModEngine/blob/main/core/src/com/etheller/warsmash/viewer5/handlers/mdx/EventObjectEmitterObject.java>
- <https://github.com/Retera/WarsmashModEngine/blob/main/core/src/com/etheller/warsmash/viewer5/handlers/mdx/EventObjectSpn.java>

## `SPN` data flow

```text
parent MDX sequence crosses EVTS key
        ↓
MDLX_EventObjectId("SPN")
        ↓
Splats\SpawnData.slk row
        ↓ Model
R_LoadRegisteredModel()
        ↓
MDLX_EventWorldTransform()
        ↓
renderer-owned transient instance
        ↓
sequence 0 from its authored first frame
        ↓
remove when sequence 0 ends
```

The transient snapshots the event-node matrix rather than retaining the parent
entity.  This is required for death events: the source unit may disappear while
the spawned explosion/debris model is still animating.  `SPN` effects therefore
live in a small renderer-only pool and never add `entityState_t`, save-game, or
game-module fields.

`MDLX_EventWorldTransform()` keeps the animated node's rotation/scale basis and
sets its translation to the transformed authored pivot.  This mirrors the MDX
node transform consumed by attachments while ensuring a non-zero event pivot
places the spawned model at the event point rather than at the parent origin.

`SpawnData.slk` rows cache registered model handles lazily.  Map registration
releases those borrowed handles, reloads the table while the map archive is the
priority source, and clears active transients.  That keeps model-cache ownership
with the shared renderer registry and permits map/archive overrides to take
normal filesystem precedence.

If every transient slot is occupied, the oldest active presentation is
replaced.  Event effects are visual-only, so bounded presentation memory is
preferred to growing simulation state.

## Goblin Land Mine consequence

The land-mine regression that motivated this consumer is specific: after
`Death Spell` selection was fixed, the mine's model-owned lingering fire became
visible while the immediate blast remained absent.  OpenWarcraft3 was parsing
that sequence's event objects but discarding every non-`SND` family.  Supporting
Warcraft's standard `SPN`/`SpawnData.slk` child-model contract closes that
renderer gap without adding mine-specific presentation code.  The land-mine
gameplay damage remains `Amnx`; `SPN` is presentation only and must not apply
damage or dispatch gameplay events.

See [Land Mines](land-mines.md) for the gameplay chain.

## `SPL` / `FPT` data flow

Retained SPL/FPT/UBR splats in the same world pass are submitted in original
slot order through the renderer's contiguous splat batch. Only consecutive
texture/shader/blend-compatible triangles merge into one GPU upload/draw; atlas UV
frames and per-effect tint remain independent, and any texture, shader or blend change
flushes first. A lazily loaded splat texture flushes the queued draw before GL
resource registration. Immediate event emission is unchanged; splats cannot
be batched across intervening model draws. See
[WC3 performance](performance.md) for the ARM64 profiling rationale.


`SPL` and `FPT` event objects resolve `Splats\SplatData.slk` in renderer asset scope.  The row supplies `Dir`, `file`, `Rows`, `Columns`, `Scale`, `Lifespan`, `Decay`, the lifespan/decay UV frame ranges, Start/Middle/End RGBA values, and retained `BlendMode`, `Water`, and `Sound` metadata.  The event snapshots the animated event-node world position into the same bounded renderer-only transient pool used by UBR.

The terrain splat renderer accepts an explicit UV rectangle, so a SplatData atlas cell remains terrain-conforming even when the splat crosses tile boundaries and the generated polygons are clipped.  Atlas cells are numbered left-to-right, top-to-bottom from zero.  During `Lifespan`, the consumer advances once from `UVLifespanStart` to `UVLifespanEnd` while interpolating Start -> Middle colour; during `Decay`, it advances once from `UVDecayStart` to `UVDecayEnd` while interpolating Middle -> End colour.

`BlendMode`, the colours and the direction follow [1.29.2](#splats-in-1292). `LifespanRepeat` and `DecayRepeat` are parsed and retained but not yet applied: their exact retail repeat-count/wrap contract remains unverified. Likewise `Water` and `Sound` are preserved but not guessed into renderer/audio behavior. A used row with one of those unsupported non-default fields produces one bounded warning, so the partial presentation contract is not silent. This keeps the implemented subset deterministic and data-driven without approximating the remaining semantics.

When both `Lifespan` and `Decay` are zero, the current approximation draws the
splat on its event frame and retires it immediately. The retail lifetime meaning
of this data shape is not established. Such rows produce one warning per row
and map scope; the one-frame display must not be described as retail behavior.

## Splats in 1.29.2

Measured with `tools/parity/probes/splat-blend.py` and `input-splat-blend.j`, a map with rows of its own in both tables
(#3111). The stains agree within 4 of 255 at noon and at midnight.

| | `SplatData` (`SPL`, `FPT`) | `UberSplatData` (`UBR`) |
|---|---|---|
| `BlendMode` 0 | blended over the ground | blended over the ground |
| `BlendMode` 1 | added to the ground: all demon blood (`DBL0` to `DBS3`, `WDL0` to `WDS1`) | not read; Thunder Clap, Flame Strike and the Demon Gate have 1 and cover the ground |
| `BlendMode` 2, 3, 4 | multiplied, multiplied twice as bright, cut out where alpha is low. No stock row has them; here they warn once and blend | not read |
| Direction | the picture's upper side points the way the model faces, so footprints follow the walker | never turned |
| Colours | the low byte of the number: 256 is 0, 300 is 44, 1 is 1 of 255 | the same. `HFS1`, the first of Flame Strike's two marks, has an alpha of 256 at its height and is never seen |

- The stain of an effect on a unit lies as if the effect faced east. Here that holds for art in a named socket; art on the
  `origin` does not tell the client whose it is, and its stains turn with the unit.
- `BlzSetSpecialEffectYaw` squashes an effect's stain by the cosine of the angle, so from 90 to 270 degrees none is seen.
  This is not copied: the stain stays as it is without the native.
- An ubersplat covers whole ground cells with the edge of its texture stretched out. Stock textures are clear at the edge,
  so only a map's own opaque texture shows it. Here the mark ends at `Scale`.
- 1.29.2 sends no events of a model that the probe's Python code writes from nothing, so the probe renames the splat event
  of Thunder Clap's model. Why is not known.
- `R_GenerateTurnedSplat` (`r_war3map_ground.c`) turns the ground's triangles into the picture's frame, clips them there and
  turns the result back. Turned splats skip the geometry cache.

## `UBR` data flow

`UBR` events resolve `Splats\UberSplatData.slk` in renderer asset scope, so map
archive overrides take the same precedence as `SPN`.  The row supplies `Dir`,
`file`, `Scale`, `BirthTime`, `PauseTime`, `Decay`, and the Start/Middle/End RGBA
values. `BlendMode` and `Sound` are also parsed and retained.  The event snapshots the animated event-node world position into a
bounded renderer-only transient.  Birth interpolates Start -> Middle, Pause
holds Middle, and Decay interpolates Middle -> End.  The renderer uses the same
terrain-conforming splat primitive as existing entity UberSplats; no gameplay
entity or save/network state is created.

The generic splat primitive uses the engine's alpha-blended UberSplat path for
every row, as [1.29.2 does](#splats-in-1292). The optional `Sound` field is not yet
interpreted by this event consumer; the renderer emits one bounded warning for a
used row with it until a verified retail audio contract is implemented.

When `BirthTime`, `PauseTime`, and `Decay` are all zero, the current
approximation draws the UberSplat on its event frame and retires it immediately.
The retail lifetime meaning of this shape is unverified and is reported once
per row and map scope.

## Nested child events

`SPN` children now retain independent previous-frame/render-time event state.
Their own `SND`, `SPN`, `SPL`, `FPT`, and `UBR` keys are dispatched with the child's captured
world transform, so a spawned effect can play its own sound, create another
spawned model, or stamp an UberSplat.  Nested `SPN` creation is capped at four
presentation levels.  The cap is renderer safety only: already-created child
models continue to render, but deeper child creation is suppressed instead of
allowing cyclic custom assets to recurse indefinitely.

## Remaining event-data gaps

The retail archives contain models using all five Classic event families.  Their
current consumers implement the common sound, child-model, terrain-decal, and
UberSplat paths, but this is not full retail parity.  The gaps below distinguish
data that is parsed and retained from behavior that is actually rendered.

### ParticleEmitter1 (`PREM`)

A `PREM` emitter emits whole models. The loader (`ReadParticleEmitter1`) keeps the
record and its `KPEE`, `KPEG`, `KPLN`, `KPLT`, `KPEL`, `KPES` and `KPEV` tracks;
`games/warcraft-3/renderer/mdx/r_mdx_prem.c` emits and draws the particles
(issue #396).

What the stock archives hold (68 emitters in War3.mpq and War3x.mpq, read with a
`mpqtool cat` scan of every `.mdx`):

| Model | Emits | When (`KPEV` window) |
|---|---|---|
| Every flying unit (Gargoyle, Wyvern, Hippogryph, Chimaera, dragons, Bat Rider, Dragonhawk, Wind Serpent, Obsidian Statue) | `Bones1`, `Gutz1`, feathers, rocks | death, about 230 ms |
| Medivh, Druid of the Talon, War Eagle | `FeatherPurple1`, `FeatherPurple`, `Feather1/2` | crow-form death |
| Treant (`Ent.mdx`) | `leaves` | death |
| Voodoo Lounge | `BuildingParticlebeam` | death |
| Lightning Bolt missile | `Lightning2` | its Death (impact) |
| Poison Sting missile | `Smoke1_Green` | Stand (in flight) and Death |
| Revive Demon | `Glow1_red` | Stand |

The contract the renderer follows:

- **Units.** `Latitude` and `Longitude` are radians (stock values reach 3.142,
  a full sphere), `Speed` units per second, `Gravity` units per second squared,
  `LifeSpan` seconds, `EmissionRate` particles per second. PRE2's latitude is in
  degrees; the two are not interchangeable.
- **Axis.** A particle leaves the emitter's world pivot in a random direction of
  the cone of half-angle `Latitude` around the emitter node's local +Z, rotated
  and scaled by the node's world matrix (as PRE2 does), and falls along world -Z.
  Its position is closed-form from its birth: `org + vel*t - g*t²/2 ẑ`.
- **Model.** The path names the art tool's `.MDL`; the archive holds the `.mdx`
  of the same stem. `MDLX_ModelParticlePath` swaps the extension itself:
  `R_LoadModel`'s own `.mdl` retry strips a trailing digit first and would load
  `FeatherPurple.mdx` for `FeatherPurple1.MDL`. The model plays its first
  sequence from birth (looping unless flagged non-looping), stands upright,
  turned by a random angle about world Z, at the emitter's scale. Stock particle
  models are mostly PRE2 emitters themselves (`Feather1.mdx` has no geoset), so
  the feathers are PRE2 particles of a moving PREM model.
- **When.** Emission runs from `MDLX_RenderParticleEmitters` in the solid pass,
  behind the same holds as PRE2 (paused construction, finished one-shot
  animations), only while `KPEV` is above zero, with a per-emitter accumulator.
  The particles are drawn with the world's SPN children in the solid and alpha
  passes and cleared with them at a map change.

Still not done:

- `Longitude` is parsed and unused; its retail meaning is unknown.
- `EmitterUsesTGA` with a texture path logs once and emits nothing. No stock
  model has one: the three stock emitters flagged TGA (`ReviveDemon`, both
  Poison Sting emitters) name an `.MDL`, and the renderer emits that model.
- Portraits, HUD models and entity-camera scenes do not emit, because they do
  not draw world children; particle models do not emit `PREM` particles
  themselves (none in stock data has one).
- The pool holds 512 particles and reuses the oldest. Each emitted model keeps
  one registry reference until shutdown.
- Not yet compared frame by frame with a retail 1.29.2 capture.

### `SPL` / `FPT` SplatData fields

`SPL` and `FPT` currently use atlas frames and Start/Middle/End colors for one
life phase followed by one decay phase. `LifespanRepeat` and `DecayRepeat`
are parsed but not applied; retail repeat-count and frame-wrap behavior remains
unknown. `Water` and `Sound` are also parsed, but this event path does not
implement their water-surface or audio behavior. Non-default values on a used
row produce one bounded warning rather than being presented as supported.

### `UBR` UberSplatData fields

The event path applies `Scale`, `BirthTime`, `PauseTime`, `Decay`, and the
Start/Middle/End colors through the renderer's existing alpha-blended terrain
splat primitive. `Sound` is parsed but not interpreted by this consumer; a row
with one produces one bounded warning, and its behavior remains unverified.

### Event families and dispatch limits

The `SND`, `SPN`, `SPL`, `FPT`, and `UBR` prefixes all have consumers, but
unknown event prefixes are skipped after one warning per prefix and map scope.
Missing event rows/models and nesting-limit hits are also warned once per event
key and map scope. A fixed warning cache suppresses further distinct warnings
after capacity is reached and emits one cache-full warning. Nested child models
dispatch these same families only up to the renderer's four-level `SPN` nesting
limit. Events from deeper children are suppressed for safety. This is a renderer
limit, not a verified Warcraft limit.

The renderer event clock also includes a client-local entity incarnation value.
Observed entity remove/re-add transitions seed a fresh event clock even when the
reused edict slot resolves to the same model. This value is presentation-only;
it is not in snapshots, saves, or the wire protocol.

The `EVTS` chunk and its key records are parsed. This commit did not introduce
that base parser; it extended runtime dispatch to additional event families and
added the separate `PREM` record parser, which
[ParticleEmitter1](#particleemitter1-prem) emission now consumes.

## Verification

Headless renderer tests cover:

- `PREM` emission (`tests/test_renderer_prem.c`, `tools/oww.py test renderer-model 'renderer_prem.*'`): hidden
  `KPEV` emits nothing, the rate over a frame, the world pivot, the local +Z axis through a rotated entity, speed,
  gravity, life, and the `.MDL` to `.mdx` path;
- sequence and global-sequence event-key crossing;
- `SPN` event-name row-key extraction and padding trim;
- event-node pivot placement in the captured world transform;
- `SPL` atlas-cell selection, event-node placement, and life/decay colour phases;
- `FPT` row-key parsing through the shared SplatData path;
- `UBR` event placement and birth/pause/decay lifetime;
- nested renderer-child event dispatch uses the child transform and independent event state;

`games/warcraft-3/tests/resources-src/Splats/SpawnData.slk` supplies a minimal
`TestSpawn` row pointing at the generated `TestUI\Models\quad_sprite.mdx`
fixture so the test archive contains the same canonical table path as retail.

The remaining property is visual output of the spawned child model.  The
headless renderer suite cannot prove framebuffer appearance; the bounded manual
regression is a stock Goblin Land Mine detonation, where `Death Spell` should
show both the immediate spawned explosion and its model-authored lingering fire.
