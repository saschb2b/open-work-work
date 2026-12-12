# A map's camera bounds for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

A map's terrain is larger than the part players see. `war3map.w3i` holds four **camera margins**, whole tiles at the
left, right, bottom and top of the terrain that lie outside the **playable area**; the **camera bounds**, where the
game's camera may look, lie inside the playable area, 4 tiles (`W3_CAMERA_SIDE`, 512) in from its sides and 2
(`W3_CAMERA_END`, 256) in from its bottom and top. The terrain marks every tile in a margin as **map edge**: its lower
left vertex has `0x4000` in the water word (`W3E_MAP_EDGE`) and its pathing is `W3_PATH_EDGE`, so nothing walks or
builds there ([map size](map-size.md#what-world-editors-data-and-maps-say)).

World Editor moves the margins on Map Properties' Size page with Modify Camera Bounds checked
([Map Properties](map-properties.md), [map size](map-size.md)). `ed_bounds` does what that page and its OK do, with
the page's own code, so an AI can open up a map's unplayable margin or close it.

| Command | Arguments | What it does |
|---|---|---|
| `ed_bounds` | | Replies `bounds size=<w>x<h> margins=<left>,<right>,<bottom>,<top> playable=<w>x<h> area=<x0>,<y0>,<x1>,<y1> camera=<x0>,<y0>,<x1>,<y1> history=<done>/<count>`: the terrain's size in tiles, the margins in tiles as `war3map.w3i` stores them, the playable area in tiles and its edges in world units, the camera bounds' lower left and upper right corners in world units |
| `ed_bounds margins` | `<left> <right> <bottom> <top>` | Sets the four margins in tiles as one undoable edit (`CMD_RESIZE`): `war3map.w3i`'s margins, playable area and camera bounds, the map edge of the terrain's vertices, the pathing along each side whose margin moved, and the camera bounds in `war3map.j`'s World Editor parts all follow. Replies the bounds as they are then. The margins the map has already make no edit |

```text
ed_bounds                      // bounds size=64x32 margins=6,4,4,4 playable=54x24 area=-5376,-1536,1536,1536
                               //   camera=-4864,-1280,1024,1280 history=0/0
ed_bounds margins 2 4 4 4      // the left margin 4 tiles narrower: tiles 2 to 5 of rows 4 to 27 leave the map edge
                               // bounds size=64x32 margins=2,4,4,4 playable=58x24 area=-5888,-1536,1536,1536
                               //   camera=-5376,-1280,1024,1280 history=1/1
ed_undo                        // margins, bounds, map edge and pathing as they were
```

## What it refuses

Each refusal is an error and changes nothing:

- **A negative margin** (`margins -1 4 4 4 hold a negative margin`): the page's arrow stops at 0.
- **Margins that leave the camera bounds no room** (`... leave the camera bounds no room: the playable area must be
  over 8 tiles wide and 4 high`): the bounds' left at or past their right, or their bottom at or past their top. The
  page's arrows stop at the same place (`Ed_CameraInOrder`, which `ed_props.c`'s `Ed_MoveSide` asks too).
- **A map that cannot be resized** (`Ed_CanResize`'s reason, such as `war3map.doo is kept as read`): one that keeps a
  file of the terrain's size as read, or game data without the tables `war3map.wpm` and `war3map.shd` are built from.
  The dialog's OK puts such a map's margins into `war3map.w3i` alone and leaves its map edge; the command refuses, so
  the margins and the map edge never disagree.
- **A map size World Editor refuses**: the edit is the dialog's resize, which keeps a side between `[WorldEditMisc]`'s
  `MinimumMapSize` and `MaximumMapSize` and a multiple of the first (`Ed_SizeRefused`); its message is the error.

## Code

`games/warcraft-3/editor/ed_ai_bounds.c` parses the command and replies. It checks the margins as the Size page's
arrows do (`Ed_CameraInOrder` in `ed_resize.c`, `W3_CameraBounds` on a copy of `war3map.w3i`), then makes the edit as
the page's OK makes it for moved margins on a map that can be resized: the dialog's copies (`Ed_WorkOpen`) take the
margins and the bounds after them, and `Ed_ResizeOK` resizes the map by no tiles with them, which re-marks the map
edge (`W3_MarkEdge`), builds the pathing of each side whose margin moved again (`W3_BuildPathing`) and rewrites
`war3map.j`'s World Editor parts. Undo and redo put every file back byte for byte ([map size](map-size.md#the-edit)).

## Checks

`editor_ai_bounds.ed_bounds_opens_a_margin_with_its_map_edge_as_one_edit_and_refuses_what_the_size_page_does`
(`games/warcraft-3/tests/test_editor_ai_bounds.c`, `tools/oww.py test commands 'editor_ai_bounds*'`), through the
bridge's mailbox in Reign of Chaos and The Frozen Throne on `Launch-resized.w3m`: 64 by 32 tiles, margins 6, 4, 4
and 4 with the map edge and `W3_PATH_EDGE` on every tile outside them, as `maptool -resize` leaves it. The reply
before and after; the refusals change nothing; `margins 2 4 4 4` is one `CMD_RESIZE` edit in which exactly the 96
vertices of tiles 2 to 5 by 4 to 27 lose the map edge and nothing else, their pathing is no longer the edge's while
column 1's still is; undo restores vertices and pathing, and the undone map saves byte for byte as it was read; the
saved map, read by the game's codecs, holds the margins, camera bounds that fit them and the map edge.
