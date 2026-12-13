# Cine filter

The JASS cine filter (`SetCineFilter*`, `DisplayCineFilter`, and Blizzard.j's `CinematicFadeBJ` built on it) is a
textured overlay over the world, under the HUD.

## Who does what

- **Game.** `games/warcraft-3/game/g_main.c` interpolates the filter's colour and UV box at the server tick
  (`G_CineFilterColor`, `G_CineFilterUV`) and writes the results into `player_t`: `cinefilter_image`,
  `cinefilter_color`, `cinefilter_blendmode`, `cinefilter_uv`, `cinefilter_texmapflags`.
- **Client.** `SCR_SetupViewBlend` (`client/cl_scrn.c`) copies them into the view's `blend` (`viewBlend_t`, `client/tr_view_blend.h`), and
  `SCR_ViewBlendRect` gives the rectangle it covers: the canvas scene's whole width, from `UI_VIEW_BLEND_TOP` to
  `UI_VIEW_BLEND_BOTTOM` (`games/warcraft-3/common/ui_constants.h`) of its height.
- **Renderer.** `R_DrawViewBlend` (`renderer/r_draw.c`) draws one quad over `viewDef.blend.rect` after the world and
  before the 2D UI; an empty rectangle covers the whole UI scene.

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

Commands, with the probe packed onto a flat map (`maptool -script FLAT.w3x ... -j cinefilter-rect.j -save cine.w3x`):

```sh
STEP_SHOTS=build/cine-800 STEP_READY=cine-ready.txt STEP_SECONDS=3 STEP_COUNT=1 \
  tools/oww.py retail cine.w3x --fullscreen --size 800x600 --result cine-done.txt \
  --driver "python3 tools/parity/probes/step-shots-driver.py"
tools/oww.py shot Maps/cine.w3x --home HOME --size 800x600 --frame 300   # the map in HOME/warcraft-3/Maps
```

## Not matched or not measured

- The world's own camera viewport is still `{0, 0.22, 1, 0.76}` (`client/cl_view.c`), 0.012 to 0.468 of the canvas
  from the top, against the filter's 0.02 to 0.47. Whether 1.29.2's camera uses the same world frame is unmeasured.
- Cinematic mode (letterbox) was not measured; the filter keeps the same rectangle there.
- 1.29.2 tints the filter, apparently by the scene's light: the red mask reads (82, 0, 0) where ours reads (254, 0, 0)
  ([#1005](https://github.com/saschb2b/open-work-work/issues/1005)).

## Tests

`tests/test_net_view_blend_area.c` (`tools/oww.py test core 'client_screen.view_blend*'`) checks the rectangle at 4:3
and on a widened 16:9 scene against the measured rows, and that the filter and the plain fade both publish it.
