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

## Implementation contracts

- **Companion path and scope (`client/cl_configstrings.c`, `server/sv_main.c`):** `SV_ModelIndex` normalizes both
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
- **Vertex color and invalidation (`client/cl_scrn.c`, `games/warcraft-3/game/`):** `WritePortraitFrame` forwards
  `ent->vertex_color` in `uiFrame_t.color` (clearing `frame.tex.index` to `0` at alpha `0` while keeping
  `+portraitcamera`), and `SCR_LayoutDrawPortrait` sets `entity.tint` and `entity.tint_valid` when `frame->color.a`
  is non-zero. `G_AddUnitAnimationProperties`, `SetUnitVertexColor`, and `JassSetUnitTint` call
  `G_InvalidateUnitPortrait`.

## Verification

- `tools/oww.py test mdx-ui 'mdx_ui.portrait_*'`
- `tools/oww.py test renderer-view 'renderer_view.*'`
- `tools/oww.py test core 'client_portrait.*'`
- `tools/oww.py test wc3-engine 'wc3_portrait_*'` (TFT and `--roc`)
