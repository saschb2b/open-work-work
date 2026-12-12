# Modify Tileset

Part of the [map editor](../editor.md), milestone [M2: terrain (begun)](terrain.md).

World Editor's Advanced menu (`WESTRING_MENU_ADVANCED`) holds, as far as the editor has them and in their
`WorldEditStrings.txt` order, `WESTRING_MENU_MODTILESET`, `WESTRING_MENU_REPLACETILES`,
`WESTRING_MENU_REPLACECLIFFTYPE`, `WESTRING_MENU_GAMECONSTANTS`, `WESTRING_MENU_GAMEINTERFACE`
([their page](gameplay-constants.md)) and `WESTRING_MENU_RESETTEXVAR`. The first three change `war3map.w3e`'s tile lists (its base tileset letter, custom flag, ground
tiles and cliff types) and the vertices that name them; `ed_tileset.c` holds them.

![Modify Tileset over Twisted Meadows in a German install: the base tileset's menu on Lordaeron Summer, the map's tiles with the cliff tiles outlined red, Use custom tileset on and Northrend's tiles under the additional textures, every part where UI\WorldEditLayout.txt's TilesetDialog puts it](../images/editor-m2-tileset.jpg)

![Twisted Meadows after Modify Tileset took Northrend: each tile on the ground became its Terrain.slk convertTo counterpart, and the viewport draws the map with Northrend's textures, cliffs and water](../images/editor-m2-tileset-northrend.jpg)

- **The data.** `UI\WorldEditLayout.txt`'s `[TilesetDialog]`, `[ReplaceTilesDialog]` and `[ReplaceCliffTypeDialog]`
  place every part (`<Part>_Pos` and `<Part>_Size`, `ed_we.c`'s `ed_parts`); `UseCustom` and `SwapCheck` have a
  position only, so a checkbox is as wide as its text and box (`ED_CHECK_W`, 24 pixels) and a label high.
  `UI\WorldEditData.txt`'s `[TileSets]` lists the base tilesets, `L=WESTRING_LOCALE_LORDAERON_SUMMER,<blight texture>`,
  in the menus' order (1.29.2 has 18 rows; `//#LINENOBETA` and commented rows are passed over; the INI cache keeps no
  order, so the section is read from the text). Their names are in `UI\WorldEditGameStrings.txt`, the strings World
  Editor shares with the game, which the editor reads after `WorldEditStrings.txt` as one text. A tileset's own lists
  are the `TerrainArt\Terrain.slk` tiles whose id begins with its letter and the `TerrainArt\CliffTypes.slk` cliff
  types whose id's second letter it is, in the tables' order (`W3_InTileset`). `Terrain.slk`'s `convertTo` gives a
  tile's counterparts in the other tilesets (`Ldrt` lists `Fdrt`, `Wdrt` and more; at most `ED_CONVERTS`, 20; 1.29.2's
  longest has 16), `CliffTypes.slk`'s `groundTile` the tile a cliff type lays: a cliff tile.
- **Reset Texture Variations** (`WESTRING_MENU_RESETTEXVAR`, no dialog; `ed_terrain.c`'s `Ed_CmdResetVariations`)
  draws every vertex's ground variation anew from `UI\WorldEditData.txt`'s `[TerrainCellRarity]`, as a painted vertex
  draws its own ([terrain](terrain.md)); tile, flags and cliff variation stay. One terrain edit
  (`test_editor_texvar.c`). **TODO:** World Editor 1.29.2 is not compared for its weights or for vertices it leaves.
- **The Advanced menu's other entries.** Reset Height Field (`WESTRING_MENU_RESETHEIGHT`) and Adjust Cliff Levels
  (`WESTRING_MENU_ADJUSTCLIFFLEVELS`) open dialogs `WorldEditLayout.txt` has no section for (only their titles,
  `WESTRING_RESETHEIGHT` and `WESTRING_ADJUSTCLIFFLEVELS`, are data), so their fields are not known from the data.
  Gameplay Constants and Game Interface have [a page of their own](gameplay-constants.md). Replace Doodads and
  Replace Units (`[ReplaceDoodadsDialog]`, `[ReplaceUnitsDialog]`), Random Groups
  and Item Tables (`[RandomGroupsDialog]`, `[ItemTablesDialog]`) have layout sections and are not built; View Entire
  Map, Enforce Water Height Limits, Enforce Camera Bounds and Reset Fixed Object Heights are toggles and a command of
  the viewport, not built either.
- **Modify Tileset** (`WESTRING_MODIFYTEXTURES`) is `Dlg_Size` large with Use custom tileset
  (`WESTRING_MODTEX_USECUSTOM`) on and `DlgNoExtra_Size` without the additional textures. Its parts:
  - The base tileset's menu (`WESTRING_MODTEX_BASETILESET`). Picking another tileset makes the lists that tileset's
    own; each tile the vertices stand on becomes the first of its `convertTo` ids in the new tileset, each cliff type
    the new tileset's one whose ground tile is its own ground tile's counterpart; one with no counterpart takes the
    list's first, logged. A tileset whose tables give it no tile or no cliff type is not taken, logged.
  - The base palette: the lists' ground tiles, each its texture's upper-left cell as Apply Texture draws it, the chosen
    one overlaid and named above them, the cliff tiles outlined red (`WESTRING_MODTEX_CLIFFNOTE`: "Cliff tiles (red)
    may not be added, removed, or replaced"; the colour is World Editor's code's, not its data's). With Use custom
    tileset on, Shift Left and Shift Right move the chosen tile in the list (the vertices keep their tiles), Remove Tile
    takes it out (not a cliff tile, not the last) and its vertices take the list's first. Space used and space left
    count tiles of `ED_MAX_TILES` (16).
  - Additional textures (`WESTRING_MODTEX_ADDITIONALTEX`, custom only): a menu of `[TileSets]` and that tileset's own
    tiles. Add Tile puts the chosen one at the list's end, Replace Tile in the chosen base tile's place, whose vertices
    then stand on it; neither takes a cliff tile or a tile the list has, and Add Tile no seventeenth. The AI bridge's
    `ed_tileset` runs Add Tile and Remove Tile through the same code ([tile list](ai-tileset.md)).
  - Turning Use custom tileset off with lists that are not the base tileset's own asks
    `WESTRING_WARNING_REVERTINGTILESET` in `[StringDialog]`'s size: Yes makes them its own (as picking the tileset
    does), No keeps the custom tileset.
  - OK makes the changes one edit (`CMD_TILESET`, `WESTRING_UNDO_MODIFY_TILESET` in the Edit menu): every vertex takes
    its tile's and cliff type's new place, `war3map.w3e` the lists, letter and custom flag, `war3map.w3i` the letter
    (`ground`; a map keeping `w3i` raw keeps its letter, logged), the whole map's pathing is rebuilt from the new
    tiles' `Terrain.slk` flags and water, Apply Texture and Cliff Type show the new lists, and the Doodad palette
    ([M3](placement.md)) the new tileset's objects. OK on the lists as the map has them is no edit; Cancel drops the changes. Undo and redo put the vertices, lists, letter and pathing back.
    A map listing more than `W3_MAX_GROUNDS` (64) tiles or cliff types is not opened in the dialog (a message).
- **Replace Tiles** (`WESTRING_REPLACE_TILES`) and **Replace Cliff Type** (`WESTRING_REPLACE_CLIFFTYPE`): an old and a
  new of the map's tiles (cliff types) in two menus, named as the palette names them, and Swap (`..._SWAP`). OK moves
  every vertex on the old one to the new one, with Swap every one on the new one to the old; the vertices keep their
  variations. One edit (`CMD_REPLACE_TILES`, `CMD_REPLACE_CLIFFS`; `WESTRING_UNDO_REPLACE_TILES`, `..._CLIFFTYPE`) that
  rebuilds the pathing where vertices changed, unless none did.
- **The renderer.** `re.UpdateMapFile` takes a `war3map.w3e` with another tileset or other tile lists and builds the
  terrain again whole as at registration (`R_W3Retile`): a new tileset's archive, Blight texture and water style, the
  segments, cliffs, ground layers, shore waves and camera heights. The renderer has no light per tileset, so nothing
  else follows. Another version, size or corner is still refused (logged).
- **The 1.29.2 maps** (`maptool -tileset` over the 187 below the install's `Maps` folder, with `War3x.mpq`'s tables
  over `War3.mpq`'s): every map's `war3map.w3e` letter is its `war3map.w3i` letter. 149 of the 166 without the custom
  flag hold exactly their tileset's own lists; the other 17 add cliff types (`(2)HillsOfGlory`'s `CLno`) or a tile
  (`(3)Nighthaven`'s `CAc2`), and `FrozenThrone\(4)TurtleRock` lists 17 cliff types, more than a vertex's four bits
  name. Of the 21 with the flag, 20 hold other lists. The maps hold 6 to 11 ground tiles, none near 16, and 1 to 3
  cliff types but TurtleRock. In 10 maps a cliff type lays a tile the map does not list (TurtleRock 15 of them, the
  others one). Lordaeron Summer (39 maps), Ashenvale and Barrens (23 each) and Sunken Ruins (17) are the most used.
- **TODO**, not compared with World Editor 1.29.2: what a new base tileset does to a custom tileset's own tiles (here
  the lists become the new tileset's) and to a tile without a counterpart (here the list's first); which tile a removed
  tile's vertices take (here the first); which buttons it greys when (here what the cliff note and the 16 tiles
  forbid); whether the additional palette lists a tileset's tiles or all, and how it counts the texture space (here one
  of 16 per tile); whether a palette's title stands above its buttons (`BasePalTitle`, `ExtraPalTitle`); whether
  Replace Tiles keeps variations and Replace Cliff Type repaints the ground under the cliffs (here no); whether it
  rebuilds the whole map's pathing (here yes); when it sets the custom flag, as 17 maps hold lists other than their
  tileset's own without it.

```bash
build/bin/maptool -tileset "Maps/(2)HillsOfGlory.w3m" -data War3.mpq -data War3x.mpq -v   # map's lists, tileset's own
```

Checks: `editor.tileset_data_follows_the_edition`, `editor.modify_tileset_changes_the_base_tileset`,
`editor.modify_tileset_edits_a_custom_tileset` and `editor.replaces_tiles_and_cliff_types_by_mouse`
(`games/warcraft-3/tests/test_editor_tileset.c`, by mouse in both editions) on the pathing map, whose undo puts every
vertex, list and cell back and whose save holds the new lists. The fixture `[TileSets]` lists Northrend, Lordaeron
Summer and Sunken Ruins (with a `//#LINENOBETA` line and a commented row) in Reign of Chaos and Lordaeron Summer and
Northrend in The Frozen Throne, each named from its own `WorldEditGameStrings.txt`; `Terrain.slk` adds `Lrok`, `Ndrt`
and `Nsnw` (snow, unwalkable in Reign of Chaos only, so the rebuilt pathing tells the editions apart) with `convertTo`
chains, `CliffTypes.slk` `CNdi` on `Ndrt`; each edition's `WorldEditLayout.txt` and strings give the three dialogs
their own sizes and texts. The texts are short: Nuklear cuts a text to its widget, and a test finds a button by its
text. `renderer_terrain.map_editor_tile_list_change_rebuilds_the_terrain` in `make test-renderer-model` (Linux): new
tile lists and a new tileset are taken and the terrain built again; another size is refused.
