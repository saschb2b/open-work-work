# The placement ghost

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

With an object of the Doodad or Unit palette chosen, its model follows the pointer where a click would place it
([models](models.md)). This page is how that ghost says where the object cannot go, and what a click does there.

![A copy of Twisted Meadows with a Town Hall chosen in the Unit palette and held into the edge of a forest: the building's model is red, its ten by ten cells lie on the ground as a pale square, the cells the trees stand on are red, and a line at the pointer says Shift places it anyway](../images/editor-placement-ghost.jpg)

The picture is a hidden-window run on a copy of `(4)TwistedMeadows.w3x`: U, a click on the Town Hall's icon, the
pointer moved into the trees.

- **What refuses a placement.** The cells under the ghost are read from `war3map.wpm` as the edits keep it
  ([pathing](pathing.md)), with a wall added where a placed destructable's pathing texture has one: a tree is not in
  `war3map.wpm`, the game stamps it when the map loads.
    - A doodad or destructable with a pathing texture must not put a wall cell on a wall (a cliff, another object's
      wall). One without a texture, and a bridge (a walkable destructable, whose texture clears), goes anywhere.
    - A building or start location needs every cell of its pathing texture walkable and buildable.
    - A unit, hero or item needs the one cell it stands on open to its movement type, `UnitData.slk`'s `movetp`: a
      flyer where the air is open, a ship (`float`) on water, an amphibian (`amph`) on ground or water, any other
      on walkable ground.
- **What the maker sees.** The ghost's model is tinted red, and its footprint lies on the ground: every cell of its
  pathing texture pale, the cells in its way red. For a unit that is the one cell under it. Where the placement is
  fine nothing is drawn but the model and its outline, as before.
- **The line beside it.** A refused ghost has a line at the pointer that says it cannot be placed here and that
  Shift places it anyway: `OWWSTRING_PLACE_SHIFT` in the editor's own `UI\OpenWorkWorkEditStrings.txt`
  (`games/warcraft-3/share`), as World Editor's data has no text for it; it is English in every locale until a
  locale's archive overrides the file. While Shift is held the line and the model's red go, since the click will
  place; the footprint with the cells in the way stays. A missing key is logged and shown as the key.
- **What a click does.** A click on a refused place places nothing. With **Shift** held it places the object all the
  same, as World Editor does. A script's `ed_place x y` is not checked ([exact positions](exact-placement.md)).
- **Beyond World Editor 1.29.2.** World Editor refuses such placements and Shift overrides it; the footprint on the
  ground with the cells in the way marked is this editor's own. `[WorldEditColors]` names no colour for a refused
  ghost, so the reds are the editor's (the pathing view's wall red, stronger).
- **TODO.** Which cells World Editor 1.29.2 tests is its code, not its data, and is not measured. Placed units and
  buildings are not in `war3map.wpm`, so a building is not refused on another building or unit. Cells past the map's
  edge are not checked. A map whose pathing is kept as read (the log says why at open) has no check.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_ghost.c`, `ed_ghost.h` | `Ed_PlacingBlocked`: the check; `Ed_GhostTint`: the red model; `Ed_DrawGhost`: the footprint |
| `games/warcraft-3/editor/ed_view.c` | The click refused unless Shift is held; the footprint among the overlays |
| `games/warcraft-3/editor/ed_models.c` | The preview entity takes the tint |
| `games/warcraft-3/common/w3_pathing.c` | `W3_FootRect`, `W3_FootCell`: a turned pathing texture's cells, shared with the pathing rebuild |
| `games/warcraft-3/common/w3_units.c` | `movetp` read from `UnitData.slk`; `w3UnitSite_t.move`: the flags that refuse the movement type |

**Check.** `editor.the_placement_ghost_is_red_where_the_pathing_refuses_it` in `make test-commands`
(`tools/oww.py test commands 'editor.the_placement_ghost*'`, `test_editor_ghost.c`), on `Pathing.w3m` and
`Pathing.w3x`: a footman over a wall is red on one red cell, a click places nothing and a Shift-click places it; the
fixture's flyer is not refused there; a building is red on its 2 by 6 cells and is placed on open ground; the
wall's own doodad is refused on the wall with its 4 by 4 cells shown, a doodad without a pathing texture and a
bridge are not; a footman on a placed destructable is refused though `war3map.wpm` has no cell of it.
