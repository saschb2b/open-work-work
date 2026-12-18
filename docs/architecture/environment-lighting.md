# Environment Lighting

## Contract

The renderer consumes **evaluated** scene lights, not a title's authored source.

`ENVIRONLIGHT` in `common/shared.h` is the semantic sample: direction (toward the light),
directional color/intensity, ambient color/intensity, `type` (`RMODELLIGHTTYPE`), and `valid`.
Type `0` is omni, so presence is `valid`, not `type == 0`.

`viewDef_t` carries two samples:

- `terrainLight` — world/ground
- `entityLight` — models; when invalid, WC3 reuses `terrainLight`

`MODELLIGHTING` in `renderer/r_shader.h` remains the 8-slot shader pack. Convert with
`R_EnvironLightFromModel` / `R_LightingFromEnviron`. Do not put `MODELLIGHTING` on the wire.

## Data Flow

```text
game-owned config
  WC3: SetDayNightModels → CS_TERRAIN_LIGHT_MODEL / CS_ENTITY_LIGHT_MODEL
        |
        v
playerState.stats[UI_PLAYERSTAT_LIGHT_PHASE]   (normalized phase the world is lit at; 0 if unused)
        |
        v
client copies optional model handles + phase onto viewDef  (no game #ifdef)
        |
        v
R_SetupEnvironmentLighting()   (game hook in games/warcraft-3/renderer/r_game.c)
        |
        v
viewDef.terrainLight / entityLight
        |
        v
R_SetDefaultLighting / R_SetModelLighting
```

`client/cl_view.c` must not include a game header or compile-guard the clock slot.
PR #296 originally resolved `WC3_UI_PLAYERSTAT_TIME_PHASE` behind `#if !defined(WOW) && !defined(SC2)`;
that is the same shared-dispatcher mistake as camera `#ifdef WC3` (see
[server-selected-effects.md](server-selected-effects.md)).

## Configuration vs current conditions

| | Owner | Channel |
|---|---|---|
| Authored source (DNC MDX) | `games/warcraft-3/` | configstrings |
| Normalized day phase (the HUD clock) | server game module | `UI_PLAYERSTAT_ENV_PHASE` (`stats[16]`) |
| Phase the world is lit at | server game module | `UI_PLAYERSTAT_LIGHT_PHASE` (`stats[30]`); the clock's, or WC3's noon behind a dialog |
| Environment presentation variant | server game module | `UI_PLAYERSTAT_ENV_VARIANT` (`stats[23]`) |
| Evaluated sample | game renderer hook | `viewDef` `ENVIRONLIGHT` |

Keep the authored source game-owned; do not move it into a common config struct.
The shared object is the evaluated sample.

`UI_PLAYERSTAT_ENV_PHASE` occupies `stats[16]`, packed with cinematic portrait color in the
existing `stats[16]` `NFT_LONG`. It must not reuse slot 17 (`UI_PLAYERSTAT_CINEMATIC_PORTRAIT_COLOR`).
`UI_PLAYERSTAT_ENV_VARIANT` occupies `stats[23]`, transported by the already-declared `stats[22]`
`NFT_LONG`. It is presentation metadata, not a second lighting clock; WC3 uses it to choose the alternate
time-indicator sequence while the same normalized phase continues to drive DNC evaluation.

## PlayerState

Evaluated `ENVIRONLIGHT` is **not** on `playerState_t` yet. The 32-bit player-state field mask has
spare bits (`MSG_FIELD_COUNT(playerStateFields)` in `common/msg.c`); a new netField still needs an
explicit table entry. Lighting is world-global, and the WC3 evaluation source lives in the renderer
(MDX tracks). The portrait-present flag, `team`, `color`, and `race` pack as one `NFT_LONG`;
the full portrait model index is sent separately in `UI_PLAYERSTAT_CINEMATIC_PORTRAIT_MODEL`.

The interpolated quantity today is the phase stat at snapshot rate (10 Hz). The game renderer
samples authored tracks at that phase every render frame. Camera-style `lightstate[0/1]` lerp of
evaluated RGB waits on a 64-bit mask (or a packed `NFT_ENVLIGHT`) and must snap on explicit
`SetTimeOfDay` rather than smearing the jump.

## Game hooks

`R_SetupEnvironmentLighting` is declared in `renderer/r_game.h` and called from `R_RenderFrame`
after the view copy. The game fills `tr.viewDef.terrainLight` / `entityLight`:

| Game | Source |
|---|---|
| WC3 | sequence 0, first light of the DNC models, at `environmentPhase` |

`valid == 0` keeps each path's historical fallback.

## Omni lights

In a world without a valid environment sample, `MDLX_SetLighting` reserves the fixed sun and ambient before adding
local lights. Previously a single torch could take the sun's place and turn nearby models black on the side facing
away from it. Portraits and model-only views keep their own lighting rules. The [editor viewport](../editor/models.md)
supplies the map's day/night pair at noon when available.

1.29.2 also lights the ground with the omni lights of the models around it: Sheep Tag's five YOlb lightning bolts
turn its night dirt orange (#1351). Removing the bolts from `war3map.doo` darkened retail's ground to ours, and hiding
them with `SetDoodadAnimation(..., "hide", ...)` did not.

In 1.29.2, terrain omni lighting is per 8×8-tile chunk (`1024×1024` world units), not a single global camera-center
list (#2799). On a midnight `DNCLordaeron` map with fog disabled containing a 4×4 grid of 16 `TorchHumanOmni` at
`x,y ∈ {-450, -150, 150, 450}` (`x` inside `[-512, +512]`) beside a 3×3 grid of 9 `ElvenGuardMagicTower` with
`TorchHumanOmni` attached on `overhead` around `(-1600, 0)`, retail lit both the 9 towers on the left and the 3
right-edge torches simultaneously when panning between them, while showing a chunk-edge seam at `x = +512` once more
than 7 omni lights sat in one chunk (D3D8/GL2 8-light fixed-function hardware limit).

Open Work Work previously held at most 64 lights collected only from the *previous* view's drawn models and uploaded
one camera-nearest 7-light list for the entire terrain pass — so outer towers stayed dark, panning snapped lights off
when the emitter crossed the frustum edge, and adjacent groups starved each other. Now:

- `R_W3CollectSceneLights` (`games/warcraft-3/renderer/r_game.c`) pre-collects active omni lights from world entities
  and render attachments before `_W3M_DrawWorld` draws terrain (`MDLX_SceneLightsBeginView`), using a reach-padded
  frustum check (`R_OmniLightReachRadius`) so off-edge emitters still illuminate visible ground with zero 1-frame lag.
- `MDLX_SceneLightsAdd` holds up to `MDLX_SCENE_LIGHTS_MAX` (256) deduplicated omni lights per view, evicting the
  light farthest from the camera when full.
- `sd_default` carries `BZ_TERRAIN_LIGHT_MAX` (24) packed light slots via `R_SetTerrainLighting` (1 sun + up to 23
  omni lights per draw; ~120 vec4 uniforms with no `u_bones`, safely inside GLES3/WebGL2 minimums), while `sd_model`
  retains `BZ_MODEL_LIGHT_MAX` (8) alongside `u_bones`.
- `R_DrawGroundLayerLit` (`games/warcraft-3/renderer/w3m/r_war3map_ground.c`) and cliff rendering select the strongest
  omni lights reaching each visible 8×8-tile chunk AABB (`MDLX_SceneLightsForBox`, threshold `MDLX_TERRAIN_LIGHT_SHARE`
  = 0.005 via `R_OmniLightBoxShare`), keeping unlit chunks merged into single range draws. Building UberSplats sample
  their local omni lights through the game-neutral `R_SetSplatLighting` hook (`renderer/r_ents.c`).

Models take them too (#1421): 1.29.2 lights Sheep Tag's crates, fence and tower warm at night beside the bolts and
torches, where ours stayed grey. After the day/night light and its own light nodes, `MDLX_SetLighting` gives a world
model the last view's lights nearest its origin that light it by at least `MDLX_MODEL_LIGHT_SHARE` (0.02, by
`R_OmniLightShare`, the shader's falloff in C), skipping its own light again. An instanced batch has no per-model
lights, so `MDLX_InstanceSubmit` draws a model such a light reaches one by one (`MDLX_SceneLightsReach`). How many
lights retail gives one model, and whether a model with lights of its own also takes its neighbours', is not measured.

An omni light's share, in Classic and Enhanced alike (`BZ_OMNI_ATTEN_GLSL` in `renderer/r_enhanced.h`), is

    min(1, 0.39 * intensity * (AttenuationStart / d)^2) * N.L

with no cutoff at `AttenuationEnd`. It was fitted on Sheep Tag repacked with only the centre bolt in `war3map.doo`, run with the probe
`tools/parity/probes/sheep-terrain-light.j`: retail's added light was N.L near the
bolt and 75000 / d^2 beyond 280 units, still there at 575 units, and the same in 30 frames over the bolt's 300 ms
Stand, so its KLAI (30 at 333, 0 at 833, the next key past the sequence) is read as 30, as our key sampler does.
The gain 0.39 equals AttenuationStart / AttenuationEnd (80 / 200) of the one light measured; every stock light we
checked has those values, so the two rules are not told apart yet. The old falloff, 1 / (d / 64 + 1)^2 without the
intensity's reach, lit Sheep Tag's ground 2.5 times as far out.

## Known Pitfalls

- Do not put MDX model handles on `viewDef` as the lighting contract. They are WC3 sampling
  inputs. Draw paths read `ENVIRONLIGHT`.
- Midnight wrap: do not lerp phase 0.99→0.01 without wrap handling; that flashes midday.
- HUD clock sprites bind to `UI_PLAYERSTAT_ENV_PHASE`. That slot is a clock, not a light.
- A HUD clock may also bind its explicit `#N` sequence through `UIFLAG_SPRITE_STAT_SEQUENCE` and
  `UI_PLAYERSTAT_ENV_VARIANT`; do not derive lighting phase from the variant.

## Verification

```bash
build/bin/openwarcraft3 +dedicated 1 +test 'wc3_time.*'
make test-renderer-model
```

`renderer_shader.environ_light_converts_to_model_lighting` locks the sample↔shader conversion
and the distinct `stats[16]` / `stats[17]` slots. Runtime: terrain and units follow dusk/night/dawn
continuously; `SuspendTimeOfDay(true)` freezes both clock and lighting; maps without DNC models
keep the legacy fixed sun.

## See Also

- [Shared model shader contracts](model-shader.md)
- [Sky models and `CS_SKY`](skybox-and-cs-sky.md)
- [Client configstrings and view](client.md)
- [WC3 time of day](../games/warcraft-3/time-of-day.md)
