# M2: terrain (begun)

Part of the [map editor](../editor.md).

The first parts of World Editor's terrain palette: Apply Texture, Apply Cliff with Cliff Type, and the height brushes;
and the Advanced menu's tile lists ([Modify Tileset](tileset.md)). The palette window stands at the window's
right below the toolbar while a map is open, titled `WESTRING_PALETTE_TERRAIN`, with icon buttons under
`WESTRING_BRUSH_TEXTURE`, `WESTRING_BRUSH_CLIFF`, `WESTRING_BRUSH_CLIFFTYPE`, `WESTRING_BRUSH_HEIGHT`,
`WESTRING_BRUSHSHAPE` and `WESTRING_BRUSHSIZE`, as many to a line
as the widest of `[HeightBrushes]`, `[BrushShapes]` and the size sections has (5 in retail), so the map's tiles and
Apply Cliff's eight brushes take two or more lines. **TODO:** World Editor 1.29.2's order of the sections is in its
own dialog resource, not in its data; this order is not compared. A brush (a height brush, a ground tile, Blight or a
cliff brush) stays chosen until it is clicked again or Escape puts it down; while one is chosen, a left press on the
map paints instead of selecting, and the ground it would change is outlined under the pointer.

**The brush's outline and a stroke that changes nothing** (`ed_brushmark.c`). `Ed_BrushRows` (`ed_terrain.c`) gives
the rows of vertices the chosen shape and size change at the pointer, a row off the map or outside a circle left out;
`Ed_BrushOutline` makes of them one closed line around the cells of those vertices (half a tile around each), up the
west side and down the east, and `Ed_DrawBrush` draws it on the ground, a light line over a dark one so it shows on
grass and on snow. Before, each vertex had a small white dot, lost on light ground. When a stroke ends without a
change (`Ed_BrushEnd` finds every vertex as the stroke found it), `Ed_StrokeEnded` puts a line on the status bar: for the ramp brush, that a
ramp needs a cliff one level high under the brush; for any other, that the ground already is what the brush makes it.
The next stroke that changes the map takes the line away. The two texts are the editor's own
(`OWWSTRING_STROKE_NORAMP`, `OWWSTRING_STROKE_NOTHING` in `UI\OpenWorkWorkEditStrings.txt`): World Editor 1.29.2 has
no such message, this is beyond it. **TODO:** World Editor draws its terrain cursor itself; the outline's shape and
colour are not compared with it. Checks: `editor.brush_is_outlined_and_a_stroke_that_changes_nothing_says_why`
(`test_editor_brushmark.c`, both editions): one vertex's cell, a square whole and cut at the map's corner, a circle
smaller than its square, none off the map; two outlined polygons a frame with a brush and none without; the ramp
brush and Plateau on flat ground leave the history alone and say why, Raise takes the line away.

![The terrain palette over Echo Isles in a German install: World Editor's five height brushes, the circle and square shapes and five sizes from its WorldEditData.txt, the chosen shape and size under its green SelectedButtonOverlay](../images/editor-m2.jpg)

![The Death Sheep in a German install: Apply Texture shows the map's nine Cityscape tiles and Blight, each as its texture's upper-left cell, above the height brushes; the map's blight lies on the ground of Death Regeon](../images/editor-m2-textures.jpg)

![A Lordaeron Summer test map made with Apply Cliff, drawn with a German install's data: a plateau one layer up with a ramp down its south side, a pillar two layers up, a grass cliff one layer up, and a pond of shallow water with deep water at its west end; Apply Cliff's eight brushes and Cliff Type's two cliffs in the palette](../images/editor-m2-cliffs.jpg)

The renderer draws a map's terrain, and takes the editor's changes to it, only when the map's sides are whole
32-cell segments, so the 9 by 9 vertex test maps cannot be drawn. The picture above is a 33 by 33 vertex map built
for it, brushed by the editor's own code, saved and opened with `-editor`; it stays out of the repository.

| Code | What it holds |
|---|---|
| `ed_we.c` | `Ed_LoadData`: the palette, the cell rarities, Smooth's weights, `[MiscBrushes]` (`ed_misc`: Blight, Boundary, Remove Boundary and Apply Cliff's water and ramp), `[TileSets]` and Apply Cliff's buttons from `UI\WorldEditData.txt`; `Ed_LoadTiles` and `Ed_LoadCliffs`: every ground tile's and cliff type's name, picture and `convertTo` (the cliff type's `groundTile`) from `TerrainArt\Terrain.slk` and `TerrainArt\CliffTypes.slk`; all read while the strings file is still open, which `UI\WorldEditGameStrings.txt` follows; `Ed_LoadLayout`'s `ed_parts`: the tileset dialogs' parts |
| `ed_terrain.c` | The brushes on `war3map.w3e`'s vertices (heights, ground tiles, blight, the boundary, cliff layers and types, water, ramps), a stroke from press to release, `Ed_TerrainPush` (any vertex edit as one undoable command), the terrain edit's undo and redo, `Ed_BrushRows` (the rows of vertices under the brush), the blight mask the view hands the renderer |
| `ed_brushmark.c`, `ed_brushmark.h` | The brush's outline under the pointer, the status bar's line for a stroke that changed nothing |
| `ed_tileset.c`, `ed_tileset.h` | The Advanced menu's dialogs: Modify Tileset with its revert question, Replace Tiles and Replace Cliff Type, their edits (`CMD_TILESET`, `CMD_REPLACE_TILES`, `CMD_REPLACE_CLIFFS`), `Ed_SetTileset`; the header holds the dialogs' parts (`edPart_t`) and `edTileset_t` |
| `ed_ui.c` | `Ed_Palette`, the palette window; `Ed_PaletteOpen`, Apply Texture's and Cliff Type's buttons for the map just opened; the Advanced menu; the Edit menu names a terrain edit `WESTRING_UNDO_TERRAIN_BRUSH` |
| `client/tr_public.h`, `renderer/r_main.c`, `games/warcraft-3/renderer/r_game.c` | `re.UpdateMapFile(name, data, size)`: a changed file of the drawn map; `re.UpdateMapFilePart(name, part)`: the file with the rectangle of its records that changed (`mapFilePart_t`), what a brush stroke hands over; both last in `refExport_t` so the members before them keep their offsets |
| `games/warcraft-3/renderer/w3m/r_war3map.c` | `_W3M_UpdateMapFile` and `_W3M_UpdateMapFilePart`: `war3map.w3e` and `war3map.shd` whole, `war3map.w3e` in parts (anything else is refused, logged); `R_W3ReadVertices`, a rectangle's vertices read again in place; `R_W3Retile`, the terrain built again for new tile lists |
| `games/warcraft-3/common/w3_camera_height.h` | `W3_CameraHeight`: the camera's smoothed ground, read from the vertices at each call, so a stroke moves it at once |
| `games/warcraft-3/common/w3_pathing.c`, `w3_pathing.h` | [Pathing](pathing.md): `war3map.wpm`'s cells from the terrain, the doodads and the game's tables; the editor and `maptool -pathing` build them; `W3_PathingTiles` takes new tile lists |
| `games/warcraft-3/common/w3_mapfiles.h` | `W3_InTileset`: a tile or cliff type id of a tileset, as Modify Tileset and `maptool -tileset` make a tileset's own lists |
| `games/warcraft-3/common/w3_shadow.c`, `w3_shadow.h` | [Shadows](shadows.md): `war3map.shd`'s cells from the terrain, the cliff models and the shadow doodads, the sun and the tables (`W3_LoadShadowTables`); `W3_ReadMesh`, an MDX's triangles without the renderer; the editor and `maptool -shadows` bake them |
| `games/warcraft-3/editor/ed_path.c` | Which `wpm` cells an edit rebuilds and which `shd` cells it bakes, and the cells before and after it for undo and redo |
| `games/warcraft-3/common/w3_minimap.c`, `w3_minimap.h` | [Minimap](minimap.md): `war3mapMap.blp`'s picture (`W3_BuildMinimap`) and `war3map.mmp`'s icons (`W3_BuildMinimapIcons`) from the terrain, the placements and the tables (`W3_LoadMinimapTables`, `W3_MinimapFor`); the editor and `maptool -minimap` build them |
| `games/warcraft-3/common/w3_blp.c`, `w3_blp.h` | `W3_ReadBLP` (BLP1 JPEG through `stb_image`, or paletted) and `W3_WriteBLPJpeg`, a baseline JPEG encoder writing the BLP1 World Editor writes |
| `games/warcraft-3/editor/ed_minimap.c`, `ed_minimap.h` | `Ed_Minimap`: on save, the changed map's picture and icons built again in the document; `Ed_FreeMinimap` |
| `games/warcraft-3/common/w3_mapdoc.c` | `W3Map_Changed`: a decoded file no longer encodes to the bytes it was read as (save's unchanged check and the minimap's) |
| `tools/maptool_minimap.inc` | `maptool -minimap`: the rebuilt picture against the map's per band, the icons record by record; `-save` writes the picture or the map with both rebuilt |

- **The data.** `[HeightBrushes]`, `[BrushShapes]`, `[BrushSizes00]` (the circle's) and `[BrushSizes01]` (the
  square's) in `UI\WorldEditData.txt` (`War3.mpq`; `War3x.mpq`'s replaces it whole), rows `0=` up to the first
  missing one, at most `ED_PALETTE_ROWS` (19, Apply Texture's 16 tiles and its three `[MiscBrushes]` rows). A row is
  `WESTRING_KEY,icon`: the key's string is the button's tooltip, the icon a `ReplaceableTextures\WorldEditUI` image
  named without its extension (`HeightBrush00`), which `re.LoadTexture` finds as `.blp`. Retail 1.29.2's rows: Raise `HeightBrush00`, Lower `04`, Plateau `01`, Noise `03`,
  Smooth `02`; shapes circle `TextureBrush03` and square `SquareSizeBrush03`; sizes `WESTRING_1`, `2`, `3`, `5`, `8`
  with `TextureBrush00`, `01`, `02`, `04`, `07` (circle) and `SquareSizeBrush00` to `07` (square). The row's place in
  `[HeightBrushes]` is the brush's action (`edBrush_t`), as World Editor's code gives it. A size row's size is the
  number in its key (`WESTRING_5` is 5): the data names it nowhere else (TODO in `ed_we.c`). A size past
  `ED_MAX_BRUSH` (16) is cut to it, logged; `[BrushShapes]` rows past the two that have sizes are dropped, logged.
  `[Palette]` `ButtonSize_Medium` (24) is the button's side, `[WorldEditColors]` `SelectedButtonOverlay`
  (`96,0,255,0`: alpha, red, green, blue) is drawn over the chosen buttons. What the file lacks is logged and stays 0.
- **The brushes.** A size counts vertices across: an odd size centres on the vertex nearest the pointer, an even one
  on the nearest cell's middle; the circle leaves out the vertices farther from its centre than half its size. Each
  application weighs a vertex `1 - (d / (size / 2 + 0.5))^2` by its distance `d` from the centre (the square measures
  `d` along the larger axis). Raise and Lower move a vertex `ED_RAISE_STEP` (64 raw, 16 world units) times its weight;
  Plateau sets it to the height of the vertex nearest the press; Noise moves it up to `ED_NOISE_STEP` (48 raw) either
  way. Smooth follows `[WorldEditMisc]`, whose comment gives the rule: the new height is `w1 * oldZ + w2 * avgZ`, `avgZ`
  the average of the neighbouring vertices, with `SmoothBrushWeightsNormal=0.80,0.20` and, while Shift is held,
  `SmoothBrushWeightsReverse=1.00,0.05` (the same in both editions). The editor counts heights from ground zero
  (`0x2000` raw), averages the eight neighbours that are on the map as they were before this application, and applies
  it to every vertex under the brush without the fall-off; without weights in the data Smooth changes nothing (logged).
  **TODO:** whether "neighbouring" means the eight or the four, whether the cliff layer counts in Z, and where Z is
  counted from (which matters to the reverse pair only, whose weights do not sum to 1) are not compared with World
  Editor 1.29.2. Heights stay within `ED_HEIGHT_MIN` and `ED_HEIGHT_MAX` (0 to 0x3FFF raw). Only the height (a vertex's
  first two bytes in version 11 and 12) changes; cliff layers and flags do not. **TODO:** the step sizes, the fall-off,
  the tick and the height range are the editor's own; World Editor 1.29.2 has not been measured for them. Compare one
  stroke there and here vertex by vertex and replace them.
- **Apply Texture.** Its buttons are the open map's ground tiles in `war3map.w3e`'s order, at most `ED_MAX_TILES`
  (16, the four ground bits of version 11; a version 12 map's further tiles are logged and left out), then
  `[MiscBrushes]` `Blight=WESTRING_BLIGHT,TerrainArt\Blight\Lords_Blight`, Boundary and Remove Boundary (below), each
  when the data has it. A tile's tooltip is its `TerrainArt\Terrain.slk` `name` string (`WESTRING_TILE_DIRT`), its
  picture the upper-left cell of its texture `dir\file` (`TerrainArt\LordaeronSummer\Lords_Dirt`), a quarter of the texture's height square; a tile the table
  lacks shows its id and no picture (logged). Painting a tile sets each vertex under the brush to that ground tile and
  takes its blight flag away; a vertex that was another tile draws its ground variation from `[TerrainCellRarity]`:
  ids `00` to `15` are an extended texture's extra cells, `16` the original lower right and `17` the original upper
  left (`r_war3map_utils.c`'s `SetTileUV` reads them so), each with a weight "normalized by their sum" (retail: 85 for
  `16`, `17`, `00`, `04`, `08`, `12`; 10 for `01`, `05`, `09`, `13`; 4 for `02`, `06`, `10`, `14`; 1 for `03`, `07`,
  `11`, `15`; the cells of the 1.29.2 maps come in these proportions). A vertex that already had the tile keeps its
  cell, so a held brush does not reshuffle what it painted. Blight sets the vertex's blight flag (`0x20` of the ground
  byte in version 11, `0x80` of the ground word in 12) and leaves its tile. A texture stroke paints at the press and
  wherever the pointer moves, besides the tick, and ends as the height brushes' do (one `CMD_TERRAIN` edit; the
  pathing around it rebuilt from the tile's `Terrain.slk` flags and the blight). **TODO:** whether World Editor 1.29.2
  draws a new cell when a tile is painted over itself, and whether a tile takes blight away, is not compared; the maps
  show only the cells' frequencies. `[TileSets]` also names a blight texture per tileset, which World Editor may show
  on the Blight button instead of `[MiscBrushes]`' one.
- **Boundary.** `[MiscBrushes]` `Nothing=WESTRING_NOTHINGTILE,ReplaceableTextures\WorldEditUI\BoundaryPlace` and
  `Unnothing=WESTRING_REMOVENOTHINGTILE,ReplaceableTextures\WorldEditUI\BoundaryRemove` (1.29.2, both editions alike;
  "Boundary" and "Remove Boundary") are Apply Texture's last buttons, after Blight: the data puts them among the
  texture brushes, and their keys name a tile ("nothing tile"). Boundary sets each vertex's boundary flag (`0x80` of
  the ground byte in version 11, `0x200` of the ground word in 12), Remove Boundary clears it; the tile, blight and
  variation stay. A stroke rebuilds the pathing around it: a tile whose south-west corner is boundary is `0xCE`,
  closed to walking, flying and building, as in the 1.29.2 maps ([pathing](pathing.md)). Of the 187 maps, 30 have
  boundary vertices (`maptool -tileset` counts them): most lie outside the playable area (`war3map.w3i`'s margins;
  `(4)LostTemple` 10,282, 15 of them inside), but 25 maps have some inside and a few fence off ground with them
  (`(4)Predators` 9,405 of 10,372, `(6)Demon'sCrossing` 1,948, `(8)RockQuarry` 1,026, `(6)GnollWood` 319,
  `(4)WarChasers` 228). The camera bounds in `war3map.w3i` do not follow them. The renderer draws boundary ground as
  any other. **TODO:** whether World Editor 1.29.2 marks the boundary in its viewport, where in its palette it shows
  the two buttons (the data says only that they are `[MiscBrushes]`), and whether a tile or Blight takes the boundary
  away (here neither), are not compared.
- **Apply Cliff.** Its buttons are `[CliffBrushes]`' rows, then `[MiscBrushes]` `DeepWater`, `ShallowWater` and
  `Ramp`. Retail 1.29.2 (the same in both archives): Decrease Two `CliffBrush07`, Decrease One `06`, Same Level `02`,
  Increase One `03`, Increase Two `04`, Deep Water `CliffBrush00`, Shallow Water `01`, Ramp `RampBrush00`.
  `[CliffBrushes]`' rows are the layer brushes in row order, as their texts name them (`WESTRING_DECTWO` to
  `WESTRING_INCTWO`); rows past the five are cut and a missing `[MiscBrushes]` row is left out, both logged. A vertex keeps its cliff layer in the low
  four bits of its cliff byte (`ED_MAX_LAYER` 15; layer 2 is ground zero) and its cliff type, an index into
  `war3map.w3e`'s cliff list, in the high four. The rules, read off the 187 maps of the 1.29.2 install:
  - A layer brush gives each vertex under it the layer of the vertex nearest the press moved by its step, within 0
    and 15, the Cliff Type chosen and no ramp flag. The heights stay: no map's cliff edit shows a height change, and
    the layer alone moves the ground (a layer is `TILE_SIZE`, 128 units).
  - No cell of any map has corners more than `ED_LAYER_SPAN` (2) layers apart; cliff models exist for 0, 1 and 2
    (configurations `A`, `B`, `C`). After a cliff or water brush, a vertex `d` vertices away (rows or columns,
    whichever is more) from the nearest one the brush changed keeps its layer within `2d` of the brush's layer, which
    keeps the rule with the least change. **TODO:** whether World Editor moves the vertices around so, or stops the
    brush, is not compared.
  - A water surface lies at a layer's ground: water level `0x2000` for layer 2, `0x200` more for each layer up. Shallow
    water's ground lies one layer under it, deep water's two (with Lordaeron's `LSha` height -0.7, 38.4 and 166.4 units
    deep: the pathing's shallow and deep, [below](pathing.md)). So Shallow Water and Deep Water lower the ground one and
    two layers under the layer pressed on, set the water flag (`0x40` of the ground byte in version 11, `0x100` in 12)
    and give the surface of the layer pressed on; the dry vertices in the ring around the brush take the same level,
    as 96% of the maps' dry vertices next to water have their water's. **TODO:** whether a cliff brush takes water away
    from the ground it raises, which layer counts as pressed when a stroke begins on water (here the vertex's), and
    which vertices around a stroke take the level, are not compared.
  - Every ramp of the maps is three vertices deep across a one-layer cliff: the foot (on the lower layer, which the
    renderer lifts half a layer, `W3E_RampMidpoint`), the vertex below it and the one above it on the upper layer, all
    three flagged (`0x10` of the ground byte, `0x40` in version 12), and as wide as the brush was (3 to 15 vertices,
    most 5 to 8). Ramp flags each vertex under the brush that is such a foot, with its two neighbours; where there is
    no one-layer cliff it changes nothing. A layer brush over a ramp takes the ramp away. **TODO:** how World Editor
    takes a ramp away, and a foot on two sides at a cliff's corner (two ramps here), are not compared.
  - Nibble 15 (`BZ_WC3_NO_CLIFF_TEXTURE`) is no cliff type; the renderer then searches the vertices around.
- **Cliff Type.** Its buttons are the open map's cliff types in `war3map.w3e`'s order, at most 15, each named by
  `TerrainArt\CliffTypes.slk`'s `name` string (`WESTRING_CLIFF_CLdi`) and drawn as its `groundTile`'s texture cell, as
  Apply Texture draws that tile; a type the table lacks shows its id, a row without a name or a known `groundTile` is
  logged. The first is chosen when a map opens; the cliff and water brushes give the chosen one. On a map without cliff
  types the vertices keep theirs. **TODO:** World Editor's Cliff Type pictures, and whether Apply Cliff paints the
  type's `groundTile` onto the ground, are not compared; the renderer lays it on cliff cells as it draws them, so a
  grass cliff raised on dirt shows grass with hard edges beside it.
- **A stroke.** The press keeps a copy of every vertex and applies the brush once; while the button is down it applies
  again every `ED_BRUSH_TICK` (100 ms) where the pointer is (`Ed_BrushFrame`, from the frame's `Ed_ViewFrame`); a
  texture or cliff brush also applies wherever the pointer moves, and a cliff brush keeps the layer of its press for the
  whole stroke, so holding it changes nothing more. Let
  go, the rectangle of vertices that differ from the copy (the layers a cliff brush moved around it included) becomes
  one `CMD_TERRAIN` edit holding them before and after,
  so undo and redo restore every byte. The doodads and units whose ground moved (the ground between a cell's four
  vertices, as the game decodes a vertex: height, cliff layer, `HEIGHT_COR`) move up or down with it, and the edit
  keeps each one's z before and after; the game spawns a doodad at the z `war3map.doo` stores, so a raised hill would
  bury it otherwise. **TODO:** whether World Editor 1.29.2 moves placed doodads and units with the ground has not been
  checked. A save holds the new heights and z; a stroke undone saves the map as read.
- **The renderer.** After each application and each undo or redo, the editor encodes `war3map.w3e` and hands it to
  `re.UpdateMapFilePart` with the rectangle of vertices that can have changed (`Ed_BrushApply`, `Ed_TerrainApply`): a
  height or texture brush's footprint, the vertices beside it for Ramp, `ED_SETTLE_REACH` (8) vertices around it for a
  cliff or water brush, whose layers settle that far; an edit's own rectangle for undo and redo. Modify Tileset,
  Replace Tiles, Replace Cliff Type, Reset Texture Variations and Map Size hand the whole file to `re.UpdateMapFile`.
  The renderer refuses a file whose version differs, a rectangle off the map (both logged), or a map whose sides
  are not whole 32-cell segments (every World Editor map size is); new tile lists, another size or another corner
  build the whole terrain again, whatever rectangle was named ([Modify Tileset](tileset.md),
  [Map Size](map-size.md)); otherwise it decodes the rectangle's vertices in place (`R_W3ReadVertices`; the
  whole map's for a whole file), marks ramp midpoints in the rectangle and the ring of vertices around it as a map load
  does (a ramp's low end follows its neighbours),
  compares each of those with the one it had and marks the changed ones' segments dirty, so only those rebuild
  (ground, cliffs, water) at the next frame, once however many applications the frame's events made. The camera
  height map is filtered again only where its kernel (4 vertices) reaches the rectangle, and the shore waves (from
  `war3map.w3i`'s flags, read when the map registered) are rebuilt only when a vertex within two of the rectangle is
  or was water. Nothing in a stroke's path walks the whole map: [Stroke cost](#stroke-cost) has what did and what it
  cost. A ramp vertex on the map's west or south edge has no neighbour past the edge (the lookup wrapped to the far
  edge before). The comparison takes each vertex's ground as the
  map has it, not as the cliffs painted it, and a rebuilt segment bakes its cliffs before its ground; a painted ground
  that changes how many tiles a ground layer has there makes that layer's buffer again at its new size
  ([terrain deformation](../games/warcraft-3/terrain-deformation.md)). Before, an Apply Texture stroke changed the map but
  not the picture, and each edit logged a refused ground slice for every cliff segment of the map. A rebuilt segment
  takes the fresh build's `layer_mask` with its layers (`R_W3RebuildSegmentGeometry`): the draw skips a segment's
  layers by that mask, and one kept from registration (water alone on a map without cliffs, such as a new map) hid
  every cliff an edit raised there, black holes along the banks until the map was opened again (issue #410).
- **Blight in the viewport.** The renderer draws blight from the view's `terrain_mask`, which a game fills from its
  server's blight; the editor fills it from the vertices' blight flags, one cell of `TILE_SIZE` per vertex from the
  map's corner (`ed.doc.blight`), so a map's blight shows as it is painted. An edit reads the cells of its rectangle
  and `ED_BLIGHT_REACH` (2) vertices around it again and gives the mask a new generation only when blight lies there or
  went from there (the renderer keeps blight off the corners of a cliff's tiles, so a cliff brush beside blight counts
  too): a new generation makes the renderer build the whole map's blight again, which every application of any brush
  did before. The renderer asks the mask before it classifies a corner's tiles (`R_BlightTileCacheUpdate`), so that
  build costs what the map's blight is, not what the map is.
  Before, the editor drew no blight at all. The blight texture is the tileset's, as the renderer loads it for any map.
- **The pathing.** A stroke rebuilds the `war3map.wpm` cells its vertices decide, as [below](pathing.md).
- **The shadows.** A stroke bakes the `war3map.shd` cells its vertices can shade, as [below](shadows.md).
- **The minimap.** Saving a map a stroke changed draws its `war3mapMap.blp` and `war3map.mmp` again, as
  [below](minimap.md).
- **Not yet.** The brushes' measurements against World Editor 1.29.2 (the TODOs above and in
  [Modify Tileset](tileset.md)) are the next parts.
- **Checks.** `editor.terrain_palette_follows_the_edition`, `editor.height_brushes_shape_the_vertices`,
  `editor.a_terrain_stroke_is_one_edit_with_what_stands_on_it`, `editor.paints_terrain_by_mouse_from_the_palette`,
  `editor.apply_texture_shows_the_maps_tiles`, `editor.texture_brushes_paint_tiles_and_blight`,
  `editor.a_texture_stroke_is_one_edit_with_its_pathing` and `editor.paints_textures_by_mouse_from_the_palette` in
  `make test-commands` (`games/warcraft-3/tests/test_editor_terrain.c`, sharing `test_editor.c`'s hand through
  `test_editor.h`). The fixture `WorldEditData.txt` of each edition has its own icons, sizes, button size, colour,
  cell rarities (Reign of Chaos draws only `03`, `16` and `17`, 1 : 2 : 5; The Frozen Throne only `09`, its `17`
  missing) and Smooth weights (0.70/0.30 and 1.00/0.10; 0.50/0.50 and 0.90/0.20); the Reign of Chaos one names a size
  past the limit through a key the strings lack and has a Blight row, The Frozen Throne one none; both have Boundary
  and Remove Boundary with their own icons. The fixture `Terrain.slk` of each edition names `Ldrt` and `Lgrs`, The
  Frozen Throne's with its own grass texture, and the tiles [Modify Tileset](tileset.md)'s tests take. The height
  brushes paint the codec maps' 5 by 5 vertices (version 11, and 12 for `F33.w3x`), the textures the pathing map's 9
  by 9 (and `F33.w3x`); the stand-in renderer keeps the last `UpdateMapFile`, the last view's blight mask, and gives
  terrain textures a size so a button's cell can be checked.
  Apply Cliff: `editor.apply_cliff_follows_the_edition`, `editor.cliff_brushes_set_layers_and_settle`,
  `editor.water_brushes_flood_below_the_layer_pressed`, `editor.ramp_brush_joins_the_layers_of_a_cliff`,
  `editor.a_cliff_stroke_is_one_edit_with_what_stands_on_it` and `editor.raises_cliffs_by_mouse_from_the_palette`
  (`test_editor_cliff.c`) on the pathing map, whose fixture lists the cliff types `CLdi` and `CLgr`. Reign of Chaos'
  `WorldEditData.txt` has the five layer rows and Ramp, Deep Water and Shallow Water; The Frozen Throne's a sixth layer
  row (cut) and no Shallow Water, so Ramp is its seventh button. The fixture `CliffTypes.slk` gives `CLdi` the ground
  tile `Ldrt` and `CLgr` `Lgrs` in Reign of Chaos, the other way round in The Frozen Throne. Turning off the settling,
  the shore or the ramp's neighbours makes the tests fail.
  `renderer_terrain.map_editor_terrain_update_marks_only_changed_segments` in `make test-renderer-model` (Linux) covers
  the renderer's side: an unchanged file marks nothing, a changed vertex marks its segment, a seam vertex both, a new
  ramp its midpoint, and another size, a short file or another file name is refused.
  `renderer_terrain.map_editor_cliffs_on_a_cliffless_map_are_drawn` (`tests/test_renderer_cliff_rebuild.inc`): a
  segment's mask follows its layers when cliffs come and go; `editor_ai_cliff_redraw.*`
  (`test_editor_ai_cliff_redraw.c`): after `ed_terrain ... water` and `... cliff` the renderer holds the document's file.
  A stroke's rectangle: `editor.a_brush_stroke_hands_the_renderer_only_its_rectangle` (`test_editor_stroke.c`, both
  editions): each application, undo and redo hands the file with the rectangle above, an application that changes
  nothing hands nothing, and the mask's generation moves only where blight is; its stand-in renderer counts every
  vertex that changed outside a part's rectangle (`te.strays`), which `TE_RendererHasDoc` holds at none for every
  editor test. `renderer_terrain.map_editor_brush_stroke_reads_only_its_rectangle` (`tests/test_renderer_map_part.inc`,
  in `make test-renderer-model`): a vertex changed outside the rectangle is not read, only the rectangle's segments
  are marked, a ramp's midpoint follows a neighbour changed beside it, a rectangle off the map is refused.
  `renderer_view.camera_height_update_filters_only_around_the_change` (`make test-renderer-view`): the samples around
  a change equal a whole build's, one past the kernel's reach is not touched.
  Boundary: `editor.boundary_brushes_close_the_tiles_they_mark` (`test_editor_tileset.c`, both editions and version
  12): the flag alone changes, a stroke closes the tile it marks (`0xCE`) and opens the one it clears, undo puts every
  byte and cell back.

## Stroke cost

What a brush application costs on a small and a large map, before and after strokes named their rectangle ("The
renderer" above). Measured on 2026-12-06 with a timer around the editor's loop in `client/cl_editor.c` (events, the
frame, the swap; the loop then sleeps up to `EDITOR_FRAME_MS`, 16), debug build, hidden 1920x1080 window, German
1.29.2 data, New Map Lordaeron Summer, camera at 3000, brush size 8: an Apply Texture stroke 3600 units long
(`ed_stroke -1800 0 1800 0`, about 68 frames, an application a frame) and Raise held 300 frames at the map's middle,
where four segments meet. Milliseconds a frame, the loop's work in brackets:

| Map | Case | Before | After |
|---|---|---|---|
| 256x256 | idle, 300 frames | 23.8 (5.2) | 17.7 (3.5) |
| 256x256 | Apply Texture stroke | 80.0 (68.3) | 17.4 (8.4) |
| 256x256 | Raise held | 150.6 (149.8) | 20.9 (8.0) |
| 64x64 | idle, 300 frames | 22.2 (2.3) | 17.6 (2.0) |
| 64x64 | Apply Texture stroke | 30.5 (14.7) | 17.8 (5.4) |
| 64x64 | Raise held | 30.0 (11.7) | 19.3 (4.7) |

The idle rows differ only by what else the machine was doing. Where one application on 256x256 spent its time
before, by timers in each stage (Raise; milliseconds): the renderer's blight layer built again for the mask's new
generation 80 (`R_BlightTileCacheUpdate` classified the tiles at every corner of the map), the camera height map 29,
the dirty segments' rebuild 18 (cliff weld 7, ground 7, segments 3; four segments at that spot), the shore waves 9,
the editor's blight mask 2, decoding, ramp marks and comparing every vertex 2.6, encoding the file 0.1. So the file
itself was never the cost; the whole-map passes behind it were. What is left is the segments' rebuild, a frame at
most. Raise also acts every `ED_BRUSH_TICK` of the clock: at 150 ms a frame it got 6 or 7 applications a second
instead of 10. **TODO:** letting go still costs one long frame on a large map (130 ms after a held Raise, up to
860 ms after a long texture stroke on 256x256): `Ed_TerrainPush` compares every vertex with the stroke's copy and
rebuilds the pathing and the shadows of the stroke's whole rectangle.
