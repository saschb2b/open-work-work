# Custom Keyboard Shortcuts (CustomKeys.txt)

A player's own hotkeys, command-card positions and tooltips, read from a `CustomKeys.txt` in retail's format when the
Gameplay option **Custom Keyboard Shortcuts** (`cl_custom_keys`) is on. Code: `games/warcraft-3/game/g_custom_keys.c`;
tests: `games/warcraft-3/game/tests/t_custom_keys.c` (`tools/oww.py test wc3-engine 'wc3_custom_keys.*'`).

The test's storage stub maps the game's normal `CustomKeyBindings/CustomKeys.txt` lookup to
`Test_TempPath("t_custom_keys.txt")`. Setup, read and teardown use the same process-private path, so parallel
Reign of Chaos and Frozen Throne shards cannot delete each other's fixture.

## The file

Retail's own description is `CustomKeyInfo.txt` in the Warcraft III folder, with a full grid of every section in
`CustomKeysSample.txt`. Sections are rawcodes (`[hpea]`, `[Amil]`, `[Rhme]`) or the `Cmd*` commands of
`Units\CommandFunc.txt` (`[CmdMove]`, `[CmdStop]`, `[CmdCancel]`); keys are case-insensitive.

| Key | Checked as | Read by |
|---|---|---|
| `Hotkey`, `Unhotkey`, `Researchhotkey` | One character, or a comma list of one per level (`Hotkey=X,Y,Z`). `512` is retail's code for Esc: kept as no letter, since every Cancel button already answers Esc. Any other key code is logged and dropped: a command button carries one character. | `G_BuildCommandButtonState` (`hud_unit.c`) |
| `Buttonpos`, `Unbuttonpos`, `Researchbuttonpos` | `x,y`, x 0 to 3 from the left, y 0 to 2 from the top | same |
| `Tip`, `Untip`, `Researchtip` | any text, colour codes included | same |
| `Revivetip`, `Awakentip` | any text | `G_BuildHeroReturnButton` (Altar and Tavern) |

A section the data does not know (`G_ProfileKnows`: a profile-file section, or a unit, ability or upgrade rawcode,
the map's custom ones included) and a key outside this table are logged on stderr (`CustomKeys.txt: [zzzz] ...`)
and dropped. The last of two assignments of a key wins, as in the data's own files.

## Where it is read

At each map load (`G_LoadMap`, after the map's object data is installed), when `cl_custom_keys` is 1:

1. `<home>/CustomKeyBindings/CustomKeys.txt`, the place of 1.29.2's
   `Documents\Warcraft III\CustomKeyBindings\CustomKeys.txt`;
2. else `CustomKeys.txt` beside the Warcraft III data (a loose file of the data folder), where releases before 1.28
   read it.

Turning the option off takes effect at the next map, as does an edit of the file.

## Precedence

Measured in 1.29.2 (below): a key the map's object data edits keeps the map's value; every other key the file sets
replaces the data's. `FindConfigValue` (`g_metadata.c`) asks, in order, the map's edit of the field, the file
(`G_CustomKeyText`), the profile files, a custom item's base. Unit buttons (train, build, sell) read the unit's
profile row, which already holds the map's edits, so `G_CustomKeyUnitText` checks the map's `uhot`, `ubpx`, `ubpy`,
`utip`, `utpr` and `uawt` of the unit (or of a custom unit's base) one field at a time: a map's `ubpx` with the
file's `Buttonpos=3,2` puts the button at the map's x and the file's y.

A map's composed texts (an ability's or upgrade's `Buttonpos` built from its `abpx`/`abpy` edit and the base's
other coordinate, per-level lists) are cached for every player, so they are composed from the data without the file
(`G_DataConfigValue`). TODO: whether 1.29.2 takes that other coordinate from the file is unmeasured; the unit case
above is.

## Whose card it changes

The file is this machine's. It answers only while the HUD is written for a player whose client plays on this machine
(`gi.ClientIsLocal`, the loopback connection; `ui_current_client` names the player). A LAN guest's card keeps the
data's keys: retail reads each player's own file on their own machine, and a guest's file does not reach the host
yet ([#724](https://github.com/saschb2b/open-work-work/issues/724)).

## Measured in 1.29.2

`Warcraft III.exe` 1.29.2 under Wine with a private prefix and Xvfb, as in
[pathing-footprint](pathing-footprint.md#measured-in-1292); the registry's `Gameplay\customkeys` set to 1; Booty Bay
with `maptool -obj hpea.ubpx=1 -obj hpea.uhot=X`; the file in the prefix's
`Documents\Warcraft III\CustomKeyBindings\CustomKeys.txt`.

| File | Result on the card |
|---|---|
| `[hpea] Buttonpos=3,2 Hotkey=Z Tip=Train CK Peasant (Z)` | Train Peasant at 1,2 (map's x, file's y), tooltip `Train CK Peasant (Z)`; X trains, Z does not |
| `[Amil] Hotkey=K` | K calls the Peasant to arms |
| `[Amil] Buttonpos=2,1` | Call to Arms at 2,1 |
| `[CmdStop] Buttonpos=3,2` | Stop at 3,2 |
| `[CmdRally] Buttonpos=1,2` | no change on the Town Hall: its Rally button is the `ARal` ability's (`Buttonpos=3,1` in `CommonAbilityFunc.txt`) |
| `[Ahar] Buttonpos=0,2` (Build's cell) with Stop moved away | Gather at 1,2 and Call to Arms (1,2 in the data) at 2,2, leaving 1,0 free: a colliding button takes the next free cell to its right, not the card's first free cell ([#723](https://github.com/saschb2b/open-work-work/issues/723)) |

The in-game Options' Gameplay page shows the option as a read-only `Custom Keyboard Shortcuts: Off/On` row.
