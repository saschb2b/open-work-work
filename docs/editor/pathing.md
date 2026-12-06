# Pathing

Part of the [map editor](../editor.md), milestone [M2: terrain (begun)](terrain.md).

`war3map.wpm` ([format](../games/warcraft-3/file-docs/shd-wpm.md)) follows the edits as World Editor 1.29.2 writes it:
an edit rebuilds the cells it touches and leaves every other cell as the map holds it. The rules were read off the
maps of the 1.29.2 install cell by cell; `maptool -pathing` rebuilds a whole map with them and counts the cells that
differ from the ones it holds.

- **A cell.** Cells are a quarter of a tile side, `(w3e width - 1) * 4` by `(height - 1) * 4`, row 0 at the south. A
  cell's nearest corner is vertex `((x + 2) / 4, (y + 2) / 4)`; its tile has corners `(x / 4, y / 4)` to one more.
  - A tile whose south-west corner carries the map edge (`0x4000` of the water word) or the boundary flag is `0xCE`.
  - Otherwise the cell starts as `0x40` (unswimmable) with the flags of its nearest corner's ground tile from
    `TerrainArt\Terrain.slk` `walkable`, `flyable`, `buildable` (`0x02`, `0x04`, `0x08` where 0).
  - Water: a corner is wet when its water flag is set and the surface (`(waterlevel - 0x2000) / 4` plus
    `TerrainArt\Water.slk` `height` of `<tileset>Sha` in tiles) lies over its ground. A wet nearest corner deeper than
    `W3_PATH_DEEP` (52 world units) makes deep water (tile flags without `0x40`, plus `0x0A`); shallower, shallow water
    (tile flags without `0x40`, plus `0x08`) where all four tile corners are wet, else shore (`0x48` over the tile's
    flags). The 1.29.2 maps put their deepest shallow cell at 51.90 and their shallowest deep one at 52.15. Water.slk
    `impassable` (Outland's abyss) makes any wet cell `0xCA`.
  - A tile whose corners lie on different cliff layers and are not all ramps is `0xCA` over its flags, unless its
    nearest corner is deep, or the whole tile is under water with a corner deep: then deep water. A ramp's low end lies
    half a layer up, where the renderer draws it (`W3E_RampMidpoint`), and water is measured from there: of the ramp
    rules tried, this matched 43 maps more and 1 fewer than measuring from the unlifted ground.
  - Blight at the nearest corner adds `0x20`.
- **The stamps.** The doodads of `war3map.doo`, in its order. A doodad stamps its `Doodads\Doodads.slk` `pathTex`
  (`PathTextures\*.tga`, uncompressed, row 0 at the bottom unless the origin bit says otherwise): red adds `0xC2`, green
  `0x04`, blue `0x08`. The texture is drawn for an object facing 270 degrees and turned counter-clockwise with it to
  the nearest quarter turn, its centre on the object's position rounded down to a cell. A destructable whose
  `Units\DestructableData.slk` `walkable` is 1 (a bridge) clears every cell its texture marks to `0x00`; other
  destructables, units and ids no table lists stamp nothing (the game places them), and `_` or `none` is no texture.
- **Which cells an edit rebuilds.** A stroke: `W3_VertexCells` of its vertex rectangle, the tiles they are corners of
  and the cells nearest them. A doodad's move: its texture's cells where it stood and where it stands; a delete: where
  it stood; a placement ([M3](placement.md)): where it stands. Units, buildings and start locations
  ([units and items](units-and-items.md): World Editor 1.29.2 stamps no footprint of theirs) and doodads that stamp
  nothing rebuild nothing. The edit keeps the cells before and after (`edPathCmd_t`, up to two rectangles), so undo and redo put back
  what the map held, even where it differs from the rules. Opening a map rebuilds nothing: World Editor does not
  either, and the 1.29.2 maps hold blocks of cells it left from before an edit.
- **When the pathing stays as read.** A map without `war3map.wpm`, one whose `wpm` or `doo` is kept raw, a `wpm` not
  as large as the terrain, or game data missing one of the four tables: the log says which, and edits change no cell.
- **The tables are the edition's**, read at `Ed_Init` through the editor's file system: The Frozen Throne's archives
  replace Reign of Chaos's tables whole. The textures are read once each and logged once when missing.
- **How close.** `maptool -pathing` over the 187 maps below the 1.29.2 install's `Maps` folder, with `War3x.mpq`'s
  tables over `War3.mpq`'s: 83 come back identical, and 0.430% of all their cells differ. 81% of those lie in three
  scenario maps whose own object data changes footprints, `(8)AzerothGrandPrix` (20.7%) and `(10)ExtremeCandyWar2004`
  and `2005` (6.9% each); most other maps differ in under 0.2% of their cells, in blocks World Editor left unrebuilt.
  `(4)TranquilPaths` differs in 472 cells (0.115%), cells the map holds as `0xCA`: the rebuild makes 404 of them `0x40`
  (the first at pathing cell 404,76) and 68 `0x48` (the first at 384,80), in the south-east. The game reads the map's
  own `war3map.wpm`, so they do not change where its units walk, and they are far from the north-west ramp whose
  Peasants stood still (that was the router, see
  [pathfinding](../games/warcraft-3/pathfinding.md#retail-move-destination-behavior)).
- **TODO**, not settled by the maps:
  - what the game reads `0x80` as (World Editor sets it with every wall; `WC3_PATH_SOLID` in `common/terrain.h`);
  - whether blight follows the nearest corner only;
  - whether a doodad without the wall channel stamps (the identical maps hold none);
  - a map's own doodads and destructables (`war3map.w3d`, `war3map.w3b`), which can change a `pathTex` or add an
    object, are not read yet;
  - the 270 degrees and the quarter turns fit every identical map; `MiscData.txt` `BuildingAngle` has the same value
    but is not read.

```bash
build/bin/maptool -pathing "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -v   # cells that differ, by value
```

Checks: `pathing.*` in `make test-commands` (`games/warcraft-3/tests/test_pathing.c`: every cell rule, the footprint
channels and row order, the quarter turns, a bridge clearing in placement order, a rebuild staying inside its
rectangle, the tables read from SLK text); `editor.a_stroke_rebuilds_the_pathing_around_it`,
`editor.a_doodad_edit_rebuilds_its_footprint`, `editor.pathing_follows_the_edition` and
`editor.pathing_that_does_not_fit_stays_as_read` (`test_editor_pathing.c`) on `Maps\Editor\Pathing.w3m`
(`tools/wc3fixturegen.py pathing`), whose every cell is `0x01`, which no rule builds, so a test sees which cells an
edit rebuilt. The fixture tables in `resources-src/EditorData` give Reign of Chaos `LSha` -0.5 and an unbuildable
`Lgrs` and The Frozen Throne -0.75 and a buildable one, so one cell is deep water in one edition and shallow in the
other; the pathing textures are generated into the editor's `War3.mpq` (`pathtex`). `wc3_mapcodec.*` round-trips the
pathing map too.
