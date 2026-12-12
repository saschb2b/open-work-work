# Shadows

Part of the [map editor](../editor.md), milestone [M2: terrain (begun)](terrain.md).

`war3map.shd` ([format](../games/warcraft-3/file-docs/shd-wpm.md)) follows the edits as World Editor 1.29.2 bakes it: an
edit bakes the cells it can change and leaves every other cell as the map holds it. The rules were measured on the
maps of the 1.29.2 install; `maptool -shadows` bakes a whole map with them and counts the cells that differ from the
map's own. The baker is `games/warcraft-3/common/w3_shadow.c`, GL-free, shared by the editor and `maptool`. World
Editor's strings name its two stages, "Computing Heights" and "Adding Object Shadows".

- **A cell.** One byte per pathing cell, `(w3e width - 1) * 4` by `(height - 1) * 4`, row 0 at the south:
  `0xFF` (`W3_SHADOW_DARK`) where the sun does not reach the ground at the cell's centre, else `0x00`.
- **The sun** is `UI\MiscData.txt` `[Light] Direction`, the vector from the sun to the world: (0.3, 0.3, -0.25) in
  1.29.2, so shadows fall north-east, 1.2 units in x and in y for each unit down.
- **The heights.** Each cell's height at its centre: where a cliff model stands, the top of that model; elsewhere the
  ground between the tile's four vertices (height, layer, `HEIGHT_COR`), a ramp's low end lifted half a layer as the
  renderer draws it (`W3_GroundVertex`). The cliff model is the one the renderer's `R_MakeCliff` picks and places:
  `Doodads\Terrain\<dir>\<dir><cfg><n>.mdx`, `<dir>` the `TerrainArt\CliffTypes.slk` `cliffModelDir` of the tile's
  cliff type (`rampModelDir` on a ramp transition), `<cfg>` its corners' layers over the lowest (north-west,
  north-east, south-east, south-west; `A B C`), or on a ramp transition the letters of 1.29.2's ramp rule
  (`W3E_ClassifyCell`, [cliff-transition classification](../games/warcraft-3/loading-and-assets.md#cliff-transition-classification)),
  turned -90 degrees, a transition moved by its table offset, its vertices on the lowest layer over the ground beneath
  them. `<n>` is the cliff variation of the tile's
  south-west vertex, 0 where that file is missing: it took `(4)LostTemple` from 98.733% to 98.898% of its cells and
  `(4)TwistedMeadows` from 98.592% to 98.971%.
- **Terrain shadows.** From a cell's height a ray rises towards the sun, sampled every `W3_SHADOW_STEP` (8 world units
  of height) over the heights between cell centres; the cell is dark where the ray passes under them. Sampling at the
  cell's centre beat a quarter, three quarters and a whole cell either way; a whole-cell shift of the result was
  worse, and an epsilon or an overhang changed nothing.
- **Object shadows.** A placed doodad whose `Doodads\Doodads.slk` `shadow` is 1 casts its model's triangles in their
  bind pose, turned by its angle, scaled by `war3map.doo`'s scale times the row's `defScale`, at its x, y and z; a cell
  is dark where its ray passes through a triangle above it. `defScale` took Dustwallow Keys from 95.17% to 99.44% and
  Typhoon from 90.65% to 96.41%. The model is `file` followed by the placement's variation, at most `numVar` minus
  one, when `numVar` is over 1, and `file` alone otherwise or when that file is missing. Destructables (trees among
  them), units and special doodads cast nothing: the game draws their shadows itself (`DestructableData.slk` `shadow`
  names a texture).
- **Only what Stand shows casts.** A geoset whose geoset animation (`GEOA`) hides it at the first frame of the model's
  first sequence named Stand (`Stand`, `Stand - 2`; not `Standing`) casts nothing, its alpha taken as the renderer
  takes it there: the first `KGAO` key inside Stand, else the static alpha; keys of other sequences never count and a
  global sequence's track leaves the static alpha. A model with no Stand casts every geoset. The Ashenvale
  fishing-village huts (`ASv0`..`ASv4`) carry a `PortraitBackground` quad, 230 by 1200 by 860 units, that only their
  Portrait sequence shows; baked in, it put a band of shadow some 1,400 units long beside every hut placed in the
  editor ([#421](https://github.com/saschb2b/open-work-work/issues/421)). 1.29.2's maps leave those cells lit: the rule
  changed 92 of the 281 maps, every one closer, NightElfX01 from 88.996% to 98.208% of its cells, (12)EmeraldGardens
  from 96.701% to 97.855%, (4)TidewaterGlades from 97.427% to 98.158%. Other shadow doodads with such geosets are the
  ruined huts (`ASx0`..`ASx2`), the city buildings (`YS00`..`YS15`), the Lordaeron barn, granary, inn and windmill,
  lantern posts, statues, ruins pillars and obelisks, and the Barrens and Ruins tree doodads.
- **Which cells an edit bakes.** A stroke: `W3_VertexShadows` of its vertex rectangle, the tiles whose cliff models
  its vertices choose or reach (`W3S_CLIFF_SEARCH` and `W3S_CLIFF_REACH`, 4 tiles round them), widened along the
  shadows by their reach (the highest ground or doodad top over the lowest ground, times the slope). A tile-list edit
  ([Modify Tileset](tileset.md), Replace Cliff Type) bakes the whole map, as every cliff's model may change. A
  doodad's move, delete or placement: `W3_ShadowsOver` of its model's cells (`W3_CasterCells`) where it stood and
  where it stands. Units, and doodads that cast nothing, bake nothing. The edit keeps the cells before and after
  (`edCmd_t.shade`, as the pathing's), so undo and redo put back what the map held. Opening and saving bake nothing,
  so a map saved unedited keeps its `shd` byte for byte. A bake reads only the heights its rays cross, the rectangle
  and the reach towards the sun, so a stroke costs what its rectangle does.
- **When the shadows stay as read.** A map without `war3map.shd`, one whose `shd` or `doo` is kept raw, a `shd` that
  is not one byte per pathing cell, or game data missing `Doodads.slk`, `CliffTypes.slk` or the sun: the log says
  which, and edits bake nothing. A model that is missing or has no triangle geosets is logged once and casts nothing.
- **The viewport redraws them.** When a stroke ends, and after a doodad's edit, its undo and its redo, `ed_path.c`
  (`Ed_ShadeRedraw`) hands the document's cells to the renderer: `re.UpdateMapFile("war3map.shd", cells, size)`
  rewrites the terrain's shadow texture as loading the map wrote it (`R_W3UpdateShadows` in
  `games/warcraft-3/renderer/w3m/r_war3map.c`, alpha half the cell). A buffer that is not one byte per pathing cell of
  the open map, or one sent with no map open, is refused and logged.
- **The models are read here, not by the renderer.** `W3_ReadMesh` reads an MDX's `GEOS` chunk: the vertices and
  triangle lists (`VRTX`, `PTYP`, `PVTX`), past the chunks it does not need (`NRMS`, `GNDX`, `MTGC`, `MATS` with its
  extents, `UVAS`/`UVBS`), into one block, leaving out the geosets Stand hides (`SEQS` and `GEOA` with its `KGAO`
  and `KGAC` tracks). The renderer's loader (`games/warcraft-3/renderer/mdx/r_mdx_load.c`)
  allocates through the renderer's import table (`ri.MemAlloc`) and keeps the whole model for drawing, so neither the
  editor's document code nor `maptool` can call it.
- **How close.** `maptool -shadows` over the 284 maps of the 1.29.2 install (the `Maps` folder, and the campaigns in
  `War3Local.mpq` and `War3x.mpq`), with `War3x.mpq`'s tables over `War3.mpq`'s. Three hold no shadow at all and are
  left out: `(8)Deadlands`, `(12)WormWar` and `(6)BlizzardTD` were never baked. *Found* is the share of the map's
  shadowed cells the bake shades too, *extra* the cells it shades that the map leaves lit, as a share of the map's
  shadowed cells, *match* the share of all cells that agree:

  | Maps | Number | Found | Extra | Match | Lowest match |
  |---|---:|---:|---:|---:|---|
  | Reign of Chaos campaign | 44 | 98.07% | 7.32% | 98.327% | 96.64% NightElf06 |
  | Reign of Chaos melee | 43 | 96.84% | 7.73% | 99.005% | 97.71% (4)MysticIsles |
  | Reign of Chaos scenario | 2 | 99.76% | 5.49% | 98.664% | 98.47% (4)WarChasers |
  | The Frozen Throne campaign | 53 | 97.82% | 9.67% | 97.657% | 85.73% OrcX02_04 |
  | The Frozen Throne community | 2 | 96.68% | 11.62% | 98.782% | 98.68% (2)Amazonia |
  | The Frozen Throne melee | 129 | 96.37% | 11.07% | 98.422% | 91.00% (8)GoldRush |
  | The Frozen Throne scenario | 8 | 93.31% | 8.22% | 98.051% | 95.62% (8)AzerothGrandPrix |
  | All | 281 | 96.97% | 9.52% | 98.385% | |

  `(4)LostTemple`: 42,221 cells shadowed in both, 960 only in the map, 3,553 only in the bake (98.898%).
- **TODO**, the gaps the maps show, none settled:
  - doodads whose z is fixed (`war3map.doo` flag `0x4`), such as the spires sunk 13 to 50 units into the ground on
    Typhoon and Copper Canyon: the maps leave the cells under them lit and their shadows shorter. Skipping them,
    casting from the ground's z, lowering them 50 or 100, scaling them 0.7 or 0.5, and dropping self-cover or back
    faces were each no closer;
  - straight cliff edges sit about a cell from the map's: on `(4)LostTemple` a `BAAB` cliff's shadow ends at cells
    153-156 in the map and 154-157 in the bake; the cause is not found;
  - a map's own doodad data (`war3map.w3d`), which can change a model, a scale or `shadow`, is not read by the bake
    (the viewport reads its model);
  - the models are in their bind pose; World Editor may pose them in their stand sequence first (the rocks, columns
    and statues the maps bake have one unanimated bone, so their poses are the same). Which geosets cast already
    follows Stand;
  - the lowest maps (OrcX02_04, (8)GoldRush) have not been looked at one by one.

```bash
build/bin/maptool -shadows "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq                 # counts the cells
build/bin/maptool -shadows "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.shd   # keep the bake
```

Checks: `shadows.*` in `make test-commands` (`games/warcraft-3/tests/test_shadows.c`, on a terrain and models built
there with a sun and a table scale no retail file has: the MDX reader with every chunk of a retail geoset and a
strip it skips; a doodad's shadow along the sun and none against it; a cliff's model asked for by its corners, type
and variation and shading its low side; a bake staying inside its rectangle and agreeing with a bake of the whole
map; a raised vertex's and a moved doodad's cells holding every cell they change; no bake without a sun above);
`editor.shadows_cast_the_geosets_stand_shows` and `editor.shadows_without_a_stand_cast_every_geoset`
(`test_editor_shadow_stand.c`, a model with a hut's PortraitBackground animation, at times no retail model has);
`editor.shadows_stay_as_read_until_an_edit`, `editor.a_stroke_bakes_the_shadows_around_it`,
`editor.a_doodad_edit_bakes_its_shadow`, `editor.a_placed_doodad_bakes_its_shadow` and
`editor.shadows_follow_the_edition` (`test_editor_shadows.c`) on `Maps\Editor\Pathing.w3m`, whose `shd` cells are all
`0x01`, which no bake writes, so a test sees which cells an edit baked. The fixtures in `resources-src/EditorData`
give each edition its own sun in `UI\MiscData.txt` ((0.4, 0.2, -0.5) and (-0.2, 0.6, -0.4)), `Doodads.slk` a `shadow`
column (`XTst` and `XFix` cast, `XFix` at `defScale` 1.3 in Reign of Chaos and 1.4 in The Frozen Throne) and
`CliffTypes.slk` the folders `TCliff` and `TRamp`; `tools/wc3fixturegen.py pathtex` generates the models (`XTst`'s
variation 0 `Wall0.mdx`, `XFix`'s `Post.mdx`, the cliff's four `TCliff` tiles) into the editor's `War3.mpq`.
