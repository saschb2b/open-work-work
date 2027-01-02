# Shared Model Shader Contracts

`renderer/r_shader.c` owns the shared model vertex shader that draws WC3 MDX models. Callers use the same contracts regardless of how many sources their game data provides.

## Bone palette

`BZ_BONE_PALETTE_MAX` is 128 matrices, matching the literal `uBones[128]` before commit `2629f076` (#160).
The C preprocessor stringifies this constant into literal `uniform mat4 uBones[128];` for both ordinary and instanced shaders.
CPU palette storage/uploads use the same constant (MDX's `MDX_MATRIX_PALETTE` aliases it). There is no runtime `tr.bone_count`,
GLSL `BZ_BONE_COUNT` define, capacity query, or sizing helper. A C macro expanding to 128 is equivalent to the old literal;
keeping one constant prevents CPU storage and shader array sizes from drifting apart. Vertex palette indices are
`int(i_skin1[i]) + int(uFirstBoneLookupIndex)` and must not be clamped to a hardware-derived estimate.

### Regression and correction

`2629f076` made `tr.bone_count` depend on `R_BonePaletteSize` and added a shader clamp. This changed both shader array length
and CPU upload counts. WC3 `MDLX_BindGeosetMatrixPalette` also stopped constructing palette entries above the reduced count.
At 64 entries, an asset index of 83 became 63: unrelated vertices used the last matrix, corrupting animation and potentially
the apparent size/position of portraits. A model's total skeleton count is not its draw's palette size: MDX geosets map palette
slots through `matrixPalette[]` to node matrices. A mesh of more than 128 is cut into several at load
([more matrices than a draw holds](../games/warcraft-3/mdx-materials.md#light-on-scaled-and-bent-bones)).

Imported [sookyboo's correction](https://github.com/sookyboo/open-realm/commit/069bdced50a477fe53458e1b4b3c398c669db3ba)
initially retained the estimate only as a warning and restored the fixed palette and unchanged indices. The subsequent
hardening removed the misleading estimate and mutable count entirely; shader compile/link results determine backend support.

### Uniform units and the user's report

`GL_MAX_VERTEX_UNIFORM_COMPONENTS` counts scalar components; divide by four to get vec4 vectors. One mat4 consumes four vec4s
(16 components). The removed `BZ_BONE_UNIFORM_RESERVE = 64` meant **64 vec4s reserved for other uniforms**, not 64 available bones.
The former diagnostic estimate was `max(1, min(128, floor((vectors - 64) / 4)))`, with values below the reserve returning 1.
Examples: 256 vectors gives 48 matrices, 320 gives 64, and 576 reaches 128. This budget was a renderer estimate, not a direct
hardware bone-count query. The GLSL compiler/linker checks actual shader resources.

The linked [gist](https://gist.github.com/sookyboo/737f7aec1f7be2b34f5fd1b22c0050f1) is an agent's explanation, **not a driver log**;
its 64-entry example is hypothetical. It cannot establish the user's actual query result or backend capacity.

There is a concrete gl4es query hazard: at upstream revision `81547d986798e876de8b434193920b606a72363f`,
[`gl4es_glGetIntegerv`](https://github.com/ptitSeb/gl4es/blob/81547d986798e876de8b434193920b606a72363f/src/gl/getter.c)
has no translation for desktop `GL_MAX_VERTEX_UNIFORM_COMPONENTS` (`0x8B4A`); it forwards the enum to GLES. GLES2 supports
`GL_MAX_VERTEX_UNIFORM_VECTORS` (`0x8DFB`), not that desktop enum. An invalid query leaves the initialized result at zero,
which the old sizing helper turns into **one matrix**. This is a source-confirmed risk in that gl4es revision, not a confirmed
diagnosis of the user's installed build. Obtain its version, raw query value and immediate `glGetError()` before claiming it.
Do not infer capacity from the physical GPU name. Production no longer issues this unnecessary query.

### Verification and limitations

Temporary targeted logs on an Apple M1 Pro / OpenGL 4.1 context showed 1024 uniform vectors, a linked model program with
128 active `uBones` entries, and ROC menu geoset palettes of 84, 91 and 124 entries. Temporarily substituting a 320-vector
report reproduced a linked 64-entry shader, 64-matrix uploads for those same geosets, and index 83 mapping to 63. This proves
the truncation mechanism locally; it does not reproduce the user's GLES/gl4es driver. Diagnostic edits were removed.

`tests/test_renderer_model.c` captures the actual shader-source submission for ordinary and instanced variants, asserting
literal 128-entry storage and direct indices without renderer initialization or a display. Its GL mocks exercise compile/link
success, vertex/fragment/link rejection, missing/unallocatable driver logs, both shader caches, and the full one-time instanced
identity palette upload. Failed stages must terminate before using or caching a program. Run `make test`.
For live verification, build the game and launch bounded scenes that cover both archive variants:

```bash
make -j4 openwarcraft3 install-share
build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_main +screenshot 10 +com_frame_limit 20
build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +menu_main +com_frame_limit 20
```

Fixed 128 entries cannot overcome a real uniform-storage limit. Supporting such devices needs a separate renderer design
(e.g. palette batches with remapped vertices or another matrix transport). Do not claim the imported patch implements that.
The [shared shader compiler](shared-shaders.md) checks both `GL_COMPILE_STATUS` and `GL_LINK_STATUS`, prints the full driver log (or an explicit
missing-log/allocation diagnostic), and returns failure to `R_LoadShaderState`, which exits with `EXIT_FAILURE`. This is intentional: `ri.error` is wired to `CON_printf`,
and even `Com_Error` currently only prints, so neither guarantees termination. Do not replace this with either logger and
continue drawing. `R_ModelShader` no longer substitutes `SHADER_DEFAULT`, which cannot skin model vertices. Successful links
mark the attached shader objects for deletion; the linked program retains them for its lifetime.

The hardening investigation used a bounded ROC launch with a temporary GL probe: both model shader stages compiled, but
requesting a nonexistent transform-feedback output produced `GL_LINK_STATUS = 0` and a driver error; the ordinary model
program linked successfully. This confirms why compilation status alone was insufficient. The probe was removed.

See also [renderer platforms](../build-and-renderer-platforms.md) and
[Khronos uniform resource rules](https://wikis.khronos.org/opengl/GLSL_Uniforms).

## Lighting

`uLightCount` is always in `[1, 8]`. There is no zero-light fallback and no parallel directional-light uniform family. Game renderers populate one semantic `MODELLIGHTING` value and call `R_SetModelLighting` once; only that renderer proxy packs and uploads `uLightCount` and `uLights[]`.

WC3 supplies embedded sources or its default sun. Scene ambient is part of `MODELLIGHTING` and the proxy folds it into the first packed entry exactly once.

Each `uLights[i]` mat4 stores one source by GLSL column:

| Column | Values |
|---|---|
| `0` | world position XYZ, type (`0` omni, `1` directional, `2` ambient) |
| `1` | direction XYZ, attenuation start |
| `2` | diffuse RGB, diffuse intensity |
| `3` | ambient RGB, ambient intensity |

`RMODELLIGHT.dir` points from the surface toward the light. The proxy negates it for the stored source-direction convention used by the shader. Game code must not access the shader uniform locations or packed mat4 schema.

The ground/world `sd_default` program can consume the same packed semantic schema through `R_SetDefaultLighting`. Unlike the model
program, its count may be zero: zero deliberately preserves the historical fixed terrain sun/ambient fallback. A nonzero count enables
explicit environment lighting without giving the shared shader any title-specific DNC or time-of-day knowledge. `viewDef_t` carries
evaluated `ENVIRONLIGHT` samples (`terrainLight` / `entityLight`); optional model handles plus `environmentPhase` are sampling
inputs for games that author lights as animated models. `R_SetupEnvironmentLighting` fills the samples. See
[Environment Lighting](environment-lighting.md). Both model and ground paths clamp the final accumulated RGB light factor to
`[0, 1]` before texture modulation; game-specific MDX channel/animation conventions must be normalized before constructing
`MODELLIGHTING`, not encoded in the shared shader schema.

## Instanced models

`sd_model` compiles twice. The second variant (`BZ_USE_INSTANCING`, `R_ModelShaderInstanced`) draws many
units of one MDX model in one `glDrawElementsInstanced` (`games/warcraft-3/renderer/mdx/r_mdx_instance.c`).
It reads every unit's model matrix and bone palette from `u_instances`, an RGBA32F texture with
`BZ_INSTANCE_ROW_TEXELS` (1024) texels per row, addressed as one texel array:

| Data | Texels | Contents |
|---|---|---|
| instance | 3 | model matrix as three rows of an affine 3x4 matrix |
| palette | 3 per matrix | every geoset's bone palette in geoset order; `mdxGeoset_t.palette_ofs` is a geoset's first entry |
| record | 2 | colour multiplier (geoset colour × instance tint, the layer alpha in the alpha alone: [filter modes](../games/warcraft-3/mdx-materials.md#filter-modes-and-alpha)), then the instance's and palette's first texels |

A batch sets `u_instanceBase` to its first record and `u_firstBoneLookupIndex` to the geoset's palette offset;
`gl_InstanceID` selects the record. The record colour multiplies `v_color`, so `u_geosetColor`
stays one. The vertex shader rebuilds the normal matrix as the model matrix's cofactor matrix,
which after normalisation equals `u_normalMatrix`. Everything after the vertex shader is the single-draw path.

The entity's matrix only turns a normal; the bones also change its length, and the classic light uses that length
([light on scaled and bent bones](../games/warcraft-3/mdx-materials.md#light-on-scaled-and-bent-bones)).

This is the one place the palette has a second representation. A per-unit palette in uniforms would need one
draw per unit; GL 3.1 and GLES 3.0 share no texture buffers, and a 16 KB uniform block holds one large
palette. The texture needs `texelFetch` and `gl_InstanceID`, so `GLSL=120` builds draw every model the single way.
On GLES the sampler is declared `highp` (`PRECISION_HIGH`, see `vendor/gl_shader/README.md`); the prologue's
default `lowp` sampler would return the matrices at low precision.

The texels go up once per pass through a pixel-unpack buffer that `glBufferData` replaces each time. Written from client
memory, `glTexSubImage2D` made macOS's GL wait for the GPU: 1.3 ms a call and two calls a frame on an M2 Max, with a ring of
3 or 12 textures alike. The buffer takes 0.04 ms, and a frame of the first Night Elf mission went from 8.8 to 5.1 ms at
2560x1440.

Which units take this path:

- `MDLX_PrepareInstancing` (load time) rejects models with light nodes, ribbons, texture animations,
  flipbooks or a layer without a texture, and flags nodes under a billboard (`MDLXNODE_ViewDependent`).
- `MDLX_InstanceSubmit` takes scene entities of the world view in the solid and alpha passes with an opaque
  instance tint, world lighting and their own model (no terrain-fitted replacement). Everything else, including
  `r_mdx_instancing 0`, draws one layer at a time as before.
- The solid pass binds each unit's pose once and writes it; the alpha pass draws blended layers from that pose.
  Units with the same animation sample (model, frame, previous frame, global clock) share a pose sample
  (`MDLX_BindPoseSample`): a model without billboarded palette bones shares the palette outright, the others
  restore the sample and recompute only their billboarded bones.
- Solid batches sort by model, geoset, layer and texture, the order one unit draws its layers, and draw at the end
  of the entity pass (`R_FinishEntities`). Alpha draws take their places in the view's one list, by priority plane and
  then [far to near](../games/warcraft-3/mdx-materials.md#the-world-view). Neighbours in that list with the same model,
  geoset, layer and texture still draw together, so a crowd whose blended layers interleave needs more draws.

`make test-mdx-geoset` covers batching, records, alpha reuse and the fallbacks;
`make test-renderer-model` covers the shader source, the load-time layout and the pose samples.

## Layers with maps of their own

A layer of a [Reforged model](../games/warcraft-3/reforged-models.md) has normal, ORM and emissive maps. It is drawn by
`sd_model_maps`, which `r_shader_model.inc` builds from the same text as `sd_model`. `R_UploadShader` picks it by
`modelState_t.materialMaps` and compiles it when such a layer is first drawn (`renderer/r_shader_maps.inc`). One program
with a switch made every classic model 1 to 3 % slower to draw, for its seven more uniforms and its longer fragment
shader. `sd_model` has none of it: `renderer_shader.only_layers_with_maps_draw_with_the_maps_program`.

The ground is split the same way (`r_shader_ground.inc`): `sd_default_maps` draws ground, cliffs and water with maps of
their own, and `sd_default` everything else. In one program they made the world 5 to 11 % slower to draw with
`r_lighting 1`, also without any such map: `renderer_shader.only_ground_with_maps_draws_with_the_maps_program`.

## Per-instance model tint

`renderEntity_t.tint` is optional RGBA modulation for an individual rendered model; alpha zero means the normal white/unmodified value.
WC3's authored MDX cursor uses this to tint only the transient cursor instance without changing the shared model, BLP textures, or
authored geoset animation. The MDX path multiplies the instance tint into the evaluated geoset colour before assigning the existing
`u_geosetColor` state. This deliberately avoids introducing a second shader colour uniform for the same multiplicative concept.
A white tint therefore preserves texture/geoset colour and alpha, while a red `(255,0,0,255)` tint preserves authored alpha and
modulates only RGB. For WC3 MDX instances, a non-zero tint alpha below 255 also makes otherwise opaque/alpha-key layers use ordinary
source-alpha blending for that instance. This is required for transient model opacity such as the construction placement ghost; shader
alpha multiplication alone cannot make a `BLEND_MODE_NONE` layer translucent while GL blending remains disabled. Alpha zero retains its
existing sentinel meaning of unmodified/white rather than invisible.

## Face culling

`MDLX_ApplyLayerState` (`games/warcraft-3/renderer/mdx/r_mdx_geoset.c`) culls back faces for every MDX layer;
`MDLX_ApplyLayerFlags` turns culling off only for a layer authored TwoSided (`MODEL_GEO_TWOSIDED`, 0x10). A model
without cameras (CAMS) used to be drawn two-sided whatever its layers said, a rule kept from the first glue-menu model
work, where it applied in menu mode only. The HUD's day/night dial (`UI\Console\*\*UI-TimeIndicator.mdx`, no cameras)
showed the cost ([#1876](https://github.com/saschb2b/open-work-work/issues/1876)): its sky is a sphere, poles on Y,
with an equirectangular `Textures\HumanUITile-TimeIndicator.blp` (moon at u 0.5, sun across the seam). It turns about Y
with the clock and is drawn by a one-sided layer with NoDepthTest (shading 0x61). Drawn two-sided, its far hemisphere
showed through the near one in triangle order: half sun, half night at noon and at midnight, where 1.29.2 shows the sun
and the moon. `mdx_geoset.one_sided_layer_culls_back_faces_on_a_model_without_cameras` (`tests/test_mdx_layer_cull.inc`)
covers both kinds of model. `mdxtool --front-ortho --anim Stand --frame N` renders the dial at any time of day
(frame = hour / 24 × 60000).

## Extension rule

Do not add a special count value, a second uniform family, or a per-game shader branch when an existing entry can encode the state. Extend the common schema only when authoritative data requires another value. If the common representation is genuinely incapable of expressing a title's behavior, document the exact constraint before adding an exception.

## Real-time shadows

`r_unit_shadows` (archived, `CVAR_UI`, the **Options → Image Quality → Unit Shadows** popup) picks one of three
looks, `shadowMode_t` in `renderer/r_local.h`:

| Value | Row | What draws |
|---|---|---|
| `0` | Off | No shadows. |
| `1` | Classic (default) | Warcraft III 1.29.2's: each unit, building, destructable and item draws its shadow texture from `ReplaceableTextures\Shadows` (`R_DrawEntityShadows`, [shadow borders](../games/warcraft-3/shadow-borders.md)), and the terrain shader darkens ground and cliffs by the map's baked `war3map.shd`. |
| `2` | Real-time | Every model's opaque and alpha-keyed layers and the map's cliffs are drawn into a depth map from the scene's directional light; terrain and models remove that light where the map says it is blocked. No shadow textures, no baked map. |

Retail 1.29.2 has only the classic look (its Shadows popup offers Off and On). Real-time is an extra and stays opt-in.

**Why real-time turns the classic textures off.** The shadow textures and `war3map.shd` were made for one fixed sun
(they fall north-east); real-time shadows follow the day/night light, which moves through the day (at the start of
(2)BootyBay and (2)TerenasStand_LV they fall east-north-east, longer than the textures). Keeping both gives every
tree, building and unit two shadows pointing different ways and doubles the darkening under each unit, where the
real-time shadow already lies at noon. The baked map also holds cliff shadows, which the cliff casters now draw from
the real light.

**Classic draw order.** In the solid pass `R_DrawWorld` draws the ground, every
[building's ground texture](../games/warcraft-3/building-ground-textures.md) (its ubersplat, `R_W3DrawGroundTextures`)
and the pictures of the models' events. `R_DrawEntities` (`renderer/r_ents.c`) then draws every Classic shadow texture in
one batch (`R_DrawEntityShadows`) and the models. A ground texture is ground, so shadows lie on it. Commit 34a556f2 moved
the batched shadows ahead of the entity loop while each ubersplat still drew with its own model, after the shadows: every
ubersplat covered the part of its building's shadow that lay on it, and every unit shadow on it. A Town Hall's shadow
then started outside its stone ring, a gold mine showed none and sat in a bright ring, and workers at the mine had
none. Test: `renderer_building_grounds.classic_shadows_lie_on_them`. `war3map.shd` and the shadows of
buildings and destructables are one grid that the terrain shader reads, for the ground, the cliffs and the ubersplats
alike, as 1.29.2 does ([the ground's shadow grid](../games/warcraft-3/ground-shadows.md)).

**Where each shadow lands** (checked against map data and shots, December 2026):

- `war3map.shd` has `(w-1)*4 × (h-1)*4` bytes for a `war3map.w3e` of `w × h` corners: one byte per 32 world units
  from the `.w3e` origin, rows south first. Drawn over the placed doodads of `war3map.doo` (173
  maps), every baked streak starts at its doodad and runs north-east, and the cliff bands hug the cliffs. Doodads
  are baked; trees (`LTlt` and the other `BuildingShadowSmall` destructables) are not: they draw their texture at
  run time.
- A shadow texture's image row 0 is north. Without a UnitUI rectangle, `R_DrawEntityShadow` puts the origin 0.3 of
  the width from the west edge and 0.7 of the height from the north edge, at 32 world units per texel, if the picture
  has no red mark; a stock building's hangs by that mark in the ground's grid. With one,
  `shadowX`/`shadowY` place the south-west corner relative to the origin. The textures are drawn for the same
  north-east sun as the baked map.
- Real-time: `rModelLight_t.dir` points toward the light, `R_PackModelLighting` stores `-dir`, and the shaders light
  along `-light[1]`: the same vector `R_ShadowLightDir` casts along, so the shadow falls on the unlit side.
- Shots with Classic and Real-time from the same camera, Reign of Chaos and The Frozen Throne, several tilesets and
  sizes, day and night (`cmd night` through `com_cmdfile`), up to camera distance 3,000: every shadow starts at its
  object. `sd_model` discards fragments under the black mask (`fog <= 0`) in the colour pass only, so in Real-time
  a model the player cannot see yet still casts: its shadow can reach explored ground, and it starts at that model.

Shot command (Windows: `build/bin/openwarcraft3.exe`, with `build/lib` on `PATH`):

```
build/bin/openwarcraft3 -data "$WC3DATA" -tft +set vid_hidden 1 +set cl_camera_edge_scroll 0 \
  +set r_unit_shadows 1 +map 'Maps/FrozenThrone/(2)TerenasStand_LV.w3x' +screenshot 600 +com_frame_limit 620
```

**One switch, no build flag.** The former `USE_SHADOWMAPS` build flag removed the shadow fields from
`entityState_t` and the shadow textures from the game; both now always travel (the wire layout is the default build's
and unchanged), and the renderer picks per frame. GLSL gates the work on one uniform, `u_shadowMode`
(`BZ_SHADOW_*` in `renderer/r_shader.h`) of `sd_model` and `sd_default`:

| `u_shadowMode` | Set when | Shader |
|---|---|---|
| `NONE` | portraits, UI sprites, entity cameras, Off/Classic models | ignores unit 1 |
| `RECEIVE` | the colour pass of a world view after its depth pass (`tr.shadow_ready`) | `light -= v_shadowlight * (1 - shadow_visibility(...))`: only the first directional light's direct part is removed, ambient and other lights stay |
| `CAST` | the depth pass (`RENDER_PHASE_LIGHTS`) | keeps only the alpha-key cutout (a discard, also under MSAA: a single-sample depth map has no coverage to convert) and returns |
| `BAKED` | Classic terrain: ground, cliffs and building ground textures (`R_ShadeGround`) | `mix(col.rgb, u_shadeColor.rgb * light, u_shadeColor.a * ground_shade())`, the grid read at the fog-of-war coordinates |

Unit 1 is the shadow sampler of both programs. `R_SetupGL` binds the depth map there for receivers and a white texture
otherwise; the depth pass never has its own attachment bound. `tr.shadow_ready` is cleared at the start and end of
every `R_RenderFrameNative`, so only the world view that drew the depth map reads it.

**Frame order** (`renderer/r_view.c`, `renderer/r_shadow.c`):

```
R_RenderFogOfWar
R_RenderShadowMap   (real-time, world views only)
  R_FitShadowMatrix  light box over the visible ground, from R_ShadowLightDir
  R_DrawWorld        game: opens the view's pose/instance caches, draws cliff casters
  R_DrawEntities     casters culled against the light's frustum; instanced
R_RenderView        colour pass reuses the depth pass's poses
```

- **Direction.** `R_ShadowLightDir` takes the evaluated DNC light that lights units, else the terrain's, else the
  client's fixed sun in `lightMatrix` (the rows `MDLX_SetLighting` reads for its fallback), so shadows always fall away
  from the side the shaders light. A DNC light below 25° elevation is raised to 25°: dawn and dusk lights sit near the
  horizon, where a footman's shadow would cross the screen.
- **Fit.** The four view corners are intersected with the plane at the camera target's height
  (`R_ViewGroundQuad`, at most 6,000 units out), widened by 384 units above, below and around for hills, and bounded in
  light space. The extent grows in 256-unit steps and the window snaps to whole texels, so panning moves the map by
  exact texels instead of resampling it (no shimmer). The depth range reaches 2,048 units toward the light for casters
  outside the view. `SHADOW_TEXSIZE` is 2048 (24-bit depth, nearest filtering).
- **Filtering.** Classic lighting averages a 3×3 square of depth comparisons. Enhanced lighting uses
  `enh_shadow` in `renderer/r_enhanced.h` for both terrain and models. One 5×5 pass measures the mean depth
  gap to blockers and accumulates two circular filters with radii of 1.25 and 2.5 texels. The gap blends
  from the tight contact edge to the wider canopy edge over 0.003 to 0.045 of the fitted light depth range.
  Weights follow the receiver's fractional texel position so panning across a texel boundary introduces a
  new tap at zero weight. This approximates a penumbra at the current zoom without another shadow map.
  `python3 tools/oww.py test renderer-shadow-pixels` needs a GL display and checks both filters on the driver.
- **Casters.** `R_DrawEntity` in `RENDER_PHASE_LIGHTS` draws `R_RenderModel` only, for entities without
  `RF_NO_SHADOW`. `MDLX_SetLayerBlend` skips blended layers (glows, smoke, water sheets). Particles, ribbons, model
  events and building-fire attachments are colour-pass only. Cliffs cast (`_W3M_DrawShadowCasters`); ground tiles only
  receive. Polygon offset (2, 4) and a 0.0005 compare bias keep receivers from shadowing themselves.
- **Instancing.** The depth pass is the view's first pass: `R_DrawWorld` opens `MDLX_InstanceBegin`/`MDLX_ViewPoseBegin`
  there, `MDLX_InstanceSubmit` accepts `RENDER_PHASE_LIGHTS` like the solid pass (opaque and alpha-key layers), and
  every later pass of the view finds the pose by scene slot and reuses it. A crowd's skeletons are therefore evaluated
  once for both passes; the colour pass's entity time drops by the same amount the depth pass adds. Solid visibility
  (the alpha pass's cull hand-off) still starts with the camera's solid pass.
  A model with particle emitters binds its pose sample again in the solid pass: particles read the bound pose, and
  by then the depth pass has bound others.
- **Server thread.** Everything here runs on the client/render thread and reads only the snapshot already copied
  into `viewDef`; the server thread ([threads](threads.md)) is not involved. LAN guests choose their own mode.

**Measured cost** (release, 1280×720, uncapped, Core Ultra laptop iGPU on Mesa, two 35-second runs each;
`tools/make_stress_map.py --bench 2000`, see [long-spawn games](../games/warcraft-3/long-spawn-games.md#measuring-it)).
CPU and GPU are `r_profile 2`'s per-frame `R_CPU frame_ms` / `R_GPU frame_ms`; `shadow_ms` is the depth pass.

| 2,000 units | FPS | Renderer CPU ms | of which depth pass | Entity pass | GPU ms |
|---|---|---|---|---|---|
| `dev` before this change | 163-166 | 6.0 | - | 4.8 | 1.6 |
| Classic | 163 | 5.9 | - | 4.8 | 1.6-2.7 |
| Real-time | 171 | 5.5 | 3.2 | 1.3 | 3.2-3.4 |
| Off | 204-223 | 4.7 | - | 3.5 | 1.4-1.6 |

Real-time costs less CPU than Classic in a crowd: the 2,000 shadow splats go away (about 1.4 ms) and the colour pass
draws from the poses the depth pass evaluated. It roughly doubles GPU time; at 720p this iGPU is not the limit, a
GPU-bound setup (high resolution, a handheld) pays that instead. `R_CPU shadow_ms` shows the pass for any scene.

Tests: `renderer_view.realtime_shadow_pass_runs_once_per_world_view_only`,
`renderer_shadow.*` (mode parsing, classic textures only in classic mode, classic shadows over building ground
textures, the light box and its texel snapping),
`renderer_shader.shadow_receiver_contract`, `mdx_instance.shadow_pass_writes_the_poses_the_colour_pass_reuses`,
`mdx_instance.the_solid_pass_binds_the_pose_its_particles_read`.

## Descriptor programs and typed state

All renderer shaders (sprites, ground, MDX, particles, FOW raycast) use `shader_desc_t`. A typed program has `SHADERPROG prog` plus a typed `state`.
`SHADERPROG` owns the linked handle and location table; `UNIFORM` offsets address **state values**,
not locations. `R_LoadShader` resolves inputs once and assigns sampler units in descriptor order.
Draw paths fill values and call `R_ApplyShader(&shader)` immediately before the draw (or once when
setting up an unchanged splat batch). `R_UploadShader(&shader.prog, &state)` also accepts a separate
state value. Only `renderer/r_shader.c` calls `glGetUniformLocation` or `glUniform*`.

This is the renderer's DDX-style table, but `uniformType_t` intentionally remains separate from parser
`bzFieldType_t`. Uniform types encode GLSL declarations, sampler targets, matrix transpose behavior, and
`glUniform*` dispatch; parser field types encode conversion and CPU destination storage. Share the descriptor
pattern and native math structs, not enums whose runtime contracts differ.

- State booleans are C `bool` and GLSL `bool`, including model alpha-key/unshaded/fog flags. The
  backend converts to GLint for GL; never read a bool through a GLint pointer.
- Matrices/vectors are native shared math types. Arrays are contiguous inline storage and submit with one
  count-based GL call. The shader keeps its 128-matrix bone capacity, while `boneCount` limits ordinary draws
  to the active MDX geoset palette. Lights keep eight slots and `lightCount` selects
  active entries. The instanced variant keeps one identity entry (its palettes are in `u_instances`).
- `UT_FLOAT_MAT3_TRANSPOSE` describes row-major CPU normal matrices; UV matrices remain column-major.
- Every descriptor uses `UNIFORM`: three arguments describe a scalar, a fourth adds fixed array capacity,
  and a fifth names the state field containing a counted array's active upload count.
- One renderer API submission is **not** one GL call or a UBO. The GL backend walks the descriptor
  and submits active fields, preserving the existing supported dialects without std140 assumptions.
  The long-term shape is Aaltonen's root struct + one push (UBO / persistent-mapped buffer on GL);
  see [renderer-backend.md](../renderer-backend.md) and upstream OpenRealm issues
  [#89](https://github.com/corepunch/open-realm/issues/89) /
  [#93](https://github.com/corepunch/open-realm/issues/93). Do not add a public fixed-function
  `renderState_t` (`lightingEnabled`, `fogMode`) to pick shader permutations.
- Samplers use descriptor declaration order, not linker location order. Shared models/default ground
  use diffuse=0, shadow=1, FOW=2.
- Inactive locations (`-1`) mean GLSL optimized out a declared input; the upload skips those.
  Shader compile/link failure still terminates, never substitutes another shader.
- Release each `SHADERPROG` with `R_DeleteShader` before its GL context is destroyed.

`make test-renderer-model` exercises generation for 120/140/150/ES3, program cache hit/miss,
compile/link failures, typed offsets, preserved non-sampler values, all upload types, arrays,
boolean true/false, transpose, and inactive inputs. `make test` additionally needs local UDP socket
permissions. On macOS, graphical smoke tests need display access (sandboxed SDL can report no displays).
Use `+screenshot 5 +com_frame_limit 10`; `com_framelimit` is not the registered cvar.

### Model variant define lifetime

`R_ShaderDefines` returns a shared scratch string and must clear it before composing every model
variant. Commit `63b8da0` omitted that reset: when WoW grass requested the instanced program first,
the later ordinary M2 program retained `BZ_USE_INSTANCING`. Its linked `u_model` location became
`-1`, and regular M2 VAOs were interpreted through unset `a_instance` columns. The visible result
was flickering, screen-sized triangles followed by disappearing characters and creatures.

For this failure, compare the generated vertex source and linked inputs rather than terrain buffers:
the bad normal program contains `#define BZ_USE_INSTANCING 1`, while
`glGetUniformLocation(program, "u_model")` returns `-1`. The pre-change and corrected programs
retain an active model matrix. `renderer_shader.normal_model_defines_do_not_inherit_instancing`
locks the required instanced-then-normal compile order.

### Descriptor upload performance regression and correction

The 26→22 FPS report arrived after `63b8da00`/`f151b435` replaced targeted uniform updates with
`R_ApplyShader`. Code inspection confirmed a CPU/driver regression: every apply walked and uploaded the
complete descriptor state. For the shared model program that included all 128 `uBones` matrices (8 KiB)
plus every view, lighting, material, and sampler uniform on every material draw. Before the descriptor
conversion, MDX uploaded only `min(geoset->num_matrixPalette, 128)` bones, M3 used its active lookup count,
and unchanged WC3 view uniforms were cached. The descriptor path therefore undid the reduced-palette traffic
optimization even though the GLSL lighting equation itself did not become more expensive.

`R_UploadShader` now retains one exact byte cache per linked program and compares each declared value without
including struct padding. A repeated material draw still submits one complete logical state, but issues GL
uniform calls only for fields whose bytes changed. Counted fixed-capacity arrays separate GLSL capacity from
the active upload prefix; `u_bones[128]` remains the shader contract while each format supplies `boneCount`.
The backend also retains the bound program because all shader binding goes through this path. This restores
active-palette traffic and makes camera/view/light values and program binds effectively once-per-change.
Cache hit/miss and counted-array paths have direct unit coverage.

The later RAM work (`51d6d85a`/`e471c472`) packs VBO/EBO storage and converts duplicated vertices to indexed
draws. It does not add per-fragment work and should reduce buffer traffic/residency; lower RAM alone does not
explain an FPS loss unless the old build was already paging. Attribute setup is unchanged for ordinary draws.
The shader upload regression, rather than packed RAM storage, is the code-backed cause addressed here. Compare identical release builds,
resolution, MSAA, camera, and map; the local SC2 screenshot run is not comparable to the reported device/FPS.
