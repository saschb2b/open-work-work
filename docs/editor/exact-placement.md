# Exact positions

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

Where a placement lands, what World Editor 1.29.2 offers to put one on an exact position, and the script command
that does it here.

## What World Editor 1.29.2 has

Read from its own data (`UI\WorldEditData.txt`, `UI\WorldEditLayout.txt` of `War3x.mpq`, `UI\WorldEditStrings.txt`)
and from the `war3mapUnits.doo` of the install's maps.

- **A unit, a hero and an item go under the pointer, on no grid.** Of 26,193 placements other than start locations
  in 163 of the install's maps, 21,693 stand on no grid at all (`-231.40745 -1035.1248`), 4,483 on the 32-unit
  pathing grid (the buildings, whose pathing texture puts them there) and 17 have one whole coordinate. All 1,042
  start locations are on the 32-unit grid. So there is no snapping for units to rebuild: the grid rule of
  [units and items](units-and-items.md) (buildings and start locations by their pathing texture, doodads the same)
  is all World Editor applies, and a click here places the same way.
- **No dialog holds a position.** `[UnitPropertiesDialog]` lays out the name, owner, rotation, hit points, mana,
  level, hero attributes, acquisition range, resources, waygate, colour, abilities, dropped items, inventory and the
  random unit; `[DoodadPropsDialog]` the variation, rotation, scale, hit points and dropped items. Neither has an X
  or a Y. The only `Snap` key of the layout is `[CameraPropsDialog]`'s `SnapCheck`.
- **The grid is a view.** `WESTRING_MENU_GRID` (View > Grid) with `WESTRING_MENU_GRID_NONE`, `_LARGE`, `_MEDIUM`
  and `_SMALL`, coloured by the preferences' `WESTRING_LARGEGRIDCOLOR`, `_MEDIUMGRIDCOLOR` and `_SMALLGRIDCOLOR`;
  the command names call the three chunks, cells and pathing (`WESTRING_WECOMMAND_TOGGLE_SHOWGRID_CHUNKS`, `_CELLS`,
  `_PATHING`). `WorldEditData.txt` has no key for a grid's size or for snapping to it, and the maps show none.
  **TODO:** not built; the sizes are not in the data (a pathing cell is 32 units, a terrain cell 128).
- **Nudge Selection.** Edit > `WESTRING_MENU_NUDGE`: `WESTRING_MENU_NUDGE_MOVE_L`, `_R`, `_U`, `_D` and the four
  diagonals, `_ROTATE_L` and `_R`, `_SCALE_U` and `_D` with `XY` and `Z` forms. **TODO:** not built. Its step and
  its keys are in `World Editor.exe` (its accelerator table), not in its data; the strings only name the number pad
  (`WESTRING_HOTKEY_NUMPAD_0` on). To learn the step: place a unit in World Editor 1.29.2, nudge it once, save, and
  compare its position in the two `war3mapUnits.doo`.

So World Editor 1.29.2 has no way to type a position or to reach a chosen non-grid point: a maker zooms in and
drags. Fields for X and Y in the properties dialogs would be an addition to World Editor and stay out (owner, 2026-12-06:
the editor is World Editor 1.29.2 from its own data).

## A script places exactly: `ed_place`

The pointer stands on whole pixels and a pixel covers a fraction of a world unit even zoomed in, so `ed_point x y`
and `ed_click` place near the point, not on it: the KGS TD build put its heroes at y 2816.1 for 2816 with the camera at distance 600.
`ed_place x y` ([scripted control](scripted-control.md)) places the object chosen in the Doodad or Unit palette at
exactly the numbers given, as one edit like a click's (undo, redo, the creation number, a start location moving its
player's own and the `war3map.w3i` start). The point need not be in view.

The object is chosen by a click on its icon or, without a pixel, by `ed_choose id [owner]`; a third number,
`ed_place x y facing`, gives the placement its facing in degrees ([choosing by id and placing with a
facing](choose-by-id.md)).

```text
ed_key u                     // Layer > Units
ed_click 2390 300            // the hero's icon in the palette
ed_place -640 2816           // editor: ed_place -640 2816: at -640 2816
ed_place -512 2816
```

- The numbers are read as C floats (`strtof`) and stored as they are; `war3mapUnits.doo` holds floats, so what was
  typed is what is saved. z is the ground at the point, as for a click.
- World Editor's grid rule still holds: a building, a start location or a doodad with a pathing texture goes on its
  grid (`W3_PutOnGrid`), so `maptool -units` keeps its `grid` rule for a scripted map. The log line says where the
  object stands: `editor: ed_place -250 -300: at -224 -288`.
- Errors, each logged with `editor: error:` and nothing placed: no object chosen or a dialog up, a point off the
  map, arguments that are not two numbers, a start location for a neutral owner.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_control.c` | `Ed_Place_f`: the command, over `Ed_PlaceAt` (`ed_doodad.c`) and `Ed_UnitPlaceAt` (`ed_unit.c`), the same calls a click on the map makes (`ed_view.c`) |
| `games/warcraft-3/tests/test_editor_place.c` | The check below |

**Check.** `editor.a_click_places_under_the_pointer_and_ed_place_at_exact_coordinates` in `make test-commands`
(`tools/oww.py test commands 'editor.a_click_places*'`), by command files on `Pathing.w3m` and `Pathing.w3x`:
`ed_place` with nothing chosen, off the map and without two numbers places nothing; a unit chosen by its icon and
clicked over a world point stands on the ground the editor picks under that pixel, on no grid; `ed_place` puts a
unit at exactly `100.5 -37.25`, a building asked for at `-250 -300` on its grid at `-224 -288`, an item and a doodad
without a pathing texture at exactly theirs; Ctrl+Z five times leaves the map unchanged, Ctrl+Y five times brings
every position back; the saved map's `war3mapUnits.doo` and `war3map.doo`, read by the game's readers, hold them.
