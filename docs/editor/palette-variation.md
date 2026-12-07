# Variation and scale in the Doodad palette

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

A click places a doodad or destructable with a variation and, where its row allows (`canPlaceRandScale`), a scale
drawn at random ([placement](placement.md)). World Editor's Doodad palette lets the maker switch both draws off; this
page is those switches.

![A copy of Twisted Meadows with Rocks chosen in the Doodad palette: under the object list Place Random Variation is off, the list beside it shows Variation 4 and Random Scale is off; ten rocks placed in two rows are all the same pile at the same size](../images/editor-palette-variation.jpg)

The picture is a hidden-window run on a copy of `(4)TwistedMeadows.w3x`: Rocks (`LRrk`, 10 variations, scale 0.8
to 1.2) chosen, both switches clicked off, Variation 4 picked, then `ed_place` ten times.

- **Place Random Variation** (`WESTRING_PLACERANDOMVARIATION`), on as World Editor starts. Off, the list under it
  offers the chosen object's variations, named by `WESTRING_DEVAL_VAR` ("Variation %d") from 0 to `numVar` - 1, and
  every click places the one picked. The list is grey while the switch is on, no object is chosen or the object has
  one variation. The pick stays when another object is chosen; one with fewer variations takes its last.
- **Random Scale** (`WESTRING_RANDOMSCALESYM`), on as World Editor starts. Off, a placement stands at its row's
  `defScale` (1 for a destructable: `DestructableData.slk` has no such column), kept inside `minScale` to
  `maxScale`. It is grey for an object whose `canPlaceRandScale` is 0, which never draws a scale.
- **The preview is the placement.** The model under the pointer shows the picked variation and scale
  ([models](models.md)); a script's `ed_place` places with them too.
- **The draws are made all the same.** A switch replaces the drawn value after `W3_NewPlacement` drew it, so the
  facing and every later click draw what they would have drawn (`Ed_VariationApply`).
- **TODO.** World Editor 1.29.2's palette is a dialog resource, not in its data, so its arrangement is not
  reproduced: it shows the variations as a row of pictures and the scale switch as a toggle button with
  `[WorldEditArt]`'s `DP_RandomScaleSym` icon; here they are a check box, a list and a check box under World
  Editor's own texts. Its Random Rotation (`DP_RandomRotation`) and the Z-only and XY-only scales
  (`DP_RandomScaleZ`, `DP_RandomScaleXY`) are not built; the last two would break the one-scale-on-three-axes rule
  `maptool -doodads` checks. What World Editor places with Random Scale off is not measured; the default scale is
  this editor's reading.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_variation.c`, `ed_variation.h` | The switches (`edv`), their rows in the palette, `Ed_VariationApply` |
| `games/warcraft-3/editor/ed_doodad.c` | The rows under the object list; each new placement and the preview passed through `Ed_VariationApply` |

**Check.** `editor.the_doodad_palette_places_a_chosen_variation_and_the_default_scale` in `make test-commands`
(`tools/oww.py test commands 'editor.the_doodad_palette_places*'`, `test_editor_variation.c`), on `Pathing.w3m` and
`Pathing.w3x`, whose tables differ: both switches start on under the fixture's texts with the list grey, and twelve
placements vary in variation and scale; the first switch clicked off, the list holds exactly the object's variations
and the last one picked is what twelve clicks place, the scale still drawn; the second off, they stand at the
default kept inside the row's bounds (0.6 for a default of 1 in 0.5 to 0.6); a destructable keeps the pick and
stands at 1 (1.2 in The Frozen Throne's fixture, whose bounds are 1.2 to 1.4); an object with fewer variations takes
its last; the preview under the pointer has the same variation and scale; the saved `war3map.doo` holds them.
