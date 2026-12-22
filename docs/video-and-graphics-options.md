# Video and Graphics options

The main menu's Options screen has six pages: Gameplay, Video, Graphics, Interface, Multiplayer and Sound. Video holds
the display settings, Graphics the image settings, Interface the client's presentation choices
([Gameplay and Sound options](gameplay-and-sound-options.md#the-interface-page)), Multiplayer what allies show each other
([the page](gameplay-and-sound-options.md#multiplayer-page)). The settings apply live except
Display (`vid_apply`) and HDR (restart for a new window format). The in-game Options dialog (Esc, Options)
offers the same rows except Display ([In-game Options](#in-game-options)). The Gameplay and Sound pages are in
[Gameplay and Sound options](gameplay-and-sound-options.md).

| Page | Row | Cvar | Values |
|---|---|---|---|
| Video | Gamma | `r_gamma` | slider: Dark end 0.5, notch 1.0, Bright end 2.2 |
| Video | Display | `vid_mode`, `vid_native`, `vid_fullscreen` | a window of each fixed size, or Borderless (`menu_video_mode`) |
| Video | FPS Limit | `com_maxfps` | 30, 60, 64, 120, 144, 165, 240, Unlimited (0) |
| Video | Vertical Sync | `r_vsync` | Off, On |
| Video | Render Scale | `r_render_scale` | 100, 90, 80, 75, 67, 50 percent (Android: its Display row) |
| Video | Upscaling | `r_upscale` | Bilinear (0), FSR 1 (1) |
| Video | FPS Display | `scr_showfps` | Off (0, default), Simple (1), Medium (2), Full (3) |
| Video | HDR | `r_hdr` | Off (0, default), On (1, restart) |
| Graphics | Particles | `r_particles` | Low (0), Medium (1), High (2) |
| Graphics | Unit Shadows | `r_unit_shadows` | Off, Classic, Real-time |
| Graphics | Lighting | `r_lighting` | Classic (0), Enhanced (1) |
| Graphics | Water | `r_water` | Classic (0), Enhanced (1) |
| Graphics | Anti-aliasing | `r_fxaa` | Off, FXAA |
| Graphics | Texture Filter | `r_anisotropy` | Off (1), 2x, 4x, 8x, 16x |
| Graphics | Sharpening | `r_sharpen` | Off (0), Low (25), Medium (50), High (100) |

The row tables are `video_rows` and `graphics_rows` in `games/warcraft-3/common/video_options.h`, shared by the main
menu (`options_graphics.c`) and the in-game dialog (`hud_menu_video.c`); a new setting is one `OPT_ROW` line there and
needs `CVAR_UI` where its cvar is registered (`common/cvar.c`) for the in-game dialog to set it. The main menu's pages
have seven popup slots. In game, Video uses six rows and Graphics uses seven (`ESC_ROWS`).

**FPS Display** shows local performance in the bottom left. Simple shows frames per second. Medium adds average
frame time in milliseconds and draw calls. Full also shows the slowest frame in the sample and submitted vertices,
triangles and instances. The setting is independent of FPS Limit. An existing config with `scr_showfps 1` selects
Simple on upgrade.

`SCR_DrawFPS` in `client/cl_fps.c` displays the first timed frame immediately, then updates timing every half
second. Turning it off clears the sample. The renderer counts are for the current frame at the point the client
calls `re.GetFrameStats()`, before the overlay and cursor. They include world and UI work. Indexed draws count
submitted indices and instanced draws multiply the vertex and triangle counts by the number of instances.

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

OptionsMenu.fdf has no Graphics, Interface or Multiplayer page, so each is built from copies of retail frames
(`OptionsGfx_Build`, one row of `opt_pages` in `options_graphics.c` each), once per load of the FDF:

- The tab is `UI_CloneFrameTree(SoundBackdrop)`, renamed `<page>Backdrop`/`<page>Button`, placed where Sound was
  (below Video for Graphics, below Graphics for Interface, below Interface for Multiplayer). Sound takes the step it had,
  now below the new tab. Tab focus runs Video, Graphics, Interface, Multiplayer, Sound.
- The page is a copy of `VideoPanel`; Multiplayer, which has checkboxes, is made of the Gameplay page's frames
  ([Multiplayer page](gameplay-and-sound-options.md#multiplayer-page)). Every named retail frame in a copy of
  `VideoPanel` becomes `<page><name>` (`GraphicsModelDetailMenu`, ...): `UI_FindFrame` and `UI_FindChildFrame` answer
  with the first frame of a name, and the map browser clones `ModelDetailMenu` by name. A popup's `PopupMenuFrame`
  follows its menu's new name; children named after templates keep their names.
- `UI_TakePlace(row, slot, from, to)` (`games/warcraft-3/common/stb_fdf.h`, used by both Options screens) moves rows up: a row takes the anchors `slot` has in the FDF, with those
  on `from` moved to `to`. Graphics row 0 takes Display's slot, row N the place AnimQuality has below ModelDetail, so
  the column keeps the FDF's spacing. Row 0's popup stays on the hidden Display label, as Display's popup does, so the
  popup column lines up with the Video page's whatever the labels say. Hidden frames still anchor others.

No geometry is written in C: positions and spacing all come from the FDF's own anchors.

### The taller right box

The box around the page buttons is `UI\Glues\SpriteLayers\TopRightPanel.mdx`, posed per screen, not an FDF frame. Its
`Options Stand` box holds three buttons (it ends at y 299 of 600 in a front orthographic render); `MainMenu Stand`
and `SinglePlayer Stand` go from y 101 to 419, room for five. `MultiplayerPreGameChat Stand` goes from y 28 to 424, room
for six, above the same OK and Cancel box. `Options Birth` is a slide-in, not a resize, so it has no taller frame. The
Options screen therefore asks for the right tab `UI_GLUE_OPTIONS_TALL`, which `glue_panels` maps to the
MultiplayerPreGameChat family (Stand, Birth, Death) with `motion_chatnav`'s travel. The retail column begins too low for
six tabs above OK, so `OptionsGfx_RaiseTabs` begins it one tab higher, as this box does: Video takes Gameplay's place and
Gameplay hangs above Video. The six tabs fill it: a seventh page needs a different way in, not another copied tab.

```sh
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --info | grep SEQS -A64
build/bin/mdxtool -mpq "$WC3DATA/War3x.mpq" -model 'UI\Glues\SpriteLayers\TopRightPanel.mdx' --front-ortho \
  --anim "MultiplayerPreGameChat Stand" --once -o pose.png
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

## HDR calibration

Enable HDR on the Linux desktop or in Gamescope, choose **Options → Video → HDR → On**, then restart the game.
Open **F10 → Options → HDR Calibration** on a map. Check for **HDR10** before adjusting anything.
If it says **SDR**, check the compositor, 10-bit window and MSAA requirements in
[HDR output](renderer-backend.md#hdr-output). An inactive output cannot show test patches or edit calibration.

Start with the slider at **Auto** on the far left. Use **Preview** to check the following in your usual room lighting.

1. **White** sets a comfortable brightness for normal whites, text and menus. Choose **White level**
   (`r_hdr_white`, 80–250 nits, default 160). Leave Gamma at its default for the first pass.
2. **Highlights** alternates the selected peak and 95% of it. If the checks disappear, lower the peak until
   they are just distinguishable. If they remain visible at every setting, the display may be rolling off
   highlights. Use Auto or the display's known peak. The test cannot measure a panel through dynamic tone mapping.
3. **Shadows** shows black followed by 0.005, 0.02, 0.05 and 0.1 nits. Look for increasing brightness towards the
   right. Which steps are visible depends on the panel and room. This is a check of the display's black level.
4. Return to **Scene**. Compare **Saved** and **Adjusted** on the same paused view. Editing a brightness setting
   returns to Adjusted. **OK** keeps the edits and **Cancel** restores the values from when Options opened.

Auto (`r_hdr_peak 0`) follows the reported peak. A reported 10,000 nits can describe the entire PQ range, so Auto
uses 1,000 in that case. The slider covers 300–10,000 nits, with more travel near common peaks. **Limited** means
the requested value exceeded the reported ceiling. The readout shows the effective value. Settings are local to
the player and shared across displays. The preview and comparison choices last only for the open dialog.

## Enhanced lighting

`r_lighting` (`lightingMode_t`, `renderer/r_local.h`) picks how the world is lit. Classic (0) is Warcraft III's:
per-vertex light summed and clipped at 1, linear fog. Enhanced (1) lights every pixel with a cooler, deeper fill, a
stronger key and material terms. The terrain (`sd_default`), models (`sd_model`), particles (`sd_particle`) and the
shadow splats (`sd_shadow_splat`, `wc3_shadow_splat`) read it; UI and unshaded layers are drawn as before.

- **Per view.** `R_SetSceneLight` (`renderer/r_view.c`) fills `tr.scene` (`sceneLight_t`): the mode, the eye, the
  sun's direction and colour. The eye is `inverse(viewProjection) * (0, 0, 1, 0)`, column 2 of the inverse divided by
  its w: the clip-space point every camera ray meets, so cinematic and entity cameras get theirs too; an orthographic
  view keeps the origin. The sun is the terrain light when it is directional, and `ambient` its ambient (for
  particles). The renderer copies it into the default, shadow-splat and particle programs, `MDLX_SetViewState` into
  the model programs, `R_W3ShadowShader` into the game's splats. Its uniforms are `u_lightMode`, `u_eye`, `u_toSun`,
  `u_sunColor` (`BZ_SCENE_UNIFORMS`; `UNIFORM_AT` in `renderer/shader_desc.h` names nested members).
- **Light** (`enh_lighting`, `BZ_ENHANCED_LIGHT_GLSL` in `renderer/r_enhanced.h`). The packed lights are display-scale
  multipliers tuned against Classic's clip, so they are summed on that scale as Classic sums them, then:
  - a soft terminator: Classic's `max(N.L, 0)` with its corner replaced by a parabola over N.L in -0.25..0.25;
  - light 0, the sun with the scene ambient folded in, trades fill for key: the fill is tinted cool
    (`ENH_SKY_TINT`, same luma), falls to half on faces looking down (walls 0.75), and on maps lit flatter than
    `ENH_FILL_SHARE` (ambient 22 % of lit ground's light) is pulled down by up to 35 %. What the fill gives up goes
    into the key, so flat lit ground keeps Classic's brightness; N.L is raised to 1.5 around flat ground's value, so
    sun-facing slopes and roofs brighten and grazing ones darken;
  - a knee instead of the clip (from 0.85 toward 1.25), and one decode to linear (squared).

  `enh_tone` then takes 12 % of the saturation off bright pixels (sunlit grass loses its neon), rolls the brightest
  channel off from 0.84 on screen with the hue kept, and encodes. Pure team red in sun becomes (.91 .15 .15). At
  night the weaker key contributes less reflected light. ACES and AgX were measured and darkened dusk and night
  by 30 to 60 %.

  **Indirect light** approximates light reflected from the environment. Where the key falls short of its flat,
  sunlit value, up to 28 % of the difference returns as cool skylight on upward faces and warm ground light
  underneath. The fraction scales with the brightness of the key. Fully lit flat ground retains its calibration.
  [Real-time shadows](architecture/model-shader.md#real-time-shadows) soften with caster distance before this step.
- **Material** (`enh_material`, `enh_relief`). Classic art has only colour textures, so the material is derived: a rim
  of extra light at grazing views of up-facing faces (zero on flat ground from the game camera), a broad sun sheen
  gated by the texel's darkest channel (pale stone, metal and bone shine; grass, cloth, gold and team colour do not),
  and painted relief from the change in texel brightness across the surface. Models and cliffs sample a smoother
  mip with a bias of 1.5. Ground tiles share a texture atlas, so that wider footprint could cross a tile edge.
  `_W3M_DrawWorld` sets `SURFACE_ATLAS` for ground and blight and restores `SURFACE_PLAIN` before splats.
  Atlas relief uses the existing colour sample at 65 % height. The alpha mask fades the slope at transitions
  and never contributes to height. The driver test in `tests/test_terrain_relief.inc` checks opposite slopes,
  a mask-only edge, plain splats and Classic lighting.
- **Water** (`r_water`, its own Graphics row; `enh_water`, `BZ_ENHANCED_WATER_GLSL`, `u_surface` water and
  `u_waterMode`). It is independent of Lighting: Enhanced water runs under Classic lighting too (the water surface
  alone goes through the Enhanced light), and Classic water under Enhanced lighting is the plain textured surface lit
  by `enh_material` like the ground. Stylised to read at the RTS camera. A
  physical version (Fresnel toward the fog colour, a mirror-angle glint) measured only 6 % darker than Classic on
  Plunder Isle: from 56° down the Fresnel share is ~7 %, the fog is close to the water's colour, and the day/night sun
  above and behind the camera is never at the mirror angle. Now:
  - depth from `v_color.a`, the Water.slk depth tint's alpha (0 at the dry rim): shallows lighter, greener toward the
    tint's brightest channel and clearer; deep water darker, more saturated and more opaque;
  - a sky from light 0 (cool ambient plus half the sun, as bright as the light, so night stays dark and black-fog
    maps reflect too), mirrored linearly more as a ripple tilts away: 0.27 on flat water at the game camera;
  - sparkle on the frame's painted highlights, 30 to 55 % above the frame's mean luma read from its smallest mip
    (`ENH_WATER_MEAN_BIAS`), so it moves with the animated frames wherever the sun stands;
  - a foam band along the rim, lit like a white surface. `enh_water` returns the blend alpha too.

  Tuned on Lordaeron's frames; other tilesets' frames may want `ENH_WATER_SPARKLE_LOW`/`HIGH`. A frame without mips
  has mean == texel, so sparkle and foam flecks vanish while reflection and depth stay. To see it in the game:
  `+set sv_cheats 1` and a `com_cmdfile` with `cmd give unit hgry -3800 -1500`, `camera move -3700 -1900`,
  `screenshot` on `Maps/(2)PlunderIsle.w3m`.
- **Particles** (`enh_particle_light`, `BZ_ENHANCED_PARTICLE_GLSL`). Batches drawn blended, opaque or alpha-keyed
  (smoke, dust, blood, debris) are lit: ambient plus a share of the sun that grows with the sun behind the puff and
  shrinks in its opaque core, never brighter than the texture. Additive and modulated batches (fire, magic) glow as
  authored. There is no shadow lookup at a particle yet.
- **Not yet.** Per-unit materials from the authored armor sound type (UnitUI and DestructableData `armor`: Flesh,
  Metal, Wood, Stone, Ethereal) would need the type per entity in the renderer, a network-contract question for the
  owner. Wet blood has no cue in the texel that does not also catch team colour.
- **Fog** (`BZ_ENHANCED_FOG_FUNCS`). The same start, end and authored colour: visibility `(1 - t^2)^2` instead of
  `1 - t`, so no onset line and no band at the fog wall, about as foggy on average, and still 0 at the end so the far
  clip stays hidden; the haze colour gains a `cos^4` glow around the sun (at most 0.04 in black fog, 0.12 in mid-grey),
  screened on so it only adds. Both keep `mix(haze, col, visibility)` with haze independent of the surface, which is
  what lets a shadow splat drawn black after the terrain land on the shadowed terrain's fogged colour.
- **What it looks like.** At the default camera: calmer grass, cool blue-grey shade, darker sides on trees, buildings
  and units, relief and sheen on rock and stone. Flat lit ground keeps Classic's brightness. The fog barely changes
  there, since it starts beyond most gameplay views and the sun glow needs a camera near the horizon.
- **Portraits** in the HUD stay Classic, with [1.29.2's portrait light](games/warcraft-3/unit-portraits.md#portrait-light):
  relief tuned for the battlefield drew grey blotches on a head filling the view. Menu scenes and the editor's model
  view follow the setting; `enh_key` takes the sun from light 0, so a unit's sheen follows its own environment light.

Tests: `tools/oww.py test renderer-view 'renderer_scene_light.*'` (eye, sun, mode, the programs carrying it) and
`tools/oww.py test renderer-model 'renderer_shader.shadow_receiver_contract'`. Pictures: `tools/oww.py shot` of a map
with `+set r_lighting 0` against `+set r_lighting 1`.

## Texture filtering and particles

- `r_anisotropy`: `R_InitTextureFormats` reads the driver's maximum (`GL_EXT/ARB_texture_filter_anisotropic`, 0
  without it). `R_UpdateAnisotropy`, every `R_BeginFrame`, re-applies a changed value to every cached texture;
  `R_SetBoundAnisotropy` gives each new mipmap chain (BLP, DDS, and PNG/TGA through
  [UI image filtering](renderer-backend.md#ui-image-filtering)) the current value.
- `r_particles`: `R_BeginFrame` sets `tr.particle_cut` (3/4, 1/2, 0), and `R_EmitParticles` and
  `R_EmitParticlesAtTime` scale every rate emitter's rate by `1 - cut`. Burst (squirt) emitters fire whole: thinning
  ThunderClap's ring would break its shape. `r_particles 0` no longer turns particles off.

## In-game Options

The Esc dialog is game-authored (`games/warcraft-3/game/hud/hud_menu_video.c`, sent with `svc_window`), so the game
never sets a cvar: each control's action names the cvar and its values, and the client sets it
([Server-authored cvar controls](architecture/client-windows.md#server-authored-cvar-controls)). Every cvar the dialog
sets carries `CVAR_UI`.

- **Video.** `EscMenuOptionsPanel.fdf`'s `VideoPanel` has Gamma, four popup rows (`<slot>Label` and
  `EscOptions<slot>Menu`, slots Particles, Lights, Shadows, Occlusion) and five read-only text rows (Resolution, Model
  Detail, Animation Quality, Texture Quality, Spell Filter), which are hidden. The popups take `video_rows`.
  The remaining rows copy Occlusion below the fourth, as on Graphics. Android omits Render Scale here.
- **HDR Calibration.** `hud_menu_hdr.inc` copies the untouched VideoPanel before Video hides its text rows. It reuses
  the original slider, popups, readouts, OK and Cancel. The last unused Network button opens this page with
  `wc3_menu_options_video hdr`. The client fills the output status and live peak locally.
- **Gamma.** `local_cvar_slider r_gamma 0:0.5 <notch>:1 1:2.2`: the main menu's scale, with the notch share read from
  `GammaNotch`'s offset over `GammaSlider`'s width (`OptionsGammaNotch`, 0.027125 / 0.125 in the TFT FDF).
- **Popups.** `local_cvar_popup <cvar> <value per row>`, e.g. `local_cvar_popup com_maxfps 30 60 64 120 144 165 240 0`.
- **Graphics page.** A copy of `VideoPanel` named `GraphicsPanel`, with the slider hidden, its rows in the Video
  page's places, and a fifth, sixth and seventh row copied from Occlusion, each placed below the one before
  (`UI_TakePlace(copy, Occlusion, Shadows, <row above>)`). The seven rows end above OK and Cancel. `GammaLabel`
  stays shown with no text: the first row hangs from it, and a hidden frame is not written, so the anchor would fall
  back to the panel. In Gamma's own place the first popup touched the title.
  `UI_SetGameMenuOptionsPage` shows it for `MENU_OPTIONS_GRAPHICS`; the command is `wc3_menu_options_graphics`.
- **Interface page.** Built the same way (`InterfacePanel`, `gameplay_rows`), shown for `MENU_OPTIONS_INTERFACE` by
  `wc3_menu_options_interface`.
- **Multiplayer page.** Checkboxes under two headings, copies of the Gameplay page's frames (`EscBuildLines`,
  [Multiplayer page](gameplay-and-sound-options.md#multiplayer-page)), shown for `MENU_OPTIONS_MULTIPLAYER` by
  `wc3_menu_options_multiplayer`. All three added pages are rows of `esc_pages` (`EscBuildPage`, `EscBuildTab`);
  `UI_GameMenuCopiedPanel(o, "Graphics")` finds a page's panel.
- **Tabs.** A copy of `VideoButton` per page (`GraphicsButton`, "G**r**aphics", hotkey R; `InterfaceButton`,
  "**I**nterface", hotkey I; `MultiplayerButton`, "**M**ultiplayer", hotkey M) where Sound was. Sound and Network are
  copied after each tab and placed one step down; the earlier ones are hidden and `hud.options.SoundButton`/`NetworkButton`
  point at the last copies. Retail's dialog has room for six buttons above Previous Menu, and these are seven, so while
  the list of pages shows it is one button and its gap taller (`UI_GameMenuPageListGrow`). No page grows with it.

Two rules of the wire layout shape this, and the test checks them on every page:

- A window carries only shown frames, written depth first in frame order, and an anchor resolves only to a frame
  written before it (`FindFrameNumber` in `hud.c`); any other falls back to the parent. So nothing may hang from a
  hidden frame or from a later copy, which is why Sound and Network are copied rather than moved below the tab. The
  main menu's trick of keeping its popup column on a hidden label does not work here.
- The popup column hangs from the first label's right edge, which the client sizes to its text. A first label longer
  than retail's ("Particles:") pushes the popups past the dialog's border, so the first rows say "FPS Limit:" and
  "Particles:".

## Verification

- `tools/oww.py test menu 'menu_fdf.options_video_and_graphics*'`: rows, cvars, the copy's names, tab placement, gamma.
- `tools/oww.py test menu 'menu_options_layout*'`: no page's control lies below the lowest row retail laid out on it,
  the Interface page holds every `gameplay_rows` row, and the six tabs sit above OK.
- `tools/oww.py test wc3-engine 'wc3_options_video.*'` (and `--roc`): the in-game rows' actions, the Graphics and
  Interface pages and tabs, anchors that resolve on the wire, and both commands; `'wc3_options_multiplayer.*'` the
  Multiplayer page's.
- `tools/oww.py test core 'net.window_cvar*'`: the client stores popup values and maps slider stops.
- `tools/oww.py test core 'client_hdr.*'` exercises display limits, inactive controls and Escape during calibration.
- `tools/oww.py test core 'screen.fps*'` checks the overlay levels, frame timing and reset through `SCR_UpdateScreen`.
- `tools/oww.py test commands 'commands.video_and_graphics*'`: the cvars carry `CVAR_UI`.
- `tools/oww.py test renderer-model 'renderer_post.*'`, `'renderer_texture.anisotropy*'`,
  `'renderer_model.particle_quality*'`.
- Pictures: `tools/oww.py shot menu_options` with `+menu_video` or `+menu_options_graphics`, and a map with
  `+set r_render_scale 50 +set r_upscale 1 +set r_sharpen 50` against `r_upscale 0` (the log shows the `Post:` line).
  The in-game pages: start a map with `+set com_cmdfile <file>` whose lines are `wait 700`, `cmd menu`, `wait 20`,
  `cmd wc3_menu_options`, `wait 20`, `cmd wc3_menu_options_graphics`, `wait 30`, `screenshot`, `quit`
  ([running the game](running-the-game.md)); with `OWW_UI_TEST=1`, `click_at <x> <y>` opens a popup.
