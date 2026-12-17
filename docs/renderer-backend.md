# Renderer Frontend/Backend Split

Tracking (upstream OpenRealm): [#89](https://github.com/corepunch/open-realm/issues/89) (implement),
[#93](https://github.com/corepunch/open-realm/issues/93) (research). Packed shader
contracts: [model-shader.md](architecture/model-shader.md). Platforms:
[build-and-renderer-platforms.md](build-and-renderer-platforms.md).

## Problem

GL state changes (`glEnable`, `glDisable`, `glBlendFunc`, `glDepthMask`, `glDepthFunc`, `glColorMask`, `glCullFace`, `glPolygonOffset`, `glBlendEquation`, etc.) are scattered across every draw function in the renderer. Every 2D draw, every terrain pass, every model render, and every fog-of-war composite sets its own GL state inline via `R_Call(gl...)` before each draw call.

### Current call inventory

| State | Unique call sites |
|-------|-------------------|
| `glEnable(GL_CULL_FACE)` | 6 (engine) + 4 (game) |
| `glDisable(GL_CULL_FACE)` | 8 (engine) + 5 (game) |
| `glEnable(GL_DEPTH_TEST)` | 3 (engine) + 5 (game) |
| `glDisable(GL_DEPTH_TEST)` | 4 (engine) |
| `glDepthMask` | 3 (engine) + 10 (game) |
| `glDepthFunc` | 3 (engine) + 3 (game) |
| `glBlendFunc` | 10 (engine) + 12 (game) |
| `glColorMask` | 3 (engine) + 1 (game) |
| `glEnable(GL_BLEND)` | 6 (engine) + 8 (game) |
| `glPolygonOffset` | 0 (engine) + 4 (game) |
| `glBlendEquation` | 2 (engine) |
| `glEnable(GL_SCISSOR_TEST)` | 2 (engine) |
| **Total** | **~85 scattered GL state calls** |

Consequences:
- Same state is set repeatedly across unrelated draw functions (e.g. `glDisable(GL_CULL_FACE)` + `glEnable(GL_BLEND)` + `glBlendFunc(SRC_ALPHA, ONE_MINUS_SRC_ALPHA)` appears in `R_DrawChar`, `R_DrawFill`, `R_DrawImageBatch`, `R_DrawWireRect`, `R_DrawBoundingBox`, `R_DrawMinimapCameraRect`).
- No way to know what state a function expects vs. what state it leaves behind.
- State changes between consecutive identical surfaces are never skipped.
- The WC3 game renderer duplicates the same boilerplate.

## View ownership

`R_RenderFrame()` (`renderer/r_view.c`) leaves the latest world view in `tr.viewDef` for HUD projection consumers.
Scenes carrying `RDF_NOWORLDMODEL` borrow that state only for their render and restore the complete prior view on
both the entity-camera and general rendering paths. Resetting GL viewport/scissor state is a separate operation.
This preserves the gameplay projection, frustum, viewport, flags, and lighting across portrait draws. The regression
and runtime evidence are documented in [WC3 minimap camera outlines](games/warcraft-3/alerts-and-minimap-pings.md#camera-outline-and-portrait-view-ownership).

Every `R_RenderFrame()` first forgets the program and texture binding caches (`R_ForgetGLBindings`, `r_shader.c`):
another GL owner, the editor's Nuklear pass, binds its own program and textures between two views of one frame, and
a view that trusted the caches drew with that program ([model views](editor/import-preview.md#model-views)).
`R_BeginFrame` still resets them once per frame, with the `r_program_cache` and `r_texture_bind_cache` switches.

### The particle clock of an isolated view

A view with `RDF_ISOLATED_PARTICLES` keeps its particles in a scene of its own, one per `instance_id`. PRE2 and PREM
emission and particle ageing both step by `viewDef.deltaTime`. The HUD portrait (`SCR_LayoutDrawPortrait`), the
menu's model views and the cinematic portrait zero their `viewDef`, so that step was 0: their emitters never fired. The
Wisp portrait lost the cyan dust that covers its face in 1.29.2 and showed its red team glow instead (#2034).

Each scene now remembers the `time` of its last draw. A view that brings no `deltaTime` of its own is stepped by the
time since then. A new scene starts at 0. Emission clamps a long gap to 100 ms by itself (`R_EmitParticles`). Callers
that pass a step keep it: the glue background and the movie view do. Test:
`renderer_view.an_isolated_view_without_a_step_ages_its_particles_by_the_time_since_it_last_drew`.

## Alpha-key coverage contract

The shared renderer requests the compile-time `MSAA=0/2/4/8` sample count before creating the SDL
window; the bandwidth-safe default is zero. After context creation it logs both SDL's returned attributes and OpenGL's
`GL_SAMPLE_BUFFERS`/`GL_SAMPLES`; the latter determine `tr.msaa_samples`. Context creation
is retried without MSAA only when the requested multisample visual is unavailable, and
that downgrade is logged.

MDX and alpha-key particles share one material contract:

- an `MSAA=0` fragment shader discards below the authoritative cutoff; an MSAA
  build remaps the edge with `smoothstep`/`fwidth`;
- with a multisampled target, `R_SetAlphaKeyState(true)` disables blending, enables
  `GL_SAMPLE_ALPHA_TO_COVERAGE`, and retains depth writes;
- if an MSAA build cannot obtain a multisampled context, it logs the downgrade and uses
  ordinary alpha blending with depth writes disabled; an `MSAA=0` build uses hard discard
  and depth writes;
- every non-alpha-key material path and frame start disables alpha-to-coverage so the
  state cannot leak into true blended, additive, UI, or terrain passes.

Alpha-to-coverage is for cutout coverage, not general order-independent transparency.
True blended and additive material modes keep their existing blend/depth contracts.
See [Build And Renderer Platforms](build-and-renderer-platforms.md) for build commands and the GLES3 contract.

## HDR output

The game requests `VID_HDR` at startup for `r_hdr 1`. See [Linux HDR build](build-and-renderer-platforms.md#linux-hdr-build)
and [calibration](video-and-graphics-options.md#hdr-calibration). SDL prefers native Wayland for this request unless
the player set `SDL_VIDEODRIVER`. The renderer verifies a 10-bit drawable and requires MSAA off. X11, other platforms,
an unavailable float target or shader, and a compositor reporting no headroom use SDR. Look for `HDR:` in the log.

- `r_hdr_display.h` isolates the window system. `r_hdr_wayland.c` checks the
  [Wayland color manager](https://wayland.app/protocols/color-management-v1) for parametric Rec.2020 and PQ.
  It waits for the image description and the surface's preferred luminance range. A preferred-description change
  invalidates the old peak immediately. When the standard protocol lacks the required capabilities, Gamescope's
  [frog protocol](https://github.com/ValveSoftware/gamescope/blob/master/protocol/frog-color-management-v1.xml)
  supplies the active transfer function and peak. Surface tagging and the matching pixels commit together at swap.
- `R_HDRBegin` redirects drawing to RGBA16F. Scale and post targets follow its precision. Enhanced lighting retains
  bright peaks and additive passes can exceed white. `R_HDRCaptureScene` records the filtered world before the HUD.
  During composition, each channel may exceed white only up to the world value under it. A menu with no world gets
  no extra brightness. The original SDR path still uses its own targets and gamma pass.
- `r_hdr_tone.h` applies gamma up to white, decodes extended sRGB, then scales linear RGB together to roll off just
  the excess above paper white towards the peak. The final pass converts Rec.709 to Rec.2020 and encodes ST 2084
  against 10,000 cd/m². Calibration patterns enter directly in nits before encoding, bypassing artistic adjustments.

Run `python3 tools/oww.py test renderer-shadow-pixels` for RGB10_A2 readback of the actual GLSL, including the
calibration levels. `r_hdr_preview 1` is an SDR diagnostic that marks world highlights above white in orange.
JPEG captures show the layout and normalized patches. Only a meter on the target display can verify emitted nits.

## UI image filtering

A UI image samples its mip chain when it is drawn below its size, as model and terrain textures do: icons, FDF
backdrops, the minimap and launcher art no longer alias and shimmer at 1280x720 and below. Magnified and 1:1 texels
stay plain `GL_LINEAR`, so art drawn at or above its size is as sharp as before.

- **One count says what a texture can sample.** `texture_t.levels` holds the mip levels uploaded without a gap from
  level 0; every chain goes through `R_SetMipChain` (`renderer/r_texture.c`), which sets `GL_TEXTURE_MAX_LEVEL`, the
  minification filter and anisotropy. BLP and DDS upload their own levels; JPEG, PNG and TGA (`R_LoadTextureSTB`) get one
  from `glGenerateMipmap`, core in GL 3 and GLES 3. A level that follows a missing one is logged and left out: GL
  samples an incomplete chain as black.
- **One function sets wrap and filters.** `R_SetTextureSampling(texture, wrapS, wrapT, mips)` keeps both in the
  `r_tex_params` cache; the UI batch (`R_DrawImageBatchEx`) and `R_SetTextureWrap` (models, terrain, lightning) both
  call it, so a texture shared between the two keeps its mips whichever drew it last.
- **Atlases keep level 0.** A backdrop's edge file packs its 8 strips side by side, and the smaller levels blend each
  strip into its neighbours, which shows as a line of the next strip along an edge. `R_DrawBackdrop` draws edges with
  `drawImageBatchParams_t.atlas`, which samples level 0 only, as every UI image did before. Padding the strips would
  need a re-laid copy of every edge file, and clamping the level per texture would also clamp it for any other use.
- **History.** 001b4360a, a menu rendering fix, forced plain `GL_LINEAR` on every UI draw without saying why. It
  turned every UI image's mips off; it also let a BLP whose chain had a gap draw, which the gap check above keeps.

## Loading spinner

`re.DrawLoadingIndicator` (`renderer/r_spinner.c`) draws the launcher's busy marks: a ring whose alpha ramps once
around it, one turn per 900 ms. Its side is `max(0.11 × rect, 0.006)` FDF units, so the launcher's 14-20 px rects
all draw the 0.006 floor: 7 px at 720p, 14 at 1440p, 22 at 2160p.

- It is rasterized at that side in device pixels (`tr.drawableSize / R_UISceneRect()`), with the turn baked into
  the pixels, and drawn unrotated on whole pixels, so each texel covers one pixel and nothing resamples it. Each edge
  is a one-pixel box filter, and so is the head's hard edge.
- `TEX_LOADING_INDICATOR` starts empty; a draw re-bakes it when the side or the time changed. A second draw in the
  same frame at the same side reuses it. The cost is one small `glTexImage2D` a frame while a spinner shows.
- Do not go back to a fixed texture on a rotated quad: until this change a 128 px texture shrunk 6-18 times with
  `GL_LINEAR` and no mipmaps. Each frame sampled different texels, so the ring shimmered as it turned. Mipmaps
  would only blur it.
- `make test-renderer-view` (`renderer_spinner.*`, `tests/test_renderer_spinner.c`) checks the baked side, the
  whole-pixel placement and that a quarter of the turn later the pixels are the first image turned a quarter.

## Renderer profiling cvars

Use `r_stats 1` to print one averaged line per second:

```text
[R_STATS] fps=... draws=... vertices=... triangles=... instances=...
```

`R_STATS` counts every renderer draw submission, including UI, minimap, fog, particles,
models, terrain, and instanced amplification. `instances` is the sum of each draw's
instance count; non-instanced draws contribute one. Use the pass toggles to isolate
view-dependent costs without changing asset loading or simulation:

| Cvar | Default | Draws |
|---|---:|---|
| `r_entities` | 1 | Snapshot entities |
| `r_mdx_instancing` | 1 | Instanced unit batches (`0` draws every unit one layer at a time, for comparisons) |
| `r_particles` | 2 | Rate emitters' share: `0` a quarter, `1` half, `2` all ([options](video-and-graphics-options.md#texture-filtering-and-particles)) |
| `r_fogofwar` | 1 | Fog-of-war passes |
| `r_vsync` | 0 | SDL/OpenGL presentation interval (`0` uncapped request, `1` display synchronized) |

Launch with `+set r_stats 1`, then toggle one pass at a time in the console, for example
`set r_entities 0` or `set r_fogofwar 0`. Compare both FPS and draw counts; restore each
toggle before testing the next so effects do not overlap.

Renderer cvars are registered during common initialization, so the shorter Quake-style
console form is also valid: `r_entities 0` and `r_stats 1`. `set` remains useful
for creating an ad-hoc cvar; renderer controls must not rely on that side effect.

With `r_stats 1` the Warcraft III renderer adds one line per second about its instanced units
([instanced models](architecture/model-shader.md#instanced-models)):

```text
[MDX_INSTANCES] frames=... instances=... shared=... reused=... records=... batches=... refused=...
```

`instances` are units whose matrix went into the instance texture, `shared` of those reused another unit's
bone palette (same animation sample), `reused` are alpha-pass units drawn from the solid pass's pose,
`records` are queued geoset layers and `batches` the instanced draws they became. `refused` counts units
drawn one by one because the instance texture was full.

The FPS overlay uses one batched system-font submission and displays
`FPS ##  Drawcalls ##`; its draw count is captured before the overlay itself.

## Target API shape

Do **not** emulate OpenGL 1.x (`glEnable(GL_LIGHTING)`, fog modes, texture-env, uber-shader permutations).
Call-site `glUniform*` is already gone (`shader_desc_t` + typed `state` + `R_ApplyShader`). The remaining work
follows Sebastian Aaltonen's thin-pipeline / root-struct design, mapped onto the current OpenGL 3.1 / GLES3
backend. Upstream OpenRealm issues: [#89](https://github.com/corepunch/open-realm/issues/89),
[#93](https://github.com/corepunch/open-realm/issues/93). Source:
[SebAaltonen, 2026-09-03](https://x.com/SebAaltonen/status/2095562458467287266).

| Steal | Meaning here |
|-------|----------------|
| Root struct + one push | One `alignas(16)` C struct shared with the shader: transforms, material, texture indices. Fill a stack/bump copy and upload once (UBO / persistent-mapped buffer today; push constants later). |
| Thin pipeline objects | Graphics pipeline = shaders + color/depth formats + a small raster blob (blend, depth write/test, cull, write mask). One short create call. |
| Blend/depth as small objects | Attached at pipeline create. On GL they can also change cheaply; the backend diffs them with a Doom 3-style bitmask. Not a giant opaque PSO. |
| Texture/sampler heap | 32-bit indices in the root struct. No per-draw `glBindTexture` storm. GLES without bindless needs an explicit, logged strategy. |
| 64-bit GPU pointers | Not required on GL/GLES. Do not block #89 on `vkCmdPushDataEXT` or buffer device address. |

Lighting, fog, and grass stay packed data in the root struct (`MODELLIGHTING`, `uGrassParams`, model fog flags).
See [model-shader.md](architecture/model-shader.md). They are not public `lightingEnabled` / `fogMode` bits that pick shader permutations.

Typical draw shape: bind pipeline if changed, push root once, draw.

## Backend state cache (Phase 1 of #89)

Doom 3's `R_*` / `RB_*` split and `GL_State(uint64)` XOR remain the **GL implementation** of cheap blend/depth/cull
packets. Frontend never issues `glEnable` / `glBlendFunc` / `glDepthMask`. Backend owns those calls.

```
backEndState_t:
    uint32  glStateBits;      // packed blend/depth/color-mask
    GLenum  faceCulling;
    GLenum  depthFunc;
    DWORD   polygonOffsetScale, polygonOffsetBias;
    DWORD   blendEquation;
    DWORD   activeTextureUnit;
    DWORD   currentPipeline;
    DWORD   currentVAO;
    DWORD   currentFBO;
    RECT    currentScissor;
```

```c
void RB_State(uint32 bits);
void RB_Cull(GLenum mode);
void RB_PolygonOffset(float scale, float bias);
void RB_BlendEquation(GLenum eq);
void RB_Scissor(LPCRECT r);
void RB_BindVAO(DWORD vao);
void RB_BindFBO(DWORD fbo);
void RB_SetViewport(LPCRECT r);
```

Each helper compares against the cached value and only issues the GL call on delta. Later phases in #89
add thin pipeline objects, the root-struct push, and the texture heap. Surface sorting (by pipeline +
blend/depth bits) waits until draws are no longer immediate.

## Key constraints

- `R_Call(gl...)` stays for diagnostics; `RB_*` uses it internally.
- `refExport_t` is the client/renderer ABI. After changing its layout, run `make build` before launching;
  `make test` may rebuild a renderer dylib without relinking an existing game executable, and mixing those
  artifacts dispatches calls through the wrong function-table slots. New members go at the end.
- `GetTextureGLName(texture)` returns a loaded texture's GL name for a caller that draws in the renderer's context
  with its own GL code: the map editor's Nuklear backend draws World Editor's toolbar and palette icons with it
  ([editor.md](editor/shell.md)). Nothing in the game or the client uses it.
- `UpdateMapFile(name, data, size)` hands the renderer a changed file of the map it draws, so it
  redraws without registering the map again. The WC3 renderer takes `war3map.w3e` only: it compares the new vertices
  with its own and rebuilds just the changed segments through the terrain deformation's dirty-segment path
  ([terrain deformation](games/warcraft-3/terrain-deformation.md)); a different header, a map without whole 32-cell
  segments or any other file is refused and logged. The map editor's Advanced menu uses it
  ([editor.md](editor/terrain.md)); the game never does.
- `UpdateMapFilePart(name, part)` (after it, the last member) is the same for a file that is a grid of records when
  only a rectangle of them changed: `mapFilePart_t` holds the whole file and the rectangle. The WC3 renderer takes
  `war3map.w3e` so: it reads the rectangle's vertices in place and redoes only what stands on them (segments, camera
  heights around them, shore waves when water is near), so a brush stroke on a 256 by 256 map costs what a stroke on
  a 64 by 64 one does ([stroke cost](editor/terrain.md#stroke-cost)). A rectangle off the map is refused and logged.
- Pipeline/root types live in the renderer (`r_backend.h` via `r_local.h`).
- Callers never reference `progid` or uniform locations. `shader_desc_t` remains the GLSL grammar until
  the root-struct push replaces per-field `glUniform*`.
- One representation per shader concept: no zero-count modes or parallel fallback uniforms.
- macOS GL 4.1, desktop GL 3.1, and GLES3 Mali-G31 each need an explicit transport. Missing extensions
  are logged; do not silently demote to a bind loop and call it bindless.

## Files for the state-cache step

| File | Action |
|------|--------|
| `renderer/r_backend.h` | **New** — `backEndState_t`, pipeline/root types, `RB_*` |
| `renderer/r_backend.c` | **New** — cache, later pipeline bind + root push |
| `renderer/r_local.h` | `#include "r_backend.h"` |
| `renderer/r_main.c`, `r_draw.c`, `r_fogofwar.c`, `r_particles.c`, `r_ents.c` | `RB_*` instead of raw GL state |
| WC3 game renderer | Same; listed in #89 |

## Verification

1. `make clean && make` — no warnings.
2. Visual: WC3 ROC and TFT; load a map. `+screenshot N +com_frame_limit`.
3. `rg 'gl(Enable|Disable|BlendFunc|DepthFunc|DepthMask|ColorMask|CullFace|PolygonOffset|BlendEquation)\b' renderer/ games/*/renderer/` — only inside `r_backend.c`.
4. `r_stats 1` on a known scene so draw count does not regress silently.
