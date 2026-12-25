# Unit portraits

3D unit and building portraits in the bottom-center HUD (`WritePortraitFrame` in
`games/warcraft-3/game/hud/hud_infopanel.c`, `CL_RegisterModelConfigString` in `client/cl_configstrings.c`,
`SCR_LayoutDrawPortrait` in `client/cl_scrn.c`, `R_RenderFrameNative` in `renderer/r_view.c`, and
`R_SelectPortraitSequence` in `games/warcraft-3/renderer/mdx/r_mdx_render.c`), measured against Warcraft III 1.29.2
([#2800](https://github.com/saschb2b/open-work-work/issues/2800)). For the HP/MP labels beneath the portrait, see
[Portrait Hit Points](portrait-hit-points.md).

## Measured in 1.29.2

Two flat-map probes using `tools/parity/probes/step-shots-driver.py` (22 cases plus 13 edge cases, 1024×768 fullscreen
TFT) established the retail 1.29.2 rules:

| Case | Examples tested | 1.29.2 behavior |
| --- | --- | --- |
| Companion `_Portrait.mdx` | Footman (`hfoo`), Demon Hunter (`Edem`), Druids (`edot`, `edoc`), `Footman.MDL`, `Footman.MDX` | Companion `_Portrait.mdx` loads case-insensitively across `.mdl`/`.mdx` extensions and renders through its `CAMS` camera. |
| Tiered buildings & `animProps` | Scout/Guard/Cannon/Arcane Tower (`hwtw`/`hgtw`/`hctw`/`hatw`), Keep/Castle (`hkee`/`hcas`), Spirit/Nerubian Tower (`uzg1`/`uzg2`) | Selects the tagged portrait sequence (`Portrait Upgrade First/Second/Third`), falling back to untagged `portrait` when a model lacks upgrade tags (Tree of Ages `etoa`). |
| Runtime `AddUnitAnimationProperties` | Demon Hunter (`Edem`), Druid of the Talon (`edot`), Druid of the Claw (`edoc`) with `"alternate"` | Switches to the matching tagged portrait sequence (`Portrait Alternate AlternateEx` / `Portrait Talk Alternate AlternateEx`). |
| Embedded `CAMS`, no `Portrait` sequence | City Building (`ncbc`), Grain Warehouse (`ngwr`), Shimmering Portal (`hprt`), Destroyer Ship (`hdes`), Ancient of Wonder (`eden`) | Plays `Stand` (`Stand`, `Stand - 1`, `Stand - Var1`, lowercase `stand`), never `sequences[0]` (`Birth` or `Walk`). |
| Under-construction building | Constructing Farm (`hhou`) | Renders the finished building's `Portrait`, not `Birth`. |
| No `_Portrait.mdx` and no `CAMS` | Forgotten One Tentacle (`nfgt`), Tornado (`ntor`), doodad-model buildings (`DalaranRuinTower`, `City_Statue`, `WheelBarrel`) | Portrait well stays solid black; no fallback bounding-box camera is synthesized. |
| Unit vertex color | `SetUnitVertexColor` `(255,0,0,255)`, `(255,0,0,128)`, `(255,0,0,0)`; authored `UnitUI` `uclr`/`uclg`/`uclb` `(0,255,0)` | Full RGBA tint applies to the 3D portrait; alpha `0` hides the portrait while keeping the box clickable. |
| Invisible, melded, banished, phase-shifted or illusory unit | `Apiv`, `Agho`, `Binv`, `BOwk`, `Ashm`, `BHbn`, `Bpsh`, an own illusion | The portrait has exactly the body's tint for that player, and changes with it ([measured](unit-vertex-color.md#faded-units-and-their-portraits)). A Shade's is always half see-through. |

## Portrait light

Measured 2026-12-18 ([#2889](https://github.com/saschb2b/open-work-work/issues/2889),
[#2890](https://github.com/saschb2b/open-work-work/issues/2890)) from the pixels of a white sphere seen by three cameras,
with `tools/parity/probes/portrait-light.j` at 1024×768:

| Question | 1.29.2 |
| --- | --- |
| The light | One directional light toward (0.616, -0.484, 0.622) at full strength, plus ambient 0.33. The fit leaves 0.004 of root mean square error. |
| Does it follow the camera? | No. It is fixed in the model's space: the same sphere seen from +X, -Y and above fits one direction. |
| Does it follow the hour? | No. 12:00 and 0:00 draw the same pixels. |
| A model with a light of its own | Its light adds to the portrait's. Lego Wars' Magic Tower (an imported model with an omni light in its flame) shows its whole tower. |

`RDF_PORTRAIT` marks the HUD portrait's view (`SCR_LayoutDrawPortrait`), and `MDLX_SetLighting` puts `portrait_light`
before the model's own lights there. Before, a model's own light replaced the portrait's, so the Magic Tower was black
around its flame, and every other portrait was lit from the front. Menu scenes and the editor's model view keep their
previous light, which was not measured here.

**Enhanced lighting** (`r_lighting 1`) does not reach HUD portraits. Its relief is read off the texture at the
battlefield's scale, and a head filling the view came out in grey blotches two pixels wide.

To repeat it, pack the probe onto a flat map with `maptool -script`, make `h000` to `h004` from `hwtw` with
`maptool -objects` and give each an imported model with a `CAMS` camera, then run
`STEP_SHOTS=shots STEP_READY=portrait-light-ready.txt STEP_SECONDS=3 STEP_COUNT=14 tools/oww.py retail` with
`tools/parity/probes/step-shots-driver.py`, as for [portrait hit points](portrait-hit-points.md#how-it-was-measured).

## Portrait framing

Measured 2026-12-19 ([#2895](https://github.com/saschb2b/open-work-work/issues/2895)) with
`tools/parity/probes/portrait-frame.j` and the models `portrait-frame.py` builds: a white square of known size before a
green one, seen by cameras of 20 to 120 degrees. With empty console art the whole green rectangle shows.

| Screen | 1.29.2's rectangle | Focal length at 34.4 degrees: 1.29.2 | Ours | Ours before |
| --- | --- | ---: | ---: | ---: |
| 1024x768 | (265,620) to (380,729) | 260.2 | 259.2 | 295.9 |
| 1600x1200 | (414,968) to (594,1139) | 407.5 | 406.5 | 470.7 |
| 1920x1080 | (613,871) to (775,1025) | 367.1 | 364.7 | 423.5 |

- **Rectangle:** x 0.207, y 0.484, 0.090 wide and 0.0855 high in UI units (`WC3_HUD_PORTRAIT_*`). The console art
  covers its sides and top corners.
- **Field of view:** `FieldOfView` spans the diagonal of the portrait's own rectangle, so the vertical angle is
  `FieldOfView * height / diagonal`. All seven cameras fit it to 0.2 %. `R_GetModelCameraMatrix` uses it for
  `RDF_PORTRAIT` views. Menu scenes keep the 3/5 of a 4:3 frame
  ([camera field of view](main-menu-rendering.md#camera-field-of-view-issue-41)).
- **Transmissions:** the speaker's portrait follows the same rule, in the console's rectangle with the interface shown
  and in the cinematic panel's square (share 0.707, measured 0.705) with it hidden.

Our rectangle lands up to 2 pixels off, because `R_SetupViewport` cuts fractions where 1.29.2 rounds.

To repeat it: `portrait-frame.py build DIR`, pack the probe with `maptool -script`, make `h000` to `h006` from `hwtw`
with `maptool -objects` and `umdl` `war3mapImported\p0.mdx` to `p6.mdx`, and import the models, `white.blp` and
`green.blp` there with `maptool -imports`. For the rectangle also import `clear.blp` as
`UI\Console\Human\HumanUITile01.blp` to `06` and `HumanUIPortraitMask.blp`. Run it as the light probe above with
`STEP_READY=portrait-frame-ready.txt STEP_COUNT=10`, then `portrait-frame.py measure` on the first seven shots.

## Implementation contracts

- **Companion path and scope (`client/cl_configstrings.c`, `server/sv_media.c`):** `SV_RegisterMedia` normalizes both
  `.mdl` and `.mdx` extensions to lowercase `.mdx`. `CL_BuildPortraitModelPath` splits at the last dot in the
  basename (not `strstr(".m")`, which failed on uppercase `.MDX` and directories containing `.m`). `CL_ScopedFileExists`
  checks `CS_ASSET_SCOPE` and `CS_WORLD` before global archives so map-imported `_Portrait.mdx` files load during
  `CL_PrepLoading` and on LAN guests. Empty/unparseable placeholder `_Portrait.mdx` loads (`GetModelInfo` false) are
  released so embedded cameras on the main model remain usable.
- **Missing camera (`renderer/r_view.c`):** When `RDF_USE_ENTITY_CAMERA` fails `R_ExtractEntityCamera`, the pass
  restores `tr.render_phase` and `tr.viewDef` and returns without drawing, instead of substituting an identity
  view-projection matrix.
- **Sequence selection (`games/warcraft-3/game/hud/hud_infopanel.c`, `games/warcraft-3/renderer/mdx/r_mdx_render.c`):**
  `WritePortraitFrame` appends space-separated `ent->animation_props` to `"Portrait"` / `"Portrait Talk"`.
  `R_SelectPortraitSequence` scores sequences by primary family and non-numeric tags: `Portrait` with `Talk` and unit
  tags first (without crossing into unrequested `alternate`/`upgrade` forms), then `Portrait` without `Talk` keeping
  the unit's tags, then `Stand` with the unit's tags (matching 60 stock models that carry `CAMS` without a `Portrait`
  sequence), and `sequences[0]` only when neither family exists.
- **Vertex color and invalidation (`client/cl_scrn.c`, `games/warcraft-3/game/`):** `WritePortraitFrame` sends
  `HUD_PortraitTint` (`hud/hud_portrait.c`), the colour `G_UnitTint` gives this player's body of the unit, in
  `uiFrame_t.color` (clearing `frame.tex.index` to `0` at alpha `0` while keeping `+portraitcamera`), and
  `SCR_LayoutDrawPortrait` sets `entity.tint` and `entity.tint_valid` when `frame->color.a` is non-zero.
  `G_AddUnitAnimationProperties`, `SetUnitVertexColor`, and `JassSetUnitTint` call `G_InvalidateUnitPortrait`. A state
  that starts, fades or ends calls nothing, so `HUD_PortraitTintChanged` compares the tint once per frame and has the
  layer written again when it moved.
- **Faded models (`games/warcraft-3/renderer/mdx/r_mdx_geoset.c`):** a portrait below full alpha sorts its solid layers
  with the blended ones and the particles, [far to near](mdx-materials.md#portraits-and-menu-scenes-draw-a-plane-far-to-near).

## Verification

- `tools/oww.py test mdx-geoset 'mdx_geoset.an_entity_camera_*'` (order of layers)
- `tools/oww.py test mdx-ui 'mdx_ui.portrait_*'`
- `tools/oww.py test renderer-model 'renderer_model.portrait_*'` (light, Enhanced)
- `tools/oww.py test renderer-view 'renderer_view.*'`
- `tools/oww.py test core 'client_portrait.*'`
- `tools/oww.py test wc3-engine 'wc3_portrait_*'` (TFT and `--roc`)
