# Map size: Modify Map Bounds

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md).

Scenario > Map Size and Camera Bounds (`WESTRING_MENU_MAPSIZEANDCAMERABOUNDS`) is the Size page of the
[Map Properties dialog](map-properties.md). With Modify Map Bounds (`WESTRING_MODIFYMAPBOUNDS`) checked, the page's
arrows add or take a column or row of tiles at a side of the map, and OK resizes the map: every file that is as large as
the terrain or places something on it follows, as one edit. `games/warcraft-3/common/w3_resize.c` resizes the files,
`games/warcraft-3/editor/ed_resize.c` is the edit, `maptool -props -resize` does the same from the command line.

## What World Editor's data and maps say

World Editor 1.29.2 has no file that describes a resize; these are the facts the reimplementation stands on.

- **The page.** `UI\WorldEditLayout.txt`'s `[MP_Size]` places the image, the arrows, the two checkboxes and the labels,
  as for the camera margins. `UI\WorldEditData.txt`'s `[WorldEditColors]` gives `MapSizeDlg_NewTerrain`
  (`255,0,192,0` in 1.29.2: opaque green, A,R,G,B), the colour of terrain a resize will add, and `[WorldEditMisc]`
  gives `MinimumMapSize` (32) and `MaximumMapSize` (480), the full size's bounds a side, which New Map uses too.
- **The messages.** `WESTRING_WARNING_INVALIDMAPSIZE` ("between %d and %d") refuses a side outside those bounds,
  `WESTRING_ERROR_MAPSIZENOTMULTIPLE` ("a multiple of %d") one that is no multiple; the number is not in the data.
  It is taken to be `MinimumMapSize`, New Map's step: every one of the 227 maps below the 1.29.2 install's `Maps`
  folder is whole 32s a side. `WESTRING_ERROR_MAPSIZETOOMANYCELLS` names a largest area the data does not hold;
  **TODO:** the bound is not known, a side's `MaximumMapSize` is the only limit here.
- **The world keeps its coordinates.** 41 of those 227 maps have a terrain corner (`war3map.w3e`'s centre offset)
  that is not minus half their size but off by whole tiles ((4)LostTemple by -2 and 2): maps resized at one side.
  So tiles added at the left or bottom move the corner, and nothing placed on the map moves.
- **Added terrain.** The added sides of (10)RagingStream, Element TD 3.0 and (6)SwampOfSorrows hold 12,737 vertices of
  one kind: height `0x2000` (ground zero), dry water at `0x2000`, ground tile 0, cliff layer 2 with cliff type 15
  (none), ground variations drawn by `[TerrainCellRarity]` as New Map draws them and cliff variations 0 to 2
  (`W3_FILL_LAYER`, `W3_FILL_CLIFFS`). One map, TheDeathSheep, has this vertex nearly everywhere, so an old New Map
  may have written it too.
- **The map edge.** A tile outside the playable area marks its lower left vertex with `0x4000` in the water word
  (`W3E_MAP_EDGE`), and the pathing of such a tile is `W3_PATH_EDGE`; 171 of the 187 1.29.2 maps hold exactly that
  (`W3_MarkEdge`, shared with [New Map](new-map.md)). The edge follows the camera margins, so moving a margin is a
  change of `war3map.w3e` and `war3map.wpm` too.
- **No undo name.** `WorldEditStrings.txt` has no `WESTRING_UNDO_*` for a resize; the Edit menu shows the dialog's
  name. **TODO:** whether World Editor can undo a resize at all is not compared.

## The page

- Modify Map Bounds and Modify Camera Bounds exclude each other. With the first, an arrow changes the tiles added at
  its side by one (`ed_mp.add`); with the second it moves the camera margin. The full and playable sizes, the size name
  and the image show the map as OK would leave it, the added strips in `MapSizeDlg_NewTerrain`.
- Modify Map Bounds is greyed on a map that cannot be resized (`Ed_CanResize`): one that keeps a file of the
  terrain's size as read (a codec did not take it), or game data without the tables `war3map.wpm` and `war3map.shd`
  are built from.
- OK with a size World Editor refuses puts its message on the status bar and leaves the dialog open
  (`Ed_SizeRefused`). The arrows step by one tile as World Editor's do, so a size passes through refused ones on its
  way to the next multiple of 32.

## The resize

`W3_Resize` takes the tiles to add at the left, right, bottom and top (negative: to take) and the new camera margins.

| File | What happens |
|---|---|
| `war3map.w3e` | Vertices kept where they stand in the world, added ones as above; the corner moves by the tiles added at the left and bottom; the map edge marked by the margins |
| `war3map.w3i` | The margins, and the playable area and camera bounds after them (`W3_CameraBounds`) |
| `war3map.wpm` | Cells kept; the added tiles, and a strip at each side that grew, shrank or whose margin moved, built from the terrain and doodads (`W3_BuildPathing`) |
| `war3map.shd` | Cells kept; the same strips baked again (`W3_BuildShadows`) |
| `war3map.doo` | Doodads that stand off the new terrain go; terrain doodads move with their vertex or go with it |
| `war3mapUnits.doo` | Units, items and start locations off the new terrain go |
| `war3map.w3r` | Regions are cut at the new edge; one with nothing left goes |
| `war3map.w3c` | Cameras whose target is off the new terrain go |
| `war3map.j` | The parts World Editor writes are written again (camera bounds, and what went), as on any Map Properties OK ([the map script](map-script.md)) |

The log says how many of each went. **TODO:** what World Editor does with objects, regions and cameras on terrain a
smaller map loses, and with a player's start position in `war3map.w3i`, is not compared; the minimap
(`war3mapMap.blp`) is written at save as always.

## The edit

A resize is one command (`CMD_RESIZE`) that holds each changed file's bytes before and after; undo and redo decode
them back into the document, so undo restores every file byte for byte. After each, the editor builds again what is as
large as the terrain: the blight mask, the pathing and shadows its edits follow, the placements' models; the selection
is dropped. A margin moved on a map that can be resized goes the same way, since the map edge and the pathing follow
it; on a map that cannot, it stays the `war3map.w3i` edit it was.

The renderer takes `war3map.w3e` at another size or corner (`R_W3UpdateTerrain` to `R_W3Retile`): the drawn map takes
the new vertices, and the terrain, its offsets, the fog of war's cells and the camera heights are made again; the
shadows follow with `war3map.shd`. **TODO:** the cutouts under special terrain doodads are read at registration and
are gone until the map is opened again.

## Checks

- `test_editor_resize.c`, both editions: the arrows on a 32 by 32 map (33 by 32 refused with the edition's message,
  64 by 32 taken as one edit, each vertex and pathing cell where it was in the world, Undo byte for byte, the save
  read back and, undone, identical to the map as read); an 8 by 8 map with doodads, units, regions, cameras and
  shadows grown to 32 by 32 with every position kept, then shifted so that half of it goes; `W3_Resize` alone.
- `process_map_launch.resized*` plays `Maps/Launch-resized.w3m`, which test-assets makes with
  `maptool -props -resize 32,0,0,0 -margins 6,4,4,4`.
- `renderer_terrain.map_editor_tile_list_change_rebuilds_the_terrain` hands the renderer a terrain of another size.
