# Scattering doodads for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

A forest, a meadow's flowers or a lake's lily pads are hundreds of doodads. With `ed_doodad` alone an agent placed
each at a point it chose blind: it could not see the water, the cliffs or the doodads already there, so trees stood
in ponds and rocks on cliff edges, unless the script hard-coded where the water was. `ed_scatter` strews them inside
the editor, which knows the ground.

| Command | Arguments | What it does |
|---|---|---|
| `ed_scatter` | `<id4cc[,id4cc...]> <circle cx cy r \| rect x0 y0 x1 y1> <count> [spacing] [seed]` | Places `count` doodads or destructables (up to 4096) at random points of the shape, taking the listed objects in turn, as one edit. `spacing` (world units, 96 by default, 0 for none) is kept to every doodad of the map; `seed` repeats a scatter exactly, else each call strews anew. Replies `scatter placed=N of M skipped: water=.. dry=.. cliff=.. edge=.. crowd=..` |

```text
ed_scatter LTlt rect -6000 -6000 6000 -4600 260 110      // a forest along the south edge
ed_scatter ZPsh,LRrk,ZPfw,ZPms circle -900 1400 1400 70  // shrubs, rocks, flowers, mushrooms round a pond
ed_scatter LPlp,LPfp circle -800 1400 650 18 70          // lily pads: on the pond only
```

## Where a point is taken (`games/warcraft-3/editor/ed_ai_scatter.c`)

The ground and spacing rules are shared through `ed_scatter.h` with the Doodad palette's [Paint mode](doodad-paint.md).

- **As a click places it:** each object is a `W3_NewPlacement` of the Doodad palette's site, so its variation,
  facing and scale are drawn at random within its row's (`Doodads.slk`, `DestructableData.slk`), it stands on the
  ground and an object with a pathing texture is put on the 64 grid ([placement](placement.md)).
- **The ground:** the four corners of the cell the placement stands in must be inside the map, off the boundary and
  on one cliff layer (`cliff`, `edge`). An object that stands must have no corner under water (`water`); one that
  floats (`Doodads.slk` `floats`: lily pads) must have all four under water (`dry`).
- **Crowding:** no doodad of the map, old or just placed, within `spacing` (`crowd`). Units are not counted.
- A shape the rules leave little room in gives up after 30 points drawn per object asked for: `placed` then says how
  many fitted.
- **One edit:** the placements go into one batch (`Ed_BatchBegin`, `Ed_BatchClose`, [one undo step per AI
  request](ai-batch.md)), so Ctrl+Z takes the whole scatter back, inside a request's own batch or alone, and the 256
  edits of the history are not used up by one forest.

Doodads that suit the map's tileset are listed with `ed_obj_list doodad all <filter>` (`Rocks`, `Flowers`,
`Mushrooms`, `Lily`, `Shrub`) and `ed_obj_list dest all tree`; an id's first letter is usually its tileset's (`L`
Lordaeron Summer, `A` Ashenvale, `Z` any).

## Checks

`editor_ai_scatter.doodads_strewn_where_the_ground_takes_them_as_one_edit`
(`games/warcraft-3/tests/test_editor_ai_scatter.c`, `tools/oww.py test commands 'editor_ai_scatter.*'`), in Reign
of Chaos and The Frozen Throne: around a pond, standing objects land on dry ground only and apart by the spacing, as
one entry of the history; the fixture's floating `XNon` lands on water only; an unknown id is an error; undo takes it
all back.
