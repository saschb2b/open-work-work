# A doodad's height

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

`war3map.doo` and `war3mapUnits.doo` keep a z with every placement. A new one stands on the ground, a floating
doodad on the water ([placement](placement.md)); the makers of the 1.29.2 maps raised 29,390 doodads off it, which
their records mark with the z flag (`4`). This page is how a placement's z follows a move and how a maker changes it.

![A copy of Twisted Meadows: an ogre dragged from the high ground by the gold mine stands on the low path at the foot of the cliff, and the boat beside it hangs a cliff layer's three quarters over its selection circle, raised with Ctrl+Page Up](../images/editor-doodad-height.jpg)

The picture is a hidden-window run on a copy of `(4)TwistedMeadows.w3x`: `ed_stroke` drags an ogre from the gold
mine (z 382) down to the path, then a click on the boat and Ctrl+Page Up twelve times (96 units).

- **A move puts the object on the ground.** A drag, a nudge or a start location placed again
  (`Ed_Move`) gives the record the z a new placement would have at its new place: the ground between the cell's four
  vertices, and for a doodad whose `floats` is 1 over water the water surface (`W3_SiteZ`). While it is dragged it is
  drawn there already. Undo and Redo take the z along (`edCmd_t.z`). Before, a moved record kept the z of where it
  stood: dragged downhill it hung in the air, dragged uphill it sank into the ground, and the saved map broke
  `maptool -doodads`' and `-units`' z rule.
- **Ctrl+Page Up and Ctrl+Page Down** raise and lower the selected doodad or destructable by 8 world units and set
  its z flag (`W3_PLACE_FIXED_Z`), as one edit (`WESTRING_UNDO_MODIFY_DOODAD`). A held key repeats; its repeats
  join the edit the press made, so holding the key is one Undo. They leave a unit as it is: the game stands a unit
  on the ground whatever its record says.
- **A raised doodad keeps its height when it moves.** A doodad with the z flag stays as far over the ground (or the
  water it floats on) at its new place as it was at its old one. World Editor 1.29.2 puts a moved doodad back on the
  ground; 1.31 keeps the height. Keeping it is this editor's choice, beyond 1.29.2. A doodad without the flag that is
  off the ground (993 in the 1.29.2 maps, the ground changed under them) goes onto it.
- **TODO.** The step is `World Editor.exe`'s code, not its data; to learn it, raise a doodad once in World Editor
  1.29.2, save, and compare its z in the two `war3map.doo`. Lowering takes the flag no further: a doodad lowered back
  to the ground keeps the flag (World Editor's own behaviour is not compared). The Doodad Properties dialog has no z
  field in 1.29.2's `[DoodadPropsDialog]`; 1.31 added one.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_height.c`, `ed_height.h` | `Ed_MovedZ`: a moved record's z; `Ed_HeightShortcut`: the keys, a held key's repeats joining one edit |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Move` works the z out and keeps both in the edit; `Ed_Apply` puts it back |
| `games/warcraft-3/editor/ed_select.c` | Every object of a dragged selection on the ground under it while it moves (`Ed_SelDragTo`); the drag's one edit carries each record's z before and after (`Ed_SelMoved`), which a group's move commands must set themselves since only `Ed_Move` works it out |
| `games/warcraft-3/common/w3_placing.c` | `W3_SiteZ`: where a new object stands, shared by `W3_NewPlacement`, the z rule and the editor's moves |

**Check.** `editor.a_doodad_keeps_its_height_and_ctrl_page_keys_change_it` in `make test-commands`
(`tools/oww.py test commands 'editor.a_doodad_keeps*'`, `test_editor_height.c`), on `Pathing.w3m` and `Pathing.w3x`:
a doodad moved up the slope beside the raised vertex stands at 72, Undo and Redo with it; Ctrl+Page Up raises it 8
and sets the flag, a second press is a second edit and three repeats join it, Ctrl+Page Down lowers it, Undo takes
the lowering and then the whole held key back; moved to the flat it keeps its 32 over the ground, moved onto the
water its 32 over the surface (60 in Reign of Chaos's fixture, 28 in The Frozen Throne's); a dragged destructable is
on the ground under it while the button is down; the keys leave a unit and an empty selection alone, a moved unit
stands on the ground; the saved map's `war3map.doo`, read back by the game's codec, holds the z and the flag.
`test_editor_height_set.c` drags a raised doodad and a crate as one selection: both follow the ground while they
move, the raised one its step over it, and the drag's one Undo puts every z back.
