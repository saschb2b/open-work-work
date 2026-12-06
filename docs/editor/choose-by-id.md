# Choosing by id and placing with a facing

Part of the [map editor](../editor.md), beside [scripted control](scripted-control.md) and
[exact positions](exact-placement.md).

Two things a script that builds a map could not say: which object of a palette it means, and which way a placement
faces. Both are script commands; World Editor 1.29.2 has neither, and no window shows them.

## What a script had before

- **The Unit palette is icons, the Doodad palette a list of names in the install's language.** A script chose an
  object by the pixel of its icon or row, read off a screenshot, after clicking the owner, race and Melee or Campaign
  menus the same way, and asked `ed_state` after every click whether `object=` and `owner=` were the ones meant. The
  KGS TD build checked 163 such clicks in the file that places its units.
- **A new unit or hero faces a random way**, as World Editor's does (0 to 2 pi, [units and items](units-and-items.md)),
  and a doodad its row's `fixedRot` or a random way. To turn ten heroes the same way a script went through Unit
  Properties ten times.

## Choose by id

`ed_choose id [owner]` chooses the object with that four-letter id (`hfoo`, `H00B`, `LTlt`, a custom unit's or item's own id), and leaves
the palettes as the clicks would have:

```text
ed_choose Hpal 27            // editor: ed_choose Hpal: the Unit palette's, owner 27
ed_place -640 2816 270       // editor: ed_place -640 2816 270: at -640 2816 facing 270
ed_choose h001               // the map's custom unit, for the owner already chosen
ed_choose LTlt               // editor: ed_choose LTlt: the Doodad palette's
ed_state                     // ... palette=doodads ... object=LTlt ...
```

- **The Unit palette is asked first.** For a unit, building, hero, item or the start location the map's palette lists,
  the command shows the Unit palette (the Layer menu's Units, which puts a terrain brush and the Doodad palette's
  object down), sets the owner menu, the race menu to the object's race, the melee menu to Melee or Campaign by
  `UnitUI.slk`'s `campaign`, and chooses the object. For an item the level and class menus go back to Any Level and
  Any Class only where their choice hides the item. The start location is listed under every player race, so the race
  menu stays unless it shows a neutral race or the items; then it goes to the first race.
- **`owner` is a player number**, as `ed_state`'s `owner=` writes it: the map's `war3map.w3i` players, then Neutral
  Hostile and Neutral Passive (12 and 15, or 24 and 27 in a map of 24 players: `W3_NeutralSlot`). Left out, the chosen
  owner stays.
- **Without an owner the Doodad palette is asked next**: the Layer menu's Doodads, the category menu on the object's
  category, the object. Unit and doodad ids come from different tables; were one id in both, the unit is chosen.
- **A custom unit or item** of the map's object data is chosen by its own id and listed as its base is. **TODO:** the
  Doodad palette lists no custom doodads or destructables (`war3map.w3d`, `w3b`) yet, so `ed_choose` finds none.
- **Errors**, each one `editor: error:` line, with nothing chosen and the palettes as they were: an id that is not
  four characters, an owner that is not a number or not a player of the map, an id no palette of the open map lists
  (unknown; `hiddenInEditor`; The Frozen Throne's in a Reign of Chaos map; a doodad of another tileset; a doodad
  given an owner), the start location for a neutral, no map open, a dialog up.

Like every input command it holds the rest of the script for a frame, so an `ed_state` or `screenshot` on the next
line sees the palette with the choice.

## Place with a facing

`ed_place x y facing`: a third number on `ed_place` ([exact positions](exact-placement.md)) is the placement's facing in degrees. The
placement takes it in the same edit, so one Ctrl+Z takes the placement back and Ctrl+Y brings it back facing that way.

- **Stored as the properties dialogs store a rotation**: `war3mapUnits.doo` and `war3map.doo` keep an angle in
  radians from 0 up to 2 pi, so the degrees are taken into 0 to 360 first (-90 is 270) and then turned into the
  nearest float (`W3_Radians`, the one conversion the Unit Properties and Doodad Properties dialogs, `maptool -units
  -set` and `ed_place` share). 270 is saved as the float of 1.5 pi, bit for bit what typing 270 into Unit Properties
  saves; the generated script's `CreateUnit` then writes `270.000`.
- **It replaces World Editor's own facing**: a unit's or hero's random one, a building's or item's `BuildingAngle`, a
  doodad's `fixedRot`. The other defaults stay a click's (a doodad's variation and scale are drawn as before).
- **A building's grid follows its facing.** A pathing texture is turned with the object, so a building asked for at
  0 degrees goes on the grid of its texture as turned ([units and items](units-and-items.md)); the log line says
  where it stands.
- **A start location takes no facing** (an error line, nothing placed): a player has one, and placing a second moves
  the first, which is not a new placement.
- `maptool -units` and `-doodads` count a building or a `fixedRot` doodad turned this way under their `facing` rule,
  as they count one turned in its properties dialog.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_choose.c`, `ed_choose.h` | `Ed_Choose_f`: the command's arguments, the owner menu's entry of a player number, the error lines |
| `games/warcraft-3/editor/ed_unit.c` | `Ed_UnitChoose`: the menus and the object, by the same rule the palette draws its list with (`Ed_UnitShown`); `Ed_UnitPlaceTurned` |
| `games/warcraft-3/editor/ed_doodad.c` | `Ed_DoodadChoose`: the category (`Ed_InCategory`) and the object; `Ed_PlaceTurned` |
| `games/warcraft-3/editor/ed_control.c` | `Ed_Place_f`'s third number; the command table's row |
| `games/warcraft-3/common/w3_units.c`, `w3_placing.c` | `turn` of `w3UnitSite_t` and `w3Site_t`: a new placement's facing from its placer, before it is put on the grid; `W3_Radians` |

**Check.** `editor.a_script_chooses_palette_objects_by_id_and_places_them_with_a_facing`
(`games/warcraft-3/tests/test_editor_choose.c`; `tools/oww.py test commands 'editor.a_script_chooses*'`), by command
files on `Pathing.w3m` and `Pathing.w3x`. Nine commands that choose nothing (no id, three letters, an unknown id, an
owner the map lacks, an owner that is no number, the start location for Neutral Hostile, a doodad with an owner, a
doodad of another tileset, a unit hidden in the editor) and a facing that is no number leave the terrain palette and
the history as they were; The Frozen Throne's unit is chosen in its map and refused in the Reign of Chaos one. Then a
unit (the palette shown, its icon drawn, the brush put down), a hero for player 4, a campaign unit (the melee menu on
Campaign, the owner kept), a creep for Neutral Hostile, the map's custom unit `h001` and a building are chosen by id
and placed with facings 270, -90.5, none, 90 and 0: each stands at exactly its point (the building on the grid of its
texture turned to 0) and faces exactly `W3_Radians` of its degrees, the one without a facing somewhere from 0 to 2
pi. An item hidden by the class menu sets that menu back, one the level menu shows leaves it; the start location is
chosen for player 2 and refuses a facing. Two doodads of different categories are chosen and placed with 123.5 and 45
degrees, the second over its `fixedRot`; a doodad of another tileset then leaves the choice. Ctrl+Z seven times
leaves the map unchanged, Ctrl+Y seven times and Save As write it: the saved `war3mapUnits.doo` and `war3map.doo`,
read by the game's readers, hold every position and facing bit for bit (270 as the float of 1.5 pi, -90.5 as that
of 269.5 degrees).
