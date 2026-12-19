# Warcraft III Environmental Terrain Fog

For the separate glue-scene `MenuZFog` consumer and its edition cells, see
[main-menu rendering](main-menu-rendering.md).

## Contract

Environmental terrain fog (distance mist / Z fog) is a presentation system, not gameplay fog of war. `SetTerrainFogEx` changes one
map-lifetime fog state owned by the WC3 game module. The game publishes that state through the generic `CS_SCENE_FOG` configstring,
the client copies enabled linear parameters into `viewDef_t`, and the WC3 renderer applies them to terrain, cliffs, water, and eligible
MDX material layers. It does not mutate exploration, current vision, entity visibility, minimap fog, camera state, or far clipping.

The generic wire value is:

```text
style start end density red green blue
```

`style == 0` disables scene fog. A positive style is the generic `fogEquation_t` (`common/shared.h`) plus one:
`FOG_LINEAR`, `FOG_EXP`, `FOG_EXP2`. The client (`client/cl_scene_fog.c`) copies the equation, range, density and colour
into `viewDef_t`; it does not know Warcraft style names.

## JASS Mapping And State

The supplied Warsmash reference maps the integer passed to `SetTerrainFogEx` through `style + 1` into its internal `FogStyle` enum:

| JASS style | Stored `wc3EnvironmentFogState_t.style` | Meaning |
| ---: | ---: | --- |
| `-1` | `0` | none |
| `0` | `1` | linear |
| `1` | `2` | exp(-density x depth) |
| `2` | `3` | exp(-(density x depth)^2) |
| other | `0` | disabled |

`SetTerrainFogEx(style, start, end, density, r, g, b)` stores all seven values and republishes `CS_SCENE_FOG`. RGB inputs stay
normalized floats; they are not interpreted as 0..255 values.

`level.environment_fog` contains `active`, `defaults`, and a `defaults_valid` latch. A map starts in its default fog and
`ResetTerrainFog()` goes back to it. If the row cannot be read, the map starts without fog and the reset does nothing.

## The fog a map starts in

Every map of 1.29.2 starts in `[TerrainZFog]` of `UI\MiscData.txt`: linear, black, from 3000 to 5000 from the eye (RoC and
TFT ship the same row; style, start, end, density and ARGB colour). So far ground fades to black before the usual far clip
at 5000. A game camera at 1650 never looks that far; cinematics and zoomed-out custom maps do. Measured for
[#3131](https://github.com/saschb2b/open-work-work/issues/3131) with `input-map-fog.j`, flat ground seen from above at
noon, mean colour of the ground (clear: 141, 98, 54):

| Map (`map-fog.py`) | From 2500 at start | After `ResetTerrainFog` | From 4000 | Reads |
| --- | --- | --- | --- | --- |
| `plain.w3x`, `plain.w3m` | clear | clear | 70, 49, 27 | 3000 to 5000: half at 4000 |
| `info.w3x`: red fog and its flag in `war3map.w3i` | clear | clear | 70, 49, 27 | the same: the fields are not read |
| `default.w3x`: `[DefaultZFog]` in `war3mapMisc.txt` | clear | clear | 70, 49, 27 | the same: no map shows this row |
| `terrain.w3x`: `[TerrainZFog]` there, blue, 500 to 4000 | 60, 42, 169 | 60, 42, 169 | 0, 0, 255 | the map's row |
| `curve.w3x`: the same with style 1, density 0.0005 | 40, 28, 197 | 40, 28, 197 | 19, 13, 228 | the map's row |

Ours agrees within 1 of 255 on all of them. World Editor's fog settings work through the script: it writes them into
`main` as `SetTerrainFogEx` when the flag is set. `G_EnvironmentFogDefault` reads the row from the merged MiscData cache.

Ours used to start clear and to reset to `[DefaultZFog]` (20000 to 50000), after the Warsmash reference.

## What fades into it

Measured with `input-fog-things.j` on `things.w3x`, half and wholly in green fog and wholly in black fog:

| Fades | Keeps its strength |
| --- | --- |
| ground, cliffs, water, units, shadows | lightning |
| model layers and ribbons: opaque, alpha key, blend | the same marked Unfogged; additive, modulate, modulate 2x |
| particles (`PRE2`): alpha key, blend | the same marked Unfogged (node flag `0x40000`); additive, modulate, modulate 2x |
| weather rows with `useFog`, additive ones too | rows without it: rays of light, rays of moonlight, the Dalaran shield |
| selection rings, images, ubersplats, stains | additive stains, such as demon blood |

A particle carries this as `cparticle_t.fogged`, which its spawner sets. A particle batch takes the fog as a whole.

Seen in the same pictures and still open: images and ubersplats of scripts aren't drawn
([#3164](https://github.com/saschb2b/open-work-work/issues/3164)), alpha-key particles keep too much
([#3162](https://github.com/saschb2b/open-work-work/issues/3162)), weather over small rectangles
([#3163](https://github.com/saschb2b/open-work-work/issues/3163)) and the look of lightning
([#3165](https://github.com/saschb2b/open-work-work/issues/3165)).

```sh
python3 tools/parity/probes/map-fog.py build/fog
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-map-fog.j tools/parity/probes/input-map-fog.txt \
  --stock "$PWD/build/fog/terrain.w3x" --size 1024x768
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-fog-things.j tools/parity/probes/input-fog-things.txt \
  --stock "$PWD/build/fog/things.w3x" --size 1024x768
```

## Renderer Path

The ownership path is:

```text
JASS SetTerrainFogEx / ResetTerrainFog
    -> level.environment_fog
    -> CS_SCENE_FOG
    -> client V_UpdateSceneFog() (client/cl_scene_fog.c)
    -> viewDef.fogEnable / fogEquation / fogStart / fogEnd / fogDensity / fogColor
    -> u_fogParams = (start, end, density, equation), R_SceneFogParams (renderer/r_local.h)
    -> WC3 terrain + MDX renderers + shared particle, splat and shadow-splat shaders
```

The WC3 W3M renderer copies the view fog state into `shader_default` before its ground/cliff pass and again before its alpha water
pass. Every fog shader shares `BZ_SCENE_FOG_GLSL` (`renderer/r_shader.h`):

```text
clarity = clamp((end - depth) / (end - start), 0, 1)   FOG_LINEAR
clarity = exp(-density * depth)                        FOG_EXP
clarity = exp(-(density * depth)^2)                    FOG_EXP2
result  = mix(fogColor, shadedColor, clarity)
```

A zero-length range is guarded in the shader so malformed `start == end` input cannot produce a division-by-zero NaN/Inf.
The exponential curves ignore start and end. Enhanced lighting reshapes the linear ramp's corners only. The depth is
planar eye depth, `1 / gl_FragCoord.w`. Multiplying by window depth made the result depend on the clip planes.

`MDLX_BlendTakesFog` holds the blends that fade, for layers and particles alike. Mixing an additive or modulated quad
toward an opaque fog colour would draw the whole quad in it. `MODEL_GEO_UNSHADED` controls lighting only; environmental fog is applied after that lighting
branch, so `Unshaded` no longer accidentally means `Unfogged`.

## Exponential styles in 1.29.2

`tools/parity/probes/fog-exp.j` draws red fog over flat ground from a fixed camera, one scene every 2 s: none, linear
0..6000 and 1000..6000, then styles 1 and 2 at densities 0.00005, 0.0002, 0.001 and 0.005, then density 0.0002 with
end 12000 and with start 1000. Linear fog gives each pixel's depth d; the other scenes fit it (800x600, x 400):

| Row | d from linear | Style 1 fit, density 0.0002 / 0.001 | Style 2 fit, density 0.0002 / 0.001 |
| ---: | ---: | ---: | ---: |
| 80 | 1951 | 1939 / 1946 | 1939 / 1958 |
| 240 | 1651 | 1656 / 1656 | 1647 / 1657 |
| 400 | 1436 | 1439 / 1440 | 1439 / 1442 |

A fit is the depth that the measured visibility gives: -ln(v) / density for style 1, sqrt(-ln(v)) / density for
style 2. So style 1 is exp(-density x d) and style 2 exp(-(density x d)^2), with d in world units, the same depth
linear fog uses. Linear 1000..6000 gives the same d. End 12000 and start 1000 leave both exponential styles' pixels
unchanged: they ignore start and end. The centre row's 1651 is the camera distance (1650).

```sh
STEP_SHOTS=build/fog STEP_READY=fog-ready.txt STEP_SECONDS=2 STEP_COUNT=15 \
  tools/oww.py retail fog.w3x --fullscreen --size 800x600 --result fog-done.txt \
  --driver "python3 tools/parity/probes/step-shots-driver.py"
```

The probe needs `FogMaskEnable(false)`: without it the unexplored ground is black and the ratios are noise.

## Measured in 1.29.2

For [#1058](https://github.com/saschb2b/open-work-work/issues/1058) repeat the probe above with the default
camera and linear fog 1000..2500. Pair a clear frame and a red frame at each authored field of view (40°, 70°,
100°). Sum green and blue across each row, skipping 80 pixels at either edge. The ratio of fogged to clear
gives visibility, so `depth = 2500 - 1500 * visibility`. Use lossless pixels. JPEG errors swamp small changes.

On the flat map `GetLocationZ` and target Z both read 0, eye Z 1367.912, distance 1650, angle of attack 304°.
Fit reciprocal depth against pixel centre y between 10% and 71% of the window height.
`depth = 1650 / (1 + (y - centre) * tan(34°) / focal)` gives centre 245 at 800×600 and focal lengths
1303, 729 and 494 px. At 1280×720 and 70° the centre is 294 and focal length 875 px.
These centres match the view blend band's midpoint. Its 450 px height at 800×600 gives a vertical angle
of `2 * atan(225 / focal)`, or 0.49 times each authored angle. Widescreen preserves vertical framing.
The old conversion divided the half-angle tangent by 1.66 and lowered the target 48 units.

With the original 0..6000 ramp at rows 80, 160, 240, 320 and 400 the same row sums yield
1947, 1789, 1655, 1541 and 1436 in 1.29.2 versus 1947, 1789, 1657, 1542 and 1441 here.
The game's captures used a temporary lossless copy of the screenshot RGB buffer before JPEG encoding.
The centre row in the earlier table was an estimate at y=240. The narrower ramp above locates it at y=245.

## Ground Shadow Composition

For missing cliff receivers and opaque texture-border cutoffs, see [ground shadow borders](shadow-borders.md).
Those spatial corrections preserve the fog composition below.

`R_RenderFrame` copies the current view's fog enable, colour, and range into `shader_shadowSplat`; no-world views disable it.
The baked `war3map.shd` shadows are darkened in the terrain shader before its scene fog, which gives the same
composition. WC3 entity shadows use a descriptor derived from `sd_shadow_splat` with a transparent
filtering border and refresh fog from the same view. Terrain, models, and both shadow shaders share
`BZ_SCENE_FOG_GLSL` from `renderer/r_shader.h`, including the existing fragment-depth expression and zero-length-range guard.

The shadow shader blends its black RGB toward the fog colour while retaining the authored texture/vertex alpha. With clarity
`c`, shadow opacity `a`, terrain colour `T`, and fog colour `F`, the result is `c * (1-a) * T + (1-c) * F`: the shadow darkens
terrain, while the fog contribution remains intact. Merely multiplying black-shadow alpha by `c` would still darken part of
that fog contribution at intermediate distances. At full fog, the shadow colour equals the fogged terrain and disappears;
with fog disabled, the original black shadow and opacity are preserved.

Before this fix, the shadow shader had no fog uniforms and drew black over already-fogged terrain. Human02's intro exposed
this as distant black fragments where the underlying scene had reached the fog colour. Targeted runtime logs confirmed
scene fog enabled with range `800..3500` while shadow submissions lacked fog; setting `r_unit_shadows 0` removed the artifacts.
This distinguished the shadow path from MDX material flags and missing textures. The fix preserves existing splat batching.

## Save / Load

Save format version 16 serializes both the active environmental fog state, its reset target, and the validity latch through the level field
schema. After a successful load, `G_EnvironmentFogPublish()` republishes the restored active state so connected clients do not retain
the freshly reloaded map's pre-save presentation.

Adding fields to `wc3EnvironmentFog_t` requires a matching `g_save.c` field-schema update and, when layout/meaning changes, another save
format version bump.

## Known Gaps

- `SetTerrainFog` remains a placeholder. The supplied Warsmash implementation does not implement that legacy native, so this patch does
  not infer its contract.
- `SetUnitFog` remains unrelated and unimplemented.

## Verification

Automated WC3 API tests cover `SetTerrainFogEx` state/wire publication, `ResetTerrainFog` restoration, and invalid style disabling. The
renderer tests also cover shadow fog uniform uploads, unchanged-state caching, fog disable/re-enable, updated colour/range,
and no-world/portrait isolation. `tests/test_net_scene_fog.c` checks the client's style-to-equation copy,
`tests/test_renderer_view_fog.c` the upload of density and equation, and `tests/test_scene_fog_pixels.inc`
(`make test-renderer-shadow-pixels`, needs a GL display) draws the three curves. Renderer behavior can be checked visually without debug logging.

Useful runtime checks are:

1. Load a map whose script calls `SetTerrainFogEx(0, ...)`; verify ground, cliffs, water, units, buildings, and ordinary doodads blend
   toward the same colour with distance.
2. Move and rotate the gameplay/cinematic camera; the fog band must follow fragment depth without changing gameplay visibility.
3. Exercise an MDX model containing both `Unshaded` and `Unfogged` material flags. `Unshaded` layers should still mist; `Unfogged`
   layers should not.
4. Check additive glows and spell-like transparent layers for fog-coloured rectangles.
5. Call `ResetTerrainFog()` after a scripted override and verify the `[TerrainZFog]` values return.
6. Save while scripted fog is active, change/reload state, then load the save; the saved active fog should be republished.

To verify Human02 shadows, capture the same intro with `r_unit_shadows` set to `1` and `0`. Distant fully fogged ground should
match in both; near shadows should remain visible only with shadows enabled:

```sh
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc +vid_hidden 1 +set r_unit_shadows 1 +map Maps/Campaign/Human02.w3m +screenshot 90 +com_frame_limit 120
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc +vid_hidden 1 +set r_unit_shadows 0 +map Maps/Campaign/Human02.w3m +screenshot 90 +com_frame_limit 120
```

The intro script replaces its initialization fog with start `800`, end `3500`, and RGB `(0.2, 0.3, 0.4)`.
The two captures use wall-clock cinematic playback, so their camera positions may differ slightly. Restore `r_unit_shadows 1`
after the comparison. On macOS, a sandbox that denies access to the display service cannot create the GL context even with
`vid_hidden 1`; a zero-sized drawable does not validate rendering.

See [Fog And Cinematic Visibility](fog-and-cinematics.md) for the independent gameplay fog-of-war system and
[Sky Models and `CS_SKY`](../../architecture/skybox-and-cs-sky.md) for the separate camera-relative sky path.

`SetTerrainFogExV` shares the distance-fog state and publication path with
`SetTerrainFogEx`. Reforged inserts four height and linear controls between
density and RGB. The renderer currently uses the common distances, density
and trailing RGB values. The four additional controls have no visual effect.
