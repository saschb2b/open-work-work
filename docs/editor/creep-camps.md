# Creep camps

A melee map's Neutral Hostile units guard in groups: the minimap marks each group as a camp, and a map maker reads a
camp by its strength and its loot. The editor shows the same camps: a row in the [Outliner](outliner.md) over the
camp's creeps, and a label on the map over them, `Level 7 · Items Dropped: Level 2`. The code is
`games/warcraft-3/editor/ed_camps.c`; the drops are `ed_drops.c`'s, the same list the
[Inspector](inspector.md#items-dropped) shows.

## Which units are a camp

The rule is the game's own (`games/warcraft-3/game/world/g_minimap_markers.c`, [minimap
markers](../games/warcraft-3/minimap-markers.md)), so the editor's camps are the ones a player will see:

- a creep is a placed unit of Neutral Hostile (`W3_NeutralSlot`: player 12 in a classic map, 24 in a wide one) that
  is a unit or a hero, not a building (`UnitBalance.slk` `isbldg`, a custom type's base's row);
- two creeps whose positions lie within `Units\MiscData.txt` `[Misc] CreepCampPathingCellDistance` pathing cells
  (26 in 1.29.2, 32 world units each: 832) are in one camp, and the link chains: A near B near C is one camp
  (union-find, the smaller index the root, so a camp is numbered by its first creep in `war3mapUnits.doo`);
- a creep alone is a camp of one, as the game marks it.

The game takes a creep's guard position; the editor takes its placed one, which is where it guards.

## What a camp says

| Part | From |
|---|---|
| Level | The sum of its creeps' levels: a hero's own `level`, else its type's `UnitBalance.slk` `level` (a custom type's base's row, **TODO** as in the Inspector: the map's object data is not read) |
| Drop level | The highest level of an item any creep drops (`ed_drops.c`): a random item's level digit, an item's `ItemData.slk` `Level`; a random item of any level counts none, and a camp that drops nothing shows no drop part |
| Colour | `UI\MiscData.txt` `[Minimap]`: `MinimapWeakCampColor` below `MinimapMiddleCampThreshold` (10 in 1.29.2), `MinimapMiddleCampColor` below `MinimapToughCampThreshold` (20), else `MinimapToughCampColor`; "A,R,G,B" |

The label is `WESTRING_LEVEL` and the sum, then ` · `, `WESTRING_UPTAB_DROPTABLE` (Unit Properties' Items Dropped
page), `:` and `WESTRING_LEVEL` with the drop level: World Editor's words, in the install's language. The number is
always written: the colour never carries the level alone (the game-design skill's `interface.md`, readability floor).

A key missing from either `MiscData.txt` is logged once at load (`no creep camps are shown`) and the editor shows no
camps, as the game then draws no camp marker.

## In the Outliner

The units that are no creep come first; then each camp as a row, its badge the number of its creeps on its colour,
its text the label, followed by its creeps indented by 12 pixels. A click on the camp row selects all its creeps, the
first one the main object the Inspector shows; a double-click also moves the view to them. A search matches the camp
row by its label and each creep by its own text. `Ed_OutlinerRow` gives a camp row as layer `ED_LAYER_CAMP`
(`LAYER_COUNT`, no layer of records) and the camp's number; the `N items` count stays the records', while a search's
`M of N` counts the camp rows it shows in `M`.

Grouping the creeps is chunking: Echo Isles' list of units becomes a dozen groups a map maker scans instead of a
hundred rows (the game-design skill's `interface.md`, working memory and Hick's law).

## On the map

While the Units layer is shown, each camp's label sits 28 pixels over its creeps' centre, in its colour on a dark
backing, so it reads on snow and on grass (`Ed_DrawCamps`, an overlay of `ed_view.c` drawn after the markers).

## Built once a frame

`Ed_Camps()` builds the camps on demand and keeps them while the editor's clock, the history's counts, the units'
file and its count are those it was built from: the viewport and the Outliner read one answer a frame, and an edit or
an undo in the frame builds it again (each changes the history's counts). Building is a pass over the units and a
pairwise test of the creeps, a few thousand tests on a melee map.

## Code and tests

- `games/warcraft-3/editor/ed_camps.c`: the data, the camps, the label, the colour, the viewport label.
- `games/warcraft-3/editor/ed_drops.c`: a record's drops, their names and levels.
- `games/warcraft-3/editor/ed_outliner.c`: the camp row and its creeps.
- `games/warcraft-3/tests/test_editor_creep_camps.c`, in Reign of Chaos and The Frozen Throne: the fixture's
  `nXcr` level (3, TFT 4), distance (10, TFT 12 cells) and camp colours and thresholds, values no retail file has;
  one creep a weak camp, a second 100 away joining it as a middle one, a random item of level 5 and a Ring giving
  "drops level 5", the camp row over its creeps, a click selecting both, the Inspector's drops by name, three undos.
  `test_editor_outliner_rows.c` covers Reign of Chaos's own camp of nfod and nmrl in a Shift range.

```bash
tools/oww.py test commands 'editor.the_creep_camps*'
```
