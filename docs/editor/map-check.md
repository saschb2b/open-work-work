# Map Check

Part of the [map editor](../editor.md) and of
[issue #550](https://github.com/saschb2b/open-work-work/issues/550) (melee maps). World Editor 1.29.2 says whether a
map is a melee map ([melee maps](melee.md)), not whether it is a fair or a playable one. Map Check reads the open map
as a melee maker would before shipping it and lists what it finds in the Console. It never stops a save or a test.

## What a map maker does

| Input | What it does |
|---|---|
| Advanced menu, the row after the Symmetry modes; or the Command Palette (`Ctrl+K`, "Map Check") | Runs the checks: one Console row per finding, then the count as a row and a toast; the Console comes to the front of the bottom dock |
| A click on a row that names an object | Centres the view on it and selects it alone (the row keeps the object's creation number, so it still finds it after other edits) |
| `ed_mapcheck` (console, scripts, the AI bridge) | The same run; replies `mapcheck problems=N` |

## The checks

| Row | Kind | When |
|---|---|---|
| `<player> has no start location.` | warning | A `war3map.w3i` player owns no start location (`sloc`). The players are the Unit palette's owners before the two neutrals, named as the palette names them. A start location of a player the map does not list never plays and is ignored |
| `<player>: a town hall cannot be built on the start location.` | warning, goes to the start | A cell of the start location's pathing texture is off the map or has `WC3_PATH_UNWALKABLE` or `WC3_PATH_UNBUILDABLE` in `war3map.wpm`. The texture is `WorldEditData.txt`'s `StartLocPathingTexture`, which in 1.29.2 is `PathTextures\16x16Simple.blp`, a town hall's footprint (`mpqtool -data <install> cat "UI\WorldEditData.txt"`) |
| `The map has no gold mine.` | warning | No placed unit has `Agld` in its `UnitAbilities.slk` abilList |
| `<player>: the nearest gold mine is N away, M farther than at the closest start.` | warning, goes to the start | A start location's nearest gold mine is more than one tile (128 world units, `ED_MC_GOLD`) farther than the closest start's |
| `<player> cannot reach <first player> on foot.` | warning, goes to the start | The first start location cannot walk to it: a flood fill over `war3map.wpm` cells without `WC3_PATH_UNWALKABLE`, side by side |
| `Gold mine with no mirrored counterpart.` | warning, goes to the mine | See below |
| `The start locations are not symmetric, so gold mines are not compared.` | note | No symmetry puts every start location on one |
| `The map has no pathing (war3map.wpm): buildable ground and paths are not checked.` | note | The map has no `war3map.wpm`, or one that does not fit its terrain (`W3_PathingFits`) |
| `Map Check: N problems.` / `Map Check: no problems.` | the count | Notes are not problems |

**The mirror check.** With two or more start locations, the centre is their average. Six symmetries are tried about
it: a half turn, the mirrors left | right and top | bottom, a quarter turn and the two diagonal mirrors
(`ed_mc_syms`). A symmetry counts when every start location's image lands within half a tile (64 world units,
`ED_MC_NEAR`) of a start location. Of those, the one that leaves the fewest gold mines without a mine at their image
names them (the first in that order on a tie). A map with two start locations usually fits several symmetries; taking
the best one means a mine is reported only when no fitting symmetry explains it.

## Design decisions

Retail has no such check, so these were decided with the game-design skill
(`interface/guidance-and-feedback.md`, error prevention and feedback that carries information):

- **Rows, not a dialog.** The findings are notes a maker works through while editing, so they go to the Console with
  a link to their object; a modal list would have to be closed before the first fix. The count also comes as a toast,
  so a run with the Console scrolled or hidden still answers.
- **Thresholds in world units of the placement grid.** One tile for gold distance: every worker trip walks it twice,
  so a tile is already a measurable difference in income. Half a tile for mirroring: start locations and gold mines
  snap to the grid, so a true mirror image lands nearer than that.
- **Pathing as the map stores it.** The checks read `war3map.wpm`, which the editor keeps up to date with terrain and
  doodad edits ([pathing](pathing.md)); units do not stamp it, as in the game.

## Code and tests

- `games/warcraft-3/editor/ed_mapcheck.c` (`ed_mapcheck.h`): the checks, the rows, the menu row, the command and the
  Command Palette entry. Its texts are `OWWSTRING_MAPCHECK*` in `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt`.
- `ed_console.c`'s `Ed_ConsoleText`: a row's text, for rows the drawer has scrolled away.
- `games/warcraft-3/tests/test_editor_mapcheck.c` (`tools/oww.py test commands 'editor_mapcheck*'`): on the pathing
  maps of both editions, every warning, a row's click, a clean map from the Command Palette, and both notes.
