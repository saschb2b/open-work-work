# Minimap

Part of the [map editor](../editor.md), milestone [M2: terrain (begun)](terrain.md).

A map's preview is `war3mapMap.blp` (the picture) and `war3map.mmp` (the icons drawn over it: Custom Game, the LAN
screens, the map browser and the loading screen show both). Saving a map whose terrain, margins or placements changed
draws both again as World Editor 1.29.2 draws them. The rules were read off the maps of the 1.29.2 install;
`maptool -minimap` rebuilds a whole map with them and measures the result against the map's own. The builder is
`games/warcraft-3/common/w3_minimap.c`, GL-free, shared by the editor and `maptool`; `w3_blp.c` writes the file.
World Editor.exe was never run: everything below comes from the maps and the game's tables.

- **When.** `Ed_Write` calls `Ed_Minimap` before `W3Map_Save`. It rebuilds both files when `war3map.w3e`,
  `war3map.w3i`, `war3map.doo` or `war3mapUnits.doo` no longer encodes to the bytes it was read as (`W3Map_Changed`).
  A map opened and saved, or one whose edits were all undone, keeps both byte for byte. The log names the reason and
  the files stay as read when: `war3map.w3i` is kept raw (its margins are unknown), the map lacks either file,
  `war3map.mmp` or a placement file is kept raw, or the game data lacks a table. **TODO:** World Editor writes both
  files into every map; a map without them does not get them yet.
- **The file.** BLP1, JPEG compression, 256 by 256 (`W3_MINIMAP_SIZE`), one mipmap, alpha bits 0. The shared JPEG
  header at byte 156 is the `uint32` 572 and then a tables-only JPEG stream: IJG quality 40 (`W3_MINIMAP_QUALITY`,
  the tables of every 1.29.2 minimap), the standard Huffman tables, an EOI the 572 leaves out, zeros to 1180. The
  frame starts at 1180 with SOF0: four components, blue, green, red, alpha, ids 0 to 3, every one on table 0 and not
  subsampled. Picture type 5 when every pixel is opaque, 3 when the picture has transparent margins.
  `STBI_WARCRAFT3_BLP_JPEG_RGBA_BANDS` makes `stb_image` read the four bands back without a colour transform.
- **The frame.** The picture shows the playable area: `war3map.w3e`'s vertices less `war3map.w3i`'s margins (left,
  right, bottom, top). The longer side spans the 256 pixels. Along the shorter side `count = floor(side * 256 /
  longer)` pixels are drawn after `pad = (256 - count) / 2` (integer) transparent ones, and a tile is `k = (256 - 2 *
  pad) / side` pixels. Pixel (x, y) shows the terrain at vertex `x0 + (x + 0.5 - pad) / k`, `y1 - (y + 0.5 - pad) /
  k`. Every alpha mask of the 187 maps below the install's `Maps` folder matches this rule.
- **A pixel's colour**, in this order:
  - the ground tile of the vertex south-west of the point: the average colour of its texture's base cells, the left
    square of an extended texture (`TerrainArt\Terrain.slk` `dir` and `file`);
  - a cliff where the cell's four corners lie on different layers: the upper-left quarter of the cliff texture of the
    highest corner's cliff type (`TerrainArt\CliffTypes.slk` `texDir` and `texFile`), the tileset archive's own
    (`L.mpq\...`) before the base one;
  - water over the vertex: `TerrainArt\Water.slk`'s row `<tileset>Sha`, `mmRed`, `mmGreen`, `mmBlue` laid over at
    `mmAlpha`, once, and a second time where the water is deeper than `W3_PATH_DEEP` (52);
  - a doodad or destructable whose `Doodads.slk` or `DestructableData.slk` row has `showInMM` and `useMMColor`: its
    `MMRed`, `MMGreen`, `MMBlue` over its pathing texture's footprint (the texture's pixels / 4 tiles a side).
  - Then `UI\WorldEditData.txt` `[MinimapGeneration]`: a median filter of `MedianRadius` (2 in 1.29.2), noise of
    `NoisePercent` (10) and a Gaussian blur of `BlurRadius` (0.5), each inside the drawn rectangle.
- **The icons** (`war3map.mmp`): type 0 for a gold mine (its `Units\UnitAbilities.slk` `abilList` holds `Agld`), 1
  for a neutral building (`Units\UnitUI.slk` `nbmmIcon`), 2 for a start location (`sloc`). Gold mines and neutral
  buildings come first in `war3mapUnits.doo`'s order, then the start locations in theirs. The position is the unit's
  pixel in the frame above, x rounded down and y up. The colour is stored blue, green, red, alpha: a start location's
  is its player's `ReplaceableTextures\TeamColor\TeamColorNN.blp`, the others are white.
- **How close.** `maptool -minimap` over the 187 maps below the 1.29.2 install's `Maps` folder, with `War3x.mpq`'s
  tables over `War3.mpq`'s. *Picture* is the average difference per colour band over the drawn pixels, *within 16*
  the share of bands no more than 16 apart; *icons* counts records equal in type, position and colour. No pixel is
  drawn by one picture and transparent in the other on any map.

  | Maps | Number | Picture | Within 16 | Icons | Maps with every icon |
  |---|---:|---:|---:|---:|---:|
  | Reign of Chaos melee | 43 | 8.74 | 85.6% | 1,040 of 1,065 | 18 |
  | Reign of Chaos scenario | 2 | 24.41 | 49.5% | 4 of 20 | 1 |
  | The Frozen Throne melee | 130 | 9.72 | 83.4% | 3,200 of 3,285 | 57 |
  | The Frozen Throne scenario | 10 | 12.43 | 77.1% | 62 of 174 | 0 |
  | The Frozen Throne community | 2 | 7.30 | 89.8% | 28 of 28 | 2 |
  | All | 187 | 9.72 | | 4,334 of 4,572 | 78 |

  Best `(4)Borderlands` (4.07), `(4)LostTemple` 12.58 with 20 of 21 icons, `(2)EchoIsles` 6.72 with every icon;
  worst `(1)TheDeathSheep` (40.96) and `(8)AzerothGrandPrix` (35.75).
- **TODO**, the gaps the maps show, none settled:
  - the icons that differ on the melee maps are start locations whose colour the map carries from an older editor:
    purple 191, 0, 255, green 0, 255, 0 and pink 230, 53, 170 are in no `TeamColor` texture or data file, and the
    older maps' yellow is 255, 252, 1 against the texture's 255, 252, 0;
  - a map's own object data (`war3map.w3u`, `w3d`, `w3b`) is not read, so a custom neutral building, gold mine or
    recoloured doodad shows as the tables say: the scenario maps' icons (`(6)BlizzardTD`, the tower defences) differ
    for it;
  - the noise's generator and seed are not World Editor's (`W3_MM_SEED`), so the noise differs pixel by pixel;
  - blight is not drawn in its own colour; `showInMM` without `useMMColor` draws nothing;
  - no retail map places an icon outside its playable area, so the clamp to 0..255 is not checked;
  - `TeamColor12` to `23` are optional: an install without them gives those players black.

```bash
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq                 # how close
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.blp -v  # keep it, icons
build/bin/maptool -minimap "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -save lt.w3m     # the map with both
```

Checks: `editor.minimap_draws_ground_cliffs_water_and_marks`, `editor.minimap_frames_a_long_map_and_orders_its_icons`,
`editor.minimap_writes_world_editors_blp`, `editor.a_changed_map_is_saved_with_a_rebuilt_minimap` and
`editor.an_unchanged_map_keeps_its_minimap` in `make test-commands` (`games/warcraft-3/tests/test_editor_minimap.c`)
on `Maps\Editor\Pathing.w3m` and `.w3x`. Their `war3mapMap.blp` is 4 by 4 of one colour, which no rebuild writes.
The fixtures give each edition its own colours: `[MinimapGeneration]` turns the filters off so a test reads the
colours themselves; `tools/wc3fixturegen.py pathtex` makes ground textures whose base cells differ from their right
half (`Lords_Grass-X`, The Frozen Throne's `Terrain.slk` grass, its own colour), cliff textures whose upper-left
quarter differs and the team colours; `Water.slk` has its own `mmAlpha` and colour per edition, `Doodads.slk` shows
`XTst` in its own colour, `UnitUI.slk` gives `nmrl` a neutral building's icon (retail gives it none) and
`UnitAbilities.slk` gives `ngol` `Avul,Agld`.
