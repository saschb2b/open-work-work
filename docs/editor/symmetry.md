# Symmetry and brush size keys

Part of the [map editor](../editor.md). The first part of
[issue #550](https://github.com/saschb2b/open-work-work/issues/550) (melee maps): a melee map is fair because it is
symmetric, and World Editor 1.29.2 only mirrors a pasted selection. The Symmetry tool copies the part of the map a
maker built, a half or a quarter, over the rest, mirrored or turned about the map's centre (or a vertex picked with
the eyedropper), as one edit. `[` and `]`
step the brush size, and `1` to `8` set it.

## What a map maker does

| Input | What it does |
|---|---|
| Advanced menu, the five rows after World Editor's items; or the Command Palette (`Ctrl+K`, "Symmetry") | Chooses a mode. A toast says to click the part of the map to copy; the half or quarter under the pointer is tinted in the palettes' chosen colour, the axes it is copied about drawn through the centre |
| Advanced menu's Pick Symmetry Centre, or the Command Palette's (`sym.centre`) | The eyedropper: the axes follow the vertex under the pointer, and a press on the map makes it the centre (a toast says where). A mode armed before stays armed for the press after. Escape or another tool puts it away |
| Advanced menu's Reset Symmetry Centre (`sym.centre_reset`; greyed while the centre is the map's) | The centre back at the map's middle |
| A left click on the map | Copies that part over the rest as **one edit**, and the tool is put away |
| Escape, or another brush, palette object, Paste or region | Puts the tool (and the eyedropper) away without an edit |
| `[`, `]` | The terrain brush one size smaller or larger, stopping at the shape's first and last `[BrushSizes]` row |
| `1` to `8` | World Editor's Set Brush Size 1 to 8: the chosen shape's first to eighth `[BrushSizes]` row; a key past the shape's last row does nothing |

| Mode (menu row) | Part copied | Copies |
|---|---|---|
| Mirror Terrain (left \| right) | the half left or right of the centre | one, mirrored across the vertical axis |
| Mirror Terrain (top \| bottom) | the half below or above | one, mirrored across the horizontal axis |
| Mirror Terrain (4 quarters) | the quarter | three: each axis's mirror and both |
| Rotate Terrain (180) | the half left or right | one, turned half way about the centre |
| Rotate Terrain (90, 4 quarters) | the quarter | three, turned a quarter, a half and three quarters; square maps only (greyed otherwise) |

- **What is copied.** Every `war3map.w3e` vertex of the part as its bytes are (height, ground tile and variation,
  cliff layer and type, water, ramp, blight and boundary flags), onto the copy's vertex. Every doodad, destructable,
  unit, item and start location of the part as a whole record (`W3_CopyRecord`), at the copied place, facing the
  mirrored or turned way, as high over the ground as the original, with a creation number of its own.
- **Facings kept.** A building, item or start location keeps its facing in every copy (`Ed_UnitFixedFacing`,
  `W3_FixedFacing`): World Editor places them at `Units\MiscData.txt`'s `BuildingAngle` and the game draws a
  building at it, so a mirrored gold mine faced 90 where every placed one faces 270. The kind is the Unit palette's
  (a custom object's base's); an id it lacks turns like a unit. Doodads and destructables turn.
- **Regions and cameras.** Each region whose centre, and each camera whose target, is in the part is copied whole
  (`W3_CopyRegion`, `W3_CopyCamera`: colour, weather, ambient sound, the camera's distance, angle and field of view):
  a region's corners mirrored or turned (a quarter turn swaps its width and height), a camera's target moved and its
  rotation mirrored or turned. A copy is named "<name> 2", or the first number no other region (camera) or copy has,
  since the script's `gg_rct_` and `gg_cam_` globals are made from the names; a region copy takes the next index.
- **What is removed.** Every doodad, unit, region and camera outside the part, but a region or camera the map's
  triggers name (`gg_rct_<name>`, `gg_cam_<name>` in a GUI parameter, a custom-text trigger or the custom script code,
  found as [Find References](trigger-references.md) finds them): removing it would leave the script naming a region
  the map no longer has. What stays is counted on the status bar ("Symmetry kept N regions and cameras outside the
  part: the triggers use them") and in the log. A removed one's name is free for a copy, so a symmetry made again
  names its copies as the last did.
- **The centre** is the middle of the vertex grid, the boundary included: on an odd side the middle column of vertices
  is the axis. A mirror keeps what stands on its axis and makes no copy of it; a turn keeps what stands on its centre.
- **A picked centre** (`ed_symcentre.c`) is the vertex nearest the press, so every mirror and turn still maps
  vertices onto vertices (a quarter turn about a point between vertices on one axis and on one on the other would
  not). It holds for the open map's terrain until Reset, another map (or tab) or a resize. About it a copy can run
  past the map's edge: the vertices, objects, regions and cameras that would land off the map are left out (a region
  cut at the edge), and what stands outside the part where no copy lands is kept, not removed (`Ed_SymCovered`: the
  part's point that a copy takes there, by the transposed transform, must be on the map). About the map's centre every
  point outside the part is covered, so nothing changes there.
- **Owners.** A copy of a player's unit belongs to the player whose start location the copy of the first player's
  start location lands nearest (that start location is removed, its player now starts on the copy). Where no start
  location is left to land on, the first player of `war3map.w3i`'s list, then of the 24, that has no start location;
  turning that player on in the Players page keeps the start location that stands ([start locations](start-locations.md)).
  Neutral units and players with no start location in the part keep their owner. A unit coloured as its owner takes
  the new owner's colour. A start location moved this way takes its `war3map.w3i` player's start along, as a placed
  one does.
- **Undo** takes the whole symmetry back in one step; the Edit menu names it `WESTRING_UNDO_TERRAIN_FLIP` ("Mirror
  Terrain") for the mirrors, `WESTRING_UNDO_TERRAIN_ROTATE` ("Rotate Terrain") for the turns. The copies are the
  selection afterwards, as a paste's are.

## World Editor

From its data (`UI\WorldEditStrings.txt` 1.29.2): the undo names `WESTRING_UNDO_TERRAIN_FLIP` and
`WESTRING_UNDO_TERRAIN_ROTATE`, which the menu rows start with; Edit's `WESTRING_MENU_PASTE_FLIPH`, `_FLIPV`,
`_ROTCW`, `_ROTCCW` (mirrored and turned pastes) and `WESTRING_MENU_FLIPH`, `_FLIPV`, `WESTRING_MENU_ROTATE180`,
`_ROTATE90CW`, `_ROTATE90CCW` (the selection mirrored or turned in place); `WESTRING_WECOMMAND_BRUSHSIZE1` to `8`
("Tools - Set Brush Size - 1" to "- 8"), whose keys are in its accelerator table, not in its data.

**Beyond retail, the editor's own** (the `game-design` skill's interface layer,
`references/interface/guidance-and-feedback.md`, *feedforward*: the tinted part shows what a click copies before it
commits; one click, one undo step). World Editor has no whole-map symmetry: a maker copies a selection and pastes it
mirrored, terrain and objects apart, and sets owners by hand. The menu rows' qualifiers ("left | right", "180") and
the toast are English, World Editor having no strings for them. `[` and `]` are Photoshop's and Unreal Editor's brush
keys, not World Editor's. Keeping a region or camera the triggers name, and saying so instead of asking first,
follows the same page's *error prevention* (the script is not broken behind the maker's back) and *undo beats
confirm* (one undo step takes the whole symmetry back, so no dialog stands before it). The eyedropper is
*feedforward* too: the axes follow the pointer before the press commits them. Its rows, entries and toasts are English
for the same reason as the qualifiers.

For one part of a map rather than the whole, copy it with its terrain under the Terrain palette and use the Edit
menu's Mirror Paste and Rotate Paste ([cut, copy and paste](clipboard.md#what-a-map-maker-does)).

## Brush size

The keys run Command Palette entries, "Brush Size -" and "Brush Size +" (`brush.smaller`, `brush.larger`, World
Editor's `WESTRING_BRUSHSIZE`), so they are found there and can be bound again. They act while the map has the
keyboard: not under a dialog, the Trigger Editor's or the Object Editor's window. The palette's chosen size button
and the brush circle on the map follow at once.

`1` to `8` run "brush.size1" to "brush.size8", named with World Editor's `WESTRING_WECOMMAND_BRUSHSIZE1` to `8`
("Tools - Set Brush Size - 1"; a string the data lacks shows as its key). Each sets the chosen shape's row of that
number, as a click on the palette's size button does; the Command Palette leaves out an entry past the shape's last row
(1.29.2's `UI\WorldEditData.txt` gives each shape five rows, sizes 1, 2, 3, 5 and 8, so `6` to `8` are left out on
retail data), and its key then does nothing. The digits are the editor's
choice: World Editor's accelerator table, which binds these commands, is not in its data.

## Scripts

`ed_symmetry <mirror_x | mirror_y | mirror_4 | point | rotate_4> [x y]`: with a world point, that mode applied with
the part holding the point as the one copied; the answer is `symmetry <mode> removed=N placed=N kept=N history=done/count`.
Without a point the tool is armed, as from the menu. `rotate_4` on a map that is not square is an error.
`ed_symmetry centre <x y | reset>` puts the centre at the vertex nearest world point x, y (a point off the map is an
error) or back at the map's; the answer is `symmetry centre X Y`, with " (the map's)" after a reset.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_symcentre.c`, `ed_symcentre.h` | The picked centre (its vertex and the terrain it was picked on), snapping, the eyedropper's press, the two menu rows and palette entries |
| `games/warcraft-3/editor/ed_sym.c`, `ed_sym.h` | The modes as transforms of (dx, dy) about the centre; the part a point picks (`Ed_SymIn`, kept apart from its copies, so no copy writes over the part or another copy); the vertices as one `CMD_TERRAIN` (`Ed_TerrainPush`), the removals and copies as one `CMD_GROUP`, both inside one named batch; owners by start location; the tint; the menu rows, the palette entries and `ed_symmetry` |
| `ed_brushsize.c`, `ed_brushsize.h` | `[`, `]` and `1` to `8` as Command Palette entries with keys; `Ed_LoadBrushSize` (called from `ed_we.c`) reads the Set Brush Size names |
| `ed_batch.c` | `Ed_BatchName`: a batch named with a World Editor string, so the Edit menu says "Mirror Terrain" rather than the first edit's name |
| `ed_ui.c`, `ed_view.c`, `ed_control.c` | Hook lines: the Advanced menu's rows and Escape; the press and the tint; the init |

- **Checks** (`make test-commands`; alone: `tools/oww.py test commands 'editor_symmetry.*'`).
  `editor_symmetry.mirror_and_rotate_the_map_as_one_edit_and_step_the_brush_size` (`test_editor_symmetry.c`), on the
  pathing maps of both editions with a start location and a footman of player 0 added in the lower left: Mirror
  left | right from the Command Palette and a click makes every vertex right of the centre its left mirror's, removes
  what stood right of it and copies what stood left of it with mirrored facings, player 0's copies player 1's (whose
  start location they land on), as one edit named with the edition's `WESTRING_UNDO_TERRAIN_FLIP`; one Undo restores
  vertices, records and `war3map.w3i` starts; `ed_symmetry rotate_4` turns the lower left quarter three times with
  facings, player 0's copies players 1, 2 and 4 (the fixture's `war3map.w3i` players), each with its start moved
  there (a start location's copies keep its facing); `[` and `]` stop at the first and last size.
  `editor_symfacing.symmetry_keeps_building_item_facings_and_turns_units` (`test_editor_symfacing.c`), in both
  editions (`BuildingAngle` 270 and 180): Mirror top | bottom and the half turn keep a building's and an item's
  facing in the copy and mirror or turn a unit's.
  `editor_symmarks.symmetry_copies_regions_and_cameras_and_keeps_those_the_script_names` (`test_editor_symmarks.c`),
  in both editions, with the map's own regions and cameras deleted and the custom script code naming `gg_rct_Used`:
  the half turn copies Base and its camera turned (the camera's rotation 30 made 210) as "Base 2" and "Cam 2" (the
  name of a removed region freed), keeps Used, removes the unused region and camera and says so on the status bar;
  one Undo restores them; the quarter turns name Base's copies 2 to 4, a quarter turn's as high as Base is wide.
  `editor_symcentre.symmetry_mirrors_about_a_picked_centre_and_leaves_out_what_lands_off_the_map` and
  `editor_symcentre.the_eyedropper_picks_the_centre_and_keeps_the_armed_mode` (`test_editor_symcentre.c`), in both
  editions, with a height pattern over the vertices and footmen of player 0: a centre off the map refused, one picked
  at -230, 40 snapped to vertex 2, 4; Mirror left | right from the left copies columns 0 to 2 onto 4 to 2, keeps 5 to
  8, replaces the footman where a copy lands and keeps the one past the copies' reach; from the right, columns 0 and
  1 take 4 and 3 and the copy that would land at -812 is left out; Reset goes back to the map's middle. A press with
  the eyedropper over Mirror left | right armed picks the vertex and leaves the mirror armed, Escape puts both away,
  and `ed_symmetry centre 300 -260` and `ed_symmetry centre reset` run from the command buffer.
  `editor_brushkeys.one_to_eight_set_the_brush_size_as_world_editor_names_them` (`test_editor_brushkeys.c`), in both
  editions (fixture shapes of four and three rows in Reign of Chaos, five and two in The Frozen Throne): a digit
  picks its row, the digit past the last row leaves the size, the entries carry the edition's Set Brush Size names
  and the eighth, which the fixture lacks, its key.
- On a copy of the retail (2)Echo Isles (2,491 doodads) in a scratch user folder, a mirror removed 1,352 objects and
  placed 1,235 copies; the whole scripted run (start the editor, four edits, the mirror, a screenshot) took 8 s.
