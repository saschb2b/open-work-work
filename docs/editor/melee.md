# Melee maps

Part of the [map editor](../editor.md).

`war3map.w3i`'s melee flag (`melee_map`, `0x4`) says whether a map is a melee map. The game reads it: a map with the
flag whose game data set is Default plays with the Melee data, and the lobby gives its players the default teams
row by row instead of by the map's forces ([Map Properties](map-properties.md), `G_MapGameDataSet`,
`GameSetup_DefaultTeamForSlot`). World Editor 1.29.2 never shows the flag as an option. It judges the map while it
is edited and keeps the flag by itself; the editor does the same.

## World Editor's rule

`UI\WorldEditStrings.txt` lists the reasons a map is no melee map under "Melee condition failures", shows the
verdict on the status bar (`WESTRING_STAT_MELEE` with `WESTRING_YES` or `WESTRING_NO`) and warns when an edit ends
it (`WESTRING_WARNING_NOLONGERMELEE`, "This map will no longer be treated as a melee map. Reason:"). A map is a melee
map while none of the reasons holds (`W3_NotMelee`, `games/warcraft-3/common/w3_melee.c`):

| `WESTRING_NOTMELEE_` | What the rule reads |
|---|---|
| `CUSTOMTRIGGERS` | `war3map.wtg` is not the default triggers (below); a map without `war3map.wtg` has a `war3map.j` that holds a script |
| `PLAYERUNITS` | `war3mapUnits.doo` places something a player owns (an owner below the neutrals, `W3_NeutralSlot`) that is no start location |
| `INVALIDSTARTLOCS` | **TODO:** never set. Where World Editor allows a start location is its code's, and no map of the install has an invalid one |
| `CUSTOMFORCES` | flag `0x40`, Use Custom Forces |
| `CUSTOMTECHTREE` | flag `0x80` or `0x100`, Custom Techtree or Custom Abilities |
| `CUSTOMUPGRADES` | flag `0x200`, Custom Upgrades |
| `HIDDENMINIMAP` | flag `0x1`, Hide Minimap in Preview Screens |
| `NODARKMASK` | flag `0x10` off, Masked Areas are Partially Visible |
| `FIXEDSTARTLOCS` | a player of `war3map.w3i` has a fixed start location (player flag `0x1`) |
| `CUSTOMUNITS`, `CUSTOMITEMS`, `CUSTOMDESTRUCTABLES`, `CUSTOMDOODADS`, `CUSTOMABILITIES`, `CUSTOMBUFFDATA`, `CUSTOMUPGRADEDATA` | `war3map.w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q` holds an object, changed or custom |
| `CUSTOMMISCDATA`, `CUSTOMSKINDATA` | the map has a `war3mapMisc.txt` (gameplay constants), a `war3mapSkin.txt` (game interface) |
| `GAMEDATASET` | `war3map.w3i` (format 25 on) names a game data set other than Default (0, or -1) |

**The default triggers** are the ones World Editor gives a new map: `UI\TriggerData.txt`'s
`[DefaultTriggerCategories]` and `[DefaultTriggers]`, in 1.29.2 one category and one trigger, Melee Initialization,
with the event `MapInitializationEvent` and eight actions (`MeleeStartingVisibility` ... `MeleeInitVictoryDefeat`).
`W3_IsDefaultWtg` walks a `war3map.wtg` of version 4 (Reign of Chaos) or 7 (The Frozen Throne) and accepts exactly
those: each category and trigger in order, enabled, no variables, each function by name and kind, nothing after.
The names and comments are free, since World Editor writes them in its own language
(`WESTRING_MELEEINITIALIZATION`).

## Measured on the install

`maptool -melee` prints the reasons and compares the verdict with the map's flag; `tools/oww.py melee` runs it over
every map of the data folder, the loose ones under `Maps\` and the ones inside the archives:

```bash
tools/oww.py melee                         # every map; prints the ones the rule does not predict
build/bin/maptool -melee "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -v
```

On the owner's 1.29.2 install (227 loose maps, 40 of them downloaded custom maps, and 150 in the archives): **377
maps, 175 with the melee flag, 0 the rule does not predict.**

- The 175 melee maps hold none of the reasons. Their `war3map.wtg` is one of two files, byte for byte: 403 bytes in
  the 43 of Reign of Chaos, 447 in the 132 of The Frozen Throne, which is what `[DefaultTriggers]` describes. None
  has an object file, gameplay constants or a game interface file; all have flag `0x10` and none of `0x1`, `0x40`,
  `0x80`, `0x100`, `0x200`.
- The 202 others each hold several reasons, and all of them hold custom triggers (forces 199, fixed start locations
  194, unit data 193, players' units 174, ... a game data set 5). So the install proves that no reason is wrong (no
  melee map holds one) and that custom triggers end a melee map, but not each other reason on its own: no map of
  the install holds one of them alone. Those stand on World Editor's own list.
- 12 melee maps have a `war3mapExtra.txt` and 36 a custom text header in `war3map.wct`: neither is a reason.

## In the editor

- **The flag follows every edit, as part of it.** After an edit joins the history (`Ed_Push`) and after each change
  of a run of typing in the script window, `Ed_MeleeSync` (`ed_melee.c`) asks the rule about the document and sets
  the flag to match; the edit remembers that it changed it (`edCmd_t`'s `melee`), and its Undo and Redo change it
  back. A save writes the flag the document holds. So New Map, then Scenario > Force Properties > Use Custom Forces,
  saves a map without the flag; taking the forces away again, or Undo, makes it a melee map again.
- **A map nothing was done to keeps the flag it came with**, so a map opened and saved is still identical, also one
  whose flag the rule does not predict. Such a map's first edit, whatever it is, brings the flag to the rule's
  verdict, and undoing that edit brings back the bytes it came with.
- **The status bar** shows `WESTRING_STAT_MELEE` with Yes or No after the doodad and unit counts. An edit that ends
  the melee map puts `WESTRING_WARNING_NOLONGERMELEE` and the first reason on the status bar (after what the edit
  itself said there) and every reason in the log; `ed_state`'s `status` has it for a script.
- **A new map** holds the default triggers in `war3map.wtg` ([New Map](new-map.md), written by `w3_triggers.c` from
  the same reading of `UI\TriggerData.txt`, `W3_LoadDefaultTriggers`), and the script its first save writes is theirs
  ([the generated script](map-script.md)): it stays a melee map. A map without `war3map.wtg` is judged by its
  script: once one is typed or pasted into the script window ([script](script.md)), it has triggers of its own and
  is no melee map; an empty script is none.

**TODO**

- World Editor shows the warning in a message box listing every reason; the editor shows it in a toast with Undo
  that no script has to answer, and lists every reason behind its What changes?
  ([when an edit ends the melee map](melee-toast.md)).
- `INVALIDSTARTLOCS` is never set (above).
- A map with `war3map.wtg` is judged by it alone, so a script pasted over a new map's generated one does not end
  the melee map until the GUI Trigger Editor (M6) keeps the two together; a map without one is judged by whether it
  has a script. A default trigger function with parameters would need
  `TriggerData.txt`'s parameter lists (M6); 1.29.2's nine have none.
- Whether World Editor writes the flag on save from the same verdict it shows is not observable in the files; the
  install's maps agree with it.
- `WESTRING_WARNING_EXPANSIONMAP` ("This map now requires the expansion. Reason:") is the same mechanism for flag
  `0x4000`; not built.

| File | What it does |
|---|---|
| `games/warcraft-3/common/w3_melee.c`, `w3_melee.h` | The rule (`W3_NotMelee`), the reasons' string keys, the default triggers from `UI\TriggerData.txt` (`W3_LoadDefaultTriggers`) and the `war3map.wtg` walk (`W3_IsDefaultWtg`); shared with `maptool` |
| `games/warcraft-3/editor/ed_melee.c`, `ed_melee.h` | The texts, `Ed_MeleeSync` after an edit, `Ed_MeleeToggle` for its Undo and Redo, the status bar's word |
| `tools/maptool_melee.inc`, `tools/oww.py` (`melee`) | `maptool -melee` and the run over every map |

- **Checks.** In `make test-commands` (`test_editor_melee.c`), in both editions:
  `editor.melee_flag_goes_with_custom_forces_by_script` drives File > New Map, a save, Scenario > Force Properties >
  Use Custom Forces, OK, Ctrl+Z, Ctrl+Y and Save As through command files alone
  ([scripted control](scripted-control.md)): the first save keeps the flag, the edit takes it with the warning on
  the status bar and in `ed_state`, Undo and Redo carry it, and the saved `war3map.w3i` has custom forces, no melee
  flag and the default game data set. `editor.melee_flag_changes_with_an_edit_and_its_undo` opens the pathing map,
  whose flag the rule does not predict: saved untouched it is identical, its first edit takes the flag, Undo and a
  save give the map's bytes back. `editor.melee_rule_reads_each_reason_off_the_map` sets each reason on a new map
  (flags, the data set, a fixed start, a player's and a neutral's unit, a default and a changed `war3map.wtg`,
  constants, an interface file, a typed script). `editor.melee_default_triggers_follow_the_edition` reads each
  edition's fixture `TriggerData.txt` (not retail's eight actions; two categories and two triggers in The Frozen
  Throne; a trigger with a condition from a text of the test's own) and checks `war3map.wtg` files of both versions against them. `make test-assets` runs `maptool -melee` on
  the maps `maptool -newmap` makes. The game's side is `wc3_slk.map_game_data_set_matches_w3i_and_melee_fallback`
  (`make test-wc3-engine`): without the flag the default data set is Custom.
