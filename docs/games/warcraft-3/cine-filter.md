# Cine filter

The JASS cine filter (`SetCineFilter*`, `DisplayCineFilter`, and Blizzard.j's `CinematicFadeBJ` built on it) is a
textured overlay over the world, under the HUD.

## Who does what

- **Game.** `games/warcraft-3/game/core/g_main.c` interpolates the filter's colour and UV box at the server tick
  (`G_CineFilterColor`, `G_CineFilterUV`) and writes the results into `player_t`: `cinefilter_image`,
  `cinefilter_color`, `cinefilter_blendmode`, `cinefilter_uv`, `cinefilter_texmapflags`.
- **Client.** `SCR_SetupViewBlend` (`client/cl_scrn.c`) copies them into the view's `blend` (`viewBlend_t`, `client/tr_view_blend.h`).
  `SCR_ViewBlendRect` gives the band the picture spans: the canvas scene's whole width, from `UI_VIEW_BLEND_TOP` to
  `UI_VIEW_BLEND_BOTTOM` (`games/warcraft-3/common/ui_constants.h`) of its height. The quad itself covers the whole
  scene, with the texture coordinates carried on past the band's edges, so the picture keeps the band and its edge
  rows clamp (or repeat, as the filter's wrap says) above and below it ([beside the bars](#beside-the-bars)).
- **Renderer.** `R_DrawViewBlend` (`renderer/r_draw.c`) draws one quad over `viewDef.blend.rect` after the world and
  before the 2D UI; an empty rectangle covers the whole UI scene.
- **Game renderer.** `R_SetupEnvironmentLighting` (`games/warcraft-3/renderer/r_game.c`) lights the view's copy of
  `blend.color` with the terrain light (`R_W3LitViewBlend`) before the view draws.

## The rectangle 1.29.2 uses

Measured 2026-12-13 ([#949](https://github.com/saschb2b/open-work-work/issues/949)): the filter takes the whole
width, from under the top bar (0.02 of the 0.6 canvas) to the console's top (0.47, which is 0.13 above the bottom).

- Battleships Crossfire 4.70's `CinematicFadeBJ` to `BSCFX.blp` at 800x600: the picture's rows at v 0.092 and 0.893
  drew at y 61 and 422, so it spans y 19.5 to 470.
- `tools/parity/probes/cinefilter-rect.j` (an opaque red filter on `White_mask.blp`) at 800x600 and 1280x720: red
  over the full width, from under the top bar down to the console's battlements, at 0.02 to 0.47 of the height at
  both sizes.

Open Work Work covered the whole window until then, so a picture's lower part lay behind the console. A uniform mask
looks the same either way at 4:3 (the console's art hides the overhang); a picture shows the difference, as the
probe does with `Panda-n-Cub.blp` in place of `White_mask.blp`.

### Beside the bars

On a window wider than 4:3 1.29.2 draws console side art beside the console and the upper bar; ours shows the world
there ([the owner's choice](../../architecture/ui-canvas.md#the-world-shows-beside-the-console)). A quad over the
band alone left those four corners lit under a dialog's dim or a fade to black
([#1349](https://github.com/saschb2b/open-work-work/issues/1349)): at 1280x720 with a script dialog shown
(a flat map, noon, Footmen along the window's top and bottom) the corners read 114 and 139 of 255 beside the dimmed
world's 54, where retail's dimmed world read 55. The quad now covers the whole scene, and the corners read 43 and 53.
Inside the HUD root nothing changes: the console and the upper bar cover the rows outside the band, and
`SCR_DrawWorldMask` blacks out the rest. Test: `test core 'client_canvas_dim_corners.*'`.

Commands, with the probe packed onto a flat map (`maptool -script FLAT.w3x ... -j cinefilter-rect.j -save cine.w3x`):

```sh
STEP_SHOTS=build/cine-800 STEP_READY=cine-ready.txt STEP_SECONDS=3 STEP_COUNT=1 \
  tools/oww.py retail cine.w3x --fullscreen --size 800x600 --result cine-done.txt \
  --driver "python3 tools/parity/probes/step-shots-driver.py"
tools/oww.py shot Maps/cine.w3x --home HOME --size 800x600 --frame 300   # the map in HOME/warcraft-3/Maps
```

## The colour under the day/night light

1.29.2 draws the filter's colour lit as flat ground under the terrain DNC light
([#1005](https://github.com/saschb2b/open-work-work/issues/1005)):

colour × (sun colour × intensity × the sun's height + ambient colour × ambient intensity), clamped to 255,

where the sun's height is the z of the direction toward the light. DNCLordaeronTerrain has intensity 1.3, ambient
intensity 0.2, and a sun 0.616 high. In MDX, `KLAC` is the light's colour track and `KLBC` its ambient colour track. An
opaque white filter on `White_mask.blp` (`tools/parity/probes/cinefilter-tint.j`, Lordaeron, 800x600):

| Time of day | 1.29.2 | Open Work Work | Before #1005 |
| --- | --- | --- | --- |
| 0:00 | 79, 135, 203 | 81, 135, 205 | 254, 254, 254 |
| 12:00 | 245, 245, 252 | 246, 247, 252 | 254, 254, 254 |
| 18:00 | 235, 230, 249 | 236, 231, 251 | 254, 254, 254 |
| 21:00 | 125, 176, 234 | 125, 177, 235 | 254, 254, 254 |

Ours reads a JPEG shot, so a step or two of noise is expected. The unit light (ambient intensity 0.3) would give (88, 150, 224)
at midnight, so the terrain light is the one used. A black fade stays black at any hour; a white fade at night turns blue. The
probe calls `SetDayNightModels` itself; a map whose script sets no models is lit with Lordaeron's in both games
([DNC lighting](time-of-day.md#dnc-lighting)).

```sh
STEP_SHOTS=build/tint STEP_READY=tint-ready.txt STEP_SECONDS=2 STEP_COUNT=4 \
  tools/oww.py retail tint.w3x --fullscreen --size 800x600 --result tint-done.txt \
  --driver "python3 tools/parity/probes/step-shots-driver.py"
```

## Not matched or not measured

- The [camera measurements](environmental-fog.md#measured-in-1292) confirm that the world and filter share the same band.
- Cinematic mode (letterbox) was not measured; the filter keeps the same rectangle there.

## Tests

`tests/test_net_view_blend_area.c` (`tools/oww.py test core 'client_screen.view_blend*'`) checks the rectangle at 4:3
and on a widened 16:9 scene against the measured rows, and that the filter and the plain fade both publish it.
`tests/test_renderer_view_blend_light.c` (`tools/oww.py test renderer-model 'renderer_view_blend.*'`) checks the lit
colour against 1.29.2's 21:00 and noon values, the clamp, a view without a light, and that the environment hook lights
the view's own copy.
