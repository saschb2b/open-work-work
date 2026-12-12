# A map's tile list for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

`ed_terrain ... tile <4cc>` paints only a ground tile the map lists in `war3map.w3e`; a Cityscape map has no
Lordaeron grass, and the answer is `error: ed_terrain: tile ... is not in this map's tileset`. World Editor's Advanced
> Modify Tileset lets a map use a custom tileset of up to 16 ground tiles from any tileset ([Modify
Tileset](tileset.md)). `ed_tileset` does what that dialog does for one tile at a time: Use custom tileset on, Add Tile
or Remove Tile, OK. It runs the dialog's own code (`ed_tileset.c`'s `Ed_TilesetTile`), so its refusals and its edit
are the dialog's.

| Command | Arguments | What it does |
|---|---|---|
| `ed_tileset` | | Replies `tileset base=<letter> custom=<0\|1> tiles=<4cc,...> cliffs=<4cc,...> left=<n> history=<done>/<count>`; `left` is the texture space Modify Tileset shows, 16 less the ground tiles |
| `ed_tileset add` | `<tile4cc>` | Puts a ground tile of any tileset at the list's end and turns the custom flag on, one undoable edit (`CMD_TILESET`); no vertex changes, so `ed_terrain` paints it next |
| `ed_tileset remove` | `<tile4cc>` | Takes a ground tile out and turns the custom flag on, one undoable edit; the vertices on it take the list's first tile, as Remove Tile's do. Replies `tileset removed <4cc>; its vertices took <4cc>` first |

```text
ed_tileset                                    // tileset base=Y custom=0 tiles=Ydrt,Ydtr,... left=7 ...
ed_tileset add Lgrd                           // Lordaeron Summer's dark grass on a Cityscape map
ed_terrain circle -7000 -7000 384 tile Lgrd   // a lawn of it
ed_tileset remove Ywmb                        // the marble's vertices take Ydrt, the list's first
```

## What it refuses

Each refusal is an error and changes nothing, the dialog greying its button for the same reason:

- **An id no tileset offers.** `add` takes a `TerrainArt\Terrain.slk` tile whose first letter is a row of
  `UI\WorldEditData.txt`'s `[TileSets]`, the tiles the additional textures list. A cliff type's id (`CLgr`) or a
  made-up one is no such tile.
- **A cliff tile.** A tile a `TerrainArt\CliffTypes.slk` cliff type lays (its `groundTile`: `Lgrs` for `CLgr`, `Ldrt`
  for `CLdi`) is neither added nor removed (`WESTRING_MODTEX_CLIFFNOTE`). Most tilesets' main grass and dirt are cliff
  tiles, so a map takes another tileset's grass through a tile no cliff lays: `Lgrd`, `Ldrg`, `Agrd`, `Vgrs`, `Qgrs`,
  `Zgrs`, `Ngrs`, `Fgrd`.
- **A tile the list has** (`add`), **a seventeenth tile** (`add` with `left=0`: World Editor keeps a map to 16, all a
  version 11 vertex's four bits name), **a tile the list lacks** and **the last tile** (`remove`).
- **Modify Tileset open.** The dialog holds the user's working lists, which the command would overwrite.

The 1.29.2 install maps agree (`maptool -tileset` over the 187 maps, with `CliffTypes.slk`'s `groundTile`): 19 of the
21 with the custom flag add one to five tiles of other tilesets, and none adds a cliff tile without its cliff type
(`(4)LostTemple` lists `Ysqd` with `CYsq`). `(10)Skibi'sCastleTD`, a Cityscape map, adds `Adrd`, `Lgrd` and `Zsan`, not `Lgrs`.

**TODO**, not compared with World Editor 1.29.2: `Terrain.slk`'s 36 `c` tiles (`cliffSet` 1; `cLc1` draws
`Lords_Grass`, as `Lgrs` does, without being a cliff tile) belong to no `[TileSets]` letter, so neither the dialog nor
`ed_tileset` offers them; `(6)RuinsOfStratholme` lists `cCc1` and `(6)BlizzardTD` `cGc1`. Which tile a removed tile's
vertices take is Modify Tileset's own TODO ([Modify Tileset](tileset.md)).

## Code

`games/warcraft-3/editor/ed_ai_tileset.c` parses the command and replies; `ed_tileset.c`'s `Ed_TilesetTile` opens the
working lists as the dialog does (`Ed_TilesetStart`), asks `Ed_CannotTile` (the refusals the dialog's Add Tile and
Remove Tile buttons are greyed by), adds (`Ed_AddTile`) or removes (`Ed_RemoveTile`), and makes the edit with
`Ed_TilesetOK`: `war3map.w3e`'s lists and custom flag, the vertices' tile indices, the whole map's pathing, the
palettes and the renderer's terrain. Undo puts them back. A new tile's pathing and texture come from its own
`Terrain.slk` row, whatever the map's base tileset.

## Checks

`editor_ai_tileset.ed_tileset_adds_a_foreign_tile_ed_terrain_paints_and_removes_it_undoably`
(`games/warcraft-3/tests/test_editor_ai_tileset.c`, `tools/oww.py test commands 'editor_ai_tileset.*'`), in Reign of
Chaos and The Frozen Throne on the pathing map (tileset L, `Ldrt` and `Lgrs`, both cliff tiles): `ed_terrain` refuses
Northrend's `Nsnw` until `ed_tileset add Nsnw`; the refusals change nothing; the painted vertex's pathing is each
edition's `Nsnw` (unwalkable in Reign of Chaos only); undo restores the lists, vertex and pathing; the saved map's
`war3map.w3e`, read by the game's codecs, lists `Nsnw` with the custom flag and the vertex on it; a list of 16 takes
no `Lrok`; `remove Nsnw` puts its vertex on `Ldrt`. The Modify Tileset dialog's own checks
(`editor.modify_tileset_*`, [Modify Tileset](tileset.md)) run the same refusals by mouse.
