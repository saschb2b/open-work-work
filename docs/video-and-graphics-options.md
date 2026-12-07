# Video and Graphics options

The main menu's Options screen has four pages: Gameplay, Video, Graphics and Sound. Video holds the display settings,
Graphics the image settings. Every row sets one archived cvar that applies at once: the renderer and the main loop read
them every frame, so nothing needs a restart or `vid_apply` except Display. The Gameplay and Sound pages are in
[Gameplay and Sound options](gameplay-and-sound-options.md).

| Page | Row | Cvar | Values |
|---|---|---|---|
| Video | Gamma | `r_gamma` | slider: Dark end 0.5, notch 1.0, Bright end 2.2 |
| Video | Display | `vid_mode`, `vid_native`, `vid_fullscreen` | a window of each fixed size, or Borderless (`menu_video_mode`) |
| Video | Frame Rate Limit | `com_maxfps` | 30, 60, 64, 120, 144, 165, 240, Unlimited (0) |
| Video | Vertical Sync | `r_vsync` | Off, On |
| Video | Render Scale | `r_render_scale` | 100, 90, 80, 75, 67, 50 percent (Android: its Display row) |
| Video | Upscaling | `r_upscale` | Bilinear (0), FSR 1 (1) |
| Graphics | Particles | `r_particles` | Low (0), Medium (1), High (2) |
| Graphics | Unit Shadows | `r_unit_shadows` | Off, Classic, Real-time |
| Graphics | Anti-aliasing | `r_fxaa` | Off, FXAA |
| Graphics | Texture Filtering | `r_anisotropy` | Off (1), 2x, 4x, 8x, 16x |
| Graphics | Sharpening | `r_sharpen` | Off (0), Low (25), Medium (50), High (100) |

The row tables are `video_rows` and `graphics_rows` in `games/warcraft-3/menu/screens/options_graphics.c`; a new
setting is one `OPT_ROW` line there. Each page has seven popup slots.

## Removed retail rows

Retail Video's Model Detail, Animation Quality, Texture Quality, Lights and Occlusion rows set cvars nothing read
(`r_model_detail`, `r_anim_quality`, `r_texture_quality`, `r_lights`, `r_occlusion`), so the rows and cvars are gone and
their frames carry the rows above:

- Model Detail: classic MDX models have no detail levels to choose from.
- Animation Quality: animation is always interpolated; lowering it saved CPU on 2002 machines only.
- Texture Quality: every retail texture fits any current card at full size. Texture Filtering is the texture setting
  that matters now.
- Lights: MDX light objects are parsed (`ReadLight`) but not drawn. A Lights row comes back with them.
- Occlusion: retail fades trees and buildings (`occH`, the occluder height in the destructable and unit data) that hide
  a unit. Not implemented; an Occlusion row comes back with it.

Retail's `GammaSlider` is now live: `OptionsMenu_RefreshGamma` writes `r_gamma` when it moves. The FDF hangs its "1.0"
notch (`GammaNotch`) 0.06 along the 0.287-wide slider; that share is where gamma 1 sits, read from the frames.

## Options rows

OptionsMenu.fdf has no Graphics page, so it is built from copies of retail frames (`OptionsGfx_Build`), once per load of
the FDF:

- The tab is `UI_CloneFrameTree(SoundBackdrop)`, renamed `GraphicsBackdrop`/`GraphicsButton`, placed where Sound was
  (below Video). Sound takes the step it had below Video, now below Graphics. Tab focus runs Video, Graphics, Sound.
- The page is a copy of `VideoPanel`. Every named retail frame in it becomes `Graphics<name>`
  (`GraphicsModelDetailMenu`, ...): `UI_FindFrame` and `UI_FindChildFrame` answer with the first frame of a name, and
  the map browser clones `ModelDetailMenu` by name. A popup's `PopupMenuFrame` follows its menu's new name; children
  named after templates keep their names.
- `OptionsMenu_TakePlace(row, slot, from, to)` moves rows up: a row takes the anchors `slot` has in the FDF, with those
  on `from` moved to `to`. Graphics row 0 takes Display's slot, row N the place AnimQuality has below ModelDetail, so
  the column keeps the FDF's spacing. Row 0's popup stays on the hidden Display label, as Display's popup does, so the
  popup column lines up with the Video page's whatever the labels say. Hidden frames still anchor others.

No geometry is written in C: positions and spacing all come from the FDF's own anchors.

### The taller right box

The box around the page buttons is `UI\Glues\SpriteLayers\TopRightPanel.mdx`, posed per screen, not an FDF frame. Its
`Options Stand` box holds three buttons (it ends at y 299 of 600 in a front orthographic render); `MainMenu Stand`
and `SinglePlayer Stand` end at y 419, room for five. `Options Birth` is a slide-in, not a resize, so it has no
four-button frame. The Options screen therefore asks for the right tab `UI_GLUE_OPTIONS_TALL`, which `glue_panels`
maps to the MainMenu family (Stand, Birth, Death) with `motion_main`'s travel; one row stays free.

```sh
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --info | grep SEQS -A64
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --front-ortho \
  --anim "MainMenu Stand" --once -o pose.png
```

## Post-processing

`R_BeginScaledView` (`renderer/r_main.c`) renders the world view into an offscreen colour texture when
`r_render_scale` is below 100 or a post effect is on (`R_PostWanted`: FXAA or sharpening). `R_EndScaledView` hands it to
`R_PostComposite` (`renderer/r_post.c`), which runs the passes `R_PostPlan` (`renderer/r_post.h`) picks, each a
full-screen triangle pair over `RBUF_TEMP1`:

1. FXAA (`r_fxaa`) at the render size: Lottes' console variant, four diagonal luma taps and a blur along the edge.
2. The upscale to the drawable: EASU (`r_upscale 1`), AMD FidelityFX Super Resolution 1's 12-tap edge-directed kernel,
   when the view is scaled; otherwise a bilinear copy where a pass is still needed.
3. RCAS (`r_sharpen`), FSR 1's sharpener, at the drawable size: `sharpness = exp2(-2 * (100 - r_sharpen) / 99)`.

With nothing to do the view is blitted as before. The last pass keeps to the view's clip rectangle and the UI is drawn
after it, so FXAA and sharpening never touch the HUD. `Post: <passes> WxH -> WxH` is logged once per change.

`R_PostGamma` runs in `R_EndFrame`: when `r_gamma` is not 1 it copies the drawable into a texture and draws it back
through `pow(c, 1 / gamma)`, UI included (clamped to 0.5..3). The programs compile the first time an effect is asked
for; a compile failure is logged and the view and frame stay unfiltered.

EASU and RCAS are GLSL ports of `ffx_fsr1.h` 1.0.2 under AMD's MIT licence (the notice is at the top of
`r_post.c`). FSR 2, 3 and 4 and Intel XeSS need DX12 or Vulkan and temporal inputs (motion vectors, a jittered
camera, history buffers) that the OpenGL renderer and the MDX pipeline do not produce; they would follow a Vulkan
backend. MSAA builds (`make MSAA=N`) skip the offscreen view and so the post chain; gamma still applies.

## Texture filtering and particles

- `r_anisotropy`: `R_InitTextureFormats` reads the driver's maximum (`GL_EXT/ARB_texture_filter_anisotropic`, 0
  without it). `R_UpdateAnisotropy`, every `R_BeginFrame`, re-applies a changed value to every cached texture;
  `R_SetBoundAnisotropy` gives each new mipmap chain (BLP, DDS) the current value.
- `r_particles`: `R_BeginFrame` sets `tr.particle_cut` (3/4, 1/2, 0), and `R_EmitParticles` and
  `R_EmitParticlesAtTime` scale every rate emitter's rate by `1 - cut`. Burst (squirt) emitters fire whole: thinning
  ThunderClap's ring would break its shape. `r_particles 0` no longer turns particles off.

## Verification

- `tools/oww.py test menu 'menu_fdf.options_video_and_graphics*'`: rows, cvars, the copy's names, tab placement, gamma.
- `tools/oww.py test renderer-model 'renderer_post.*'`, `'renderer_texture.anisotropy*'`,
  `'renderer_model.particle_quality*'`.
- Pictures: `tools/oww.py shot menu_options` with `+menu_video` or `+menu_options_graphics`, and a map with
  `+set r_render_scale 50 +set r_upscale 1 +set r_sharpen 50` against `r_upscale 0` (the log shows the `Post:` line).

The in-game Options page (Esc, `hud_menu.c`) still offers only Unit Shadows live; its rows are the retail ones.
