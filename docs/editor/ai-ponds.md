# Ponds and seas for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

`ed_terrain ... water shallow|deep` lowers whole cliff layers, as World Editor's water brushes do, so every shore it
makes is a cliff face a tile wide: a pond painted with it is a stepped, blocky hole. `pond` and `sea` dig a basin
into the ground's height instead, under one flat surface, and leave the cliff layers as they are. The shore is
wherever the ground comes up through the water, as the ponds of the 1.29.2 maps lie.

| Op | Arguments | What it makes |
|---|---|---|
| `pond` | `[depth] [bed tile]` | A basin `depth` world units deep in its middle (40 by default: shallow water, under the 52 of `W3_PATH_DEEP`, which units wade through) |
| `sea` | `[depth] [bed tile]` | The same, 160 deep by default: deep water in the middle, which only boats and fliers cross, shallowing to the shore |

```text
ed_terrain circle 0 0 700 pond 48 Ldrg          // a pond on a bed of grassy dirt
ed_terrain circle 450 250 450 pond 48 Ldrg      // a second lobe: one pond, one surface
ed_terrain circle -1800 -1500 600 sea Ldro      // a small sea on rough dirt
ed_terrain circle -1300 -1100 500 sea Ldro
ed_scatter LPlp circle 0 100 600 10 80          // lily pads, which go on water only (ai-scatter.md)
```

## How the basin is made (`Ed_AIPond`, `games/warcraft-3/editor/ed_ai_terrain.c`)

- **Surface:** `ED_AI_SHORE` (16) world units under the ground at the shape's centre, or the surface of the water
  already there. Overlapping circles therefore make one body of water of any outline, under one water level.
- **Ground:** at a vertex a fraction `u` of the way from the middle (0) to the rim (1), the ground goes down to
  `surface - depth * (1 - u²) + 2 * ED_AI_SHORE * u⁴`, and ground already lower stays. Its rim is above the banks,
  so the basin meets them without a step; the height is written for the vertex's own cliff layer, so a pond across a
  cliff follows the cliff.
- **Water:** every vertex whose ground ends below `surface + ED_AI_SHORE` is wet, with the surface's level, so the
  water reaches the shore it laps; the ring around the shape gets the level without the flag, as `water` does for
  the shore cells. The bed tile, when given, goes on those same vertices: grass seen through clear water reads as a
  flooded meadow.
- **Depth and pathing:** a vertex's water is deep past `W3_PATH_DEEP` (`w3_pathing.c`); the pathing is rebuilt with
  the edit, as for every `ed_terrain` op.
- A rectangle's `u` is that of its nearer side: a basin with straight shores.

## Checks

`editor_ai_pond.ponds_and_seas_lie_in_basins_without_cliffs_under_one_surface`
(`games/warcraft-3/tests/test_editor_ai_pond.c`, `tools/oww.py test commands 'editor_ai_pond.*'`), in Reign of
Chaos and The Frozen Throne: a pond's middle is shallow and on its bed tile, its banks dry, no vertex changes its
cliff layer; a second pond overlapping it keeps its surface; a sea over it is deep in the middle; undo restores the
map.
