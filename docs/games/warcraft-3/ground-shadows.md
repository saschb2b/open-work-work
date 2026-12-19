# The ground's shadow grid

How 1.29.2 draws the shadows of buildings, destructables and `war3map.shd`, and how dark every Classic shadow is
(#3188). What is cut at a texture's border or on a cliff is in [shadow borders](shadow-borders.md), the real-time mode in
[model shader](../../architecture/model-shader.md#real-time-shadows).

## Measured in 1.29.2

Filmed from straight above on flat ground of one tile, units with vertex alpha 0 (it leaves the shadow whole):
`tools/parity/probes/shadow-strength.py` writes the map (`--plain` without baked patches, `--stripes` with a line of
cells every fifth byte), `input-shadow-strength.j`, `input-shadow-anchor.j` and `input-shadow-trees.j` are the scenes.

**Unit shadows** are splats that multiply what lies under them. Where `Shadow.blp` is most opaque the ground keeps
0.509 of its colour at noon, dusk and midnight. Two Paladins on one spot leave 0.26, one times the other. The texture's
highest alpha is 191, the flyers' 179, and both leave 0.509, as if the texture had four bits of alpha. Ours keeps all
eight, so a flyer's shadow leaves 0.54.

**Baked shadows, buildings and destructables share one grid** of cells 32 units wide, each dark or clear:

- Any byte of `war3map.shd` but 0 is dark: 1, 64, 128 and 255 look alike.
- A building's shadow picture is stamped into the same cells. Texels of alpha 255 darken one, those of 35 do not.
- A cell that two shadows reach is no darker than under one.
- A dark cell covers the ground with a faint blue: `ground * 0.494 + (14, 14, 25)`, the second part lit by the hour like
  the ground and times 0.506.

| Lordaeron Summer's dirt | Clear | Dark | `* 0.494` alone |
|---|---|---|---|
| 12:00 | 140, 97, 53 | 76, 54, 38 | 69, 48, 26 |
| 0:00 | 46, 54, 43 | 25, 30, 31 | 23, 27, 21 |

- Building ground textures take the grid as the ground does. Unit shadows multiply on top of both.

**The grid is drawn in pieces** of four by four tiles, each a picture of 16 by 16 texels whose outermost texel centres lie
on the piece's edges. The texels are thus 16/15 of a cell apart and a shadow lies up to half a cell off the cells it
names. Edge texels hold the mean of the cells on both sides of the edge.

**A building's picture hangs by a red mark.** The texel on the owner's own cell, `floor((origin - map corner) / 32)`, is the
first one in reading order with any red, however faint. Many pictures have a bright red texel a little further, which is
not the mark. All 22 buildings and 14 destructables filmed fit (trees, gates, walls, crates).
The Egg Sack's row names `ShadowCrates.tga`, which 1.29.2 finds as the `.blp`.
A building moved by 32 units moves its shadow by one cell, by less than that at times not at all.

**Who has no shadow** (#3049; scene `input-no-shadow.j` on the map of `tools/parity/probes/no-shadow.py`, all from
straight above with vertex alpha 0):

- The 18 stock types whose `unitShadow` and `buildingShadow` are both `_`: Wisp, burrowed and submerged units, Circles of
  Power, Tornado, Disease Cloud and others. The Wisp and the Fiend's mound were filmed without one. Kil'jaeden's fire hid
  the ground under his.
- Any unit whose `unitShadow` is empty, `_` or a name that is no file, or whose `shadowW` or `shadowH` is 0.
  `Shadow.blp` counts as `Shadow`.
- A building whose `buildingShadow` is empty, `_` or no file, also when it names a `unitShadow`: the Forgotten One
  (`nfgo`). One that names both has the building's alone.
- An Ancient names both for its two forms. The round one replaces the building's within 0.4 s of `unroot`, and the
  building's comes back as the rooting starts. `S_AncientBeginMorph` does the same.
- A Crypt Fiend loses its shadow with the burrow.

`M_SetShadow` (`g_monster.c`) picks it. Before, every one of these got the standard `Shadow`, at a guessed size where the
row had none, and an uprooted Ancient walked with its building shadow. 1.29.2 also leaves some cells of the uprooted
Ancient's old shadow dark; ours clears them all. Tests: `t_unit_shadow.c`.

## Ours

| Part | Where |
|---|---|
| The cells, the stamps, the pieces' texels | `games/warcraft-3/renderer/w3m/r_war3map_shade.c` |
| `war3map.shd` into it, at load and after an editor's stroke | `R_ShadeBaked`, from `R_FileReadShadowMap` and `R_W3UpdateShadows` |
| Stamps of the entities in the view, before the ground is drawn | `R_ShadeEntities`, from `_W3M_DrawWorld` |
| Colour, pieces and light | `u_shadeColor`, `u_shadeGrid` and `ground_shade()` in `sd_default` (`renderer/r_shader.c`) |
| Ground, cliffs and building ground textures drawn in it | `R_ShadeGround(true)` until `R_ShadeGround(false)` |
| Unit shadows | `R_DrawEntityShadow`, `R_SHADOW_ALPHA` 167 of 255 (`renderer/r_ents.c`) |

A frame compares its list of stamps with the last one's and uploads only the rectangles that changed
(`R_UpdateTextureRect`), so most frames cost one walk over the view's entities. A picture is read back from its texture
once (`R_ReadTexture`). A shadow with a rectangle of its own is a unit's and stays a splat (`R_ShadeTakes`).

Before, a building's shadow was a splat too, hung at 0.3 of its width and 0.7 of its height and darker where it met
another. The cells of `war3map.shd` counted by half their byte, and unit shadows had alpha 128, which left 0.62.

Not established:

- whether the faint blue changes with the tileset: only Lordaeron Summer's was filmed
- what 1.29.2 does with a custom picture without any red. Ours draws it as before, as a splat at 0.3 and 0.7
- where between 35 and 255 a texel's alpha starts to count. No stock picture has one there. Ours takes 128

Tests: `renderer_terrain.building_shadows_darken_the_cells_round_their_mark`,
`renderer_terrain.map_editor_shadow_update_redraws_the_baked_shadows`, and on a GL display
`renderer_shadow_pixels.ground_shade_has_retails_colour_and_pieces`.

```sh
python3 tools/parity/probes/shadow-strength.py build/parity/ss-patches.w3x
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-shadow-strength.j \
  tools/parity/probes/input-shadow-strength.txt --stock "$PWD/build/parity/ss-patches.w3x" --size 1024x768
```
