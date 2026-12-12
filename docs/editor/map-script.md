# The generated script

Part of the [map editor](../editor.md), milestone M6 (begun).

World Editor 1.29.2 writes `war3map.j` on every save: most of it from the map's own files, the Triggers section from
`war3map.wtg` and `war3map.wct`. The editor does the same for the parts that come from the map's files, so a unit, a
region or a camera placed in the editor is what the game creates, and a map made by File > New Map gets a script at
all. [The Trigger Editor](triggers.md) shows and edits the triggers; a map whose GUI triggers the generator has no
form for yet keeps its Triggers section as it is.

- **A map with a script** has its generated parts rewritten at every save and on OK of Map Properties and the
  Scenario dialog (`W3_JassRewrite`). Every other byte stays as it was, the file's line ends included.
- **A map without a script** (New Map's, or one whose `war3map.j` is still empty) gets the whole script at a save
  (`W3_JassWhole`), when the editor reads its triggers.
- **A script in another form** (written by hand, optimised, or pasted) is left alone, whole: one part in another
  form keeps every part as it is.

## The parts

Each part is a function of the map's files, written in World Editor's text: four-space indents, `Player(N)`, reals
with one decimal, facings and fog with three, `call F(  )` with two spaces for no argument.

| Part | From | What it holds |
|---|---|---|
| The globals | `war3map.w3r`, `.w3c`, `.w3s`, `.w3i`, the script | between `// Generated` and `endglobals`: `gg_rct_`, `gg_cam_`, `gg_snd_` (a `string` for music), then the `gg_trg_`, `gg_unit_` and `gg_dest_` lines the script holds (what its triggers name), the type in a column of 23 and the name in one of 26; `integer array gg_rg_NNN` per random unit table |
| Random Groups | `war3map.w3i` | `InitRandomGroups`: one row of each unit table drawn into its `gg_rg_` array |
| Map Item Tables | `war3map.w3i` | `ItemTableNNNNNN_DropItems` per item table |
| Unit Item Tables | `war3mapUnits.doo` | `UnitNNNNNN_DropItems` per unit with item sets of its own, numbered by its place in the file; a set with no item in it is none |
| Sounds | `war3map.w3s`, the sound files | `InitSounds`: `CreateSound`, `SetSoundParamsFromLabel` when a `UI\SoundInfo` table lists the file, `SetSoundDuration` from the file itself, then each parameter the map sets (all of channel, volume and pitch for a sound without a label); music is its path |
| Destructable Objects | `war3map.doo` | `CreateAllDestructables`: only the destructables the triggers name (`gg_dest_`); the game creates the others from `war3map.doo` |
| Items | `war3mapUnits.doo` | `CreateAllItems`: `CreateItem` per placed item, by type and creation number |
| Unit Creation | `war3mapUnits.doo` | a function per player for its buildings and one for its units, then the neutrals', `CreatePlayerBuildings`, `CreatePlayerUnits`, `CreateAllUnits`; per unit, after `CreateUnit`: level, life, mana, gold, a way gate's target, colour, acquire range, hero skills and autocast orders, carried items, the trigger that drops its items |
| Regions | `war3map.w3r` | `CreateRegions`: `Rect`, then weather (`AddWeatherEffect`, `EnableWeatherEffect`) and the ambient sound at the rectangle's middle |
| Cameras | `war3map.w3c` | `CreateCameras`: `CreateCameraSetup` and its fields in World Editor's order |
| Upgrades, TechTree | `war3map.w3i` | `InitUpgrades_PlayerN`, `InitTechTree_PlayerN` and their callers: researched and unavailable levels, `SetPlayerTechMaxAllowed` for units, `SetPlayerAbilityAvailable` for abilities |
| `InitCustomPlayerSlots`, `InitCustomTeams`, `InitAllyPriorities` | `war3map.w3i` | each player's start location, colour, race and controller; each force's players and alliance calls; ally priorities |
| `main` | all of them | camera bounds, day/night models, fog, water, weather, sound environment, ambient sounds, music (from `UI\WorldEditData.txt`'s `[TerrainLights]`, `[UnitLights]`, `[DayAmbience]`, `[NightAmbience]`, `[SoundEnvironment]` by tileset), then a call per section the map has, `InitBlizzard`, `InitGlobals`, `InitCustomTriggers` and `RunInitializationTriggers` |
| `config` | `war3map.w3i` | name, description, players and teams, placement, start locations, the player functions' calls |

Rules read off the install's scripts:

- **A section is there only when it has something to write.** No Sounds section without sounds, no Destructable
  Objects without a destructable a trigger names, and no Unit Creation section (nor `CreateAllUnits` in `main`) for
  a map whose placements are all start locations (`(12)WormWar`). A rewrite adds a section the map now needs before
  the section that follows it in World Editor's order, with its call in `main`, and takes out one the map no longer
  has.
- **A variable's name** is its prefix and the object's name with every character but letters and digits as `_`;
  trailing spaces are dropped first (`(6)BlizzardTD`'s region `BlinkBL01a ` is `gg_rct_BlinkBL01a`).
- **A placement's kind** comes from the data: a unit, a building (`UnitBalance.slk`'s `isbldg`) or an item by the
  tables and the map's own `war3map.w3u` and `war3map.w3t` (a custom unit is what its base is). An id no table lists
  is logged once and left out. A unit's colour is its own when the map sets one, else its type's `teamColor`
  (a mercenary camp); gold is written for a unit with the gold mine ability, a way gate's target for one with the
  way gate ability; an autocast order is the ability's `Orderon` or `Orderoff` of the `Units\*AbilityFunc.txt`
  profiles.
- **A sound's length** is read from the file, found in the map first (an imported sound), then in the data: a WAV's
  data bytes over its bytes per second; an MP3's bytes from its first frame on over that frame's bit rate
  (`Sound\Music\mp3Music\Comradeship.mp3`: 124927, as its maps' scripts hold). A file not found is logged and gets
  no `SetSoundDuration`.
- **What a script's triggers name** (`gg_trg_`, `gg_unit_`, `gg_dest_` globals, whether `main` calls
  `RunInitializationTriggers`) is read from the script itself (`W3_JassRefs`), since the editor does not decode GUI
  triggers.
- **Another form.** A part is in World Editor's form when each of its lines is one the generator can write
  (`w3_lines_*` in `w3_jassgen.c`). `main` counts as another form when the script lacks `InitGlobals` or
  `InitCustomTriggers`, which World Editor's `main` calls: a pasted script with only `config` and `main` is not
  rewritten into one that calls functions it does not have.

## The trigger files

`war3map.wtg` and `war3map.wct` are read and written whole by `w3_triggers.c`; [the Trigger Editor](triggers.md)
has the full layout, parameters and nested functions included. In short:

| File | Layout |
|---|---|
| `war3map.wtg` | `WTG!`, version (4 Reign of Chaos, 7 The Frozen Throne); categories (id, name, in version 7 whether it is a comment); a number (1 in version 4, 2 in 7); the variable count and variables; triggers: name, description, in version 7 whether it is a comment, enabled, custom text, initially off, run on map initialization, category, then its functions: kind (0 event, 1 condition, 2 action), name, enabled, parameters, and in version 7 the count of functions nested in it |
| `war3map.wct` | version (0, or 1 beside a version 7 `war3map.wtg`); in version 1 the comment over the map's custom script code and that code's size; the trigger count and each trigger's custom text size |

A function's parameter list is not in the file: `UI\TriggerData.txt` lists each function (`[TriggerEvents]`,
`[TriggerConditions]`, `[TriggerActions]`) as its lowest version and its parameters' types, `nothing` for none. The
reader refuses a file naming a function the data lacks. The script generator writes variables, custom script code,
custom-text triggers and GUI triggers with the functions World Editor nests out of them
([the nested functions](trigger-callbacks.md)); for a trigger it has no form for `W3_JassTriggersFit` gives the
reason.

New Map's triggers are `UI\TriggerData.txt`'s `[DefaultTriggerCategories]` (`NumCategories`, `CategoryNN`) and
`[DefaultTriggers]` (`NumTriggers`, `TriggerNNName`, `Comment`, `Category`, `Events`, `EventNN`, `Conditions`,
`Actions`, `ActionNN`), their names and comments through `WorldEditStrings.txt` (`WESTRING_INITIALIZATION`,
`WESTRING_MELEEINITIALIZATION`, `WESTRING_MELEEINITIALIZATION_COMMENT`), `war3map.wct`'s comment
`WESTRING_CUSTOMSCRIPTCODE_DEFAULTCOMMENT`. An action is called in the script by its `_<Action>_ScriptName` when the
data gives one, else by its own name.

## The whole script

For a map without a script, in this order: the header comment (the map's name and author from `war3map.wts`, the
date as `Fri May 09 11:39:44 2003`), Global Variables with `InitGlobals`, Random Groups, Map Item Tables, Unit Item
Tables, Sounds, Destructable Objects, Items, Unit Creation, Regions, Cameras, Triggers (per trigger
`Trig_<name>_Actions` and `InitTrig_<name>`, then `InitCustomTriggers` and, when a trigger has the map initialization
event, `RunInitializationTriggers` calling `ConditionalTriggerExecute`), Upgrades, TechTree, Players, Main
Initialization, Map Configuration. Line ends are CR LF.

A map whose triggers the generator has no form for gets no whole script: the log names the trigger and the reason,
and the map is saved with the script it had, or without one.

## What the editor says

A rewrite that changed the script, or found it in another form, puts `WESTRING_CUSTOMSCRIPT` on the status bar with
the parts' names (`(war3map.j: Unit Creation)`, the first five and `+N` for more) and names every part in the log,
once per open map for each of the two. The [script window](script.md), open the while, shows the new text at once.
A save of an unchanged map writes nothing, so opening and saving a map does not touch its script.

## Measured against the install

`maptool -jassgen <map> -data ...` writes each part from the map's files and compares it with the map's own script
(same, differs, absent, or in another form), rewrites the script and compares the result, then writes the whole
script from the trigger files and compares that. Over the 187 maps of the 1.29.2 install (German), parts the same /
differing / in neither:

| Part | Same | Differ | Absent | The maps that differ |
|---|---|---|---|---|
| `config` | 186 | 1 | 0 | `(1)TheDeathSheep` |
| `InitCustomPlayerSlots` | 185 | 2 | 0 | `(1)TheDeathSheep`, `(4)WarChasers` |
| `InitCustomTeams` | 186 | 1 | 0 | `(4)WarChasers` |
| `InitAllyPriorities` | 184 | 0 | 3 | |
| Upgrades | 4 | 0 | 183 | |
| TechTree | 2 | 0 | 185 | |
| `main` | 185 | 2 | 0 | `(1)TheDeathSheep`, `(4)WarChasers` |
| The globals | 185 | 2 | 0 | the same two: a narrower type column |
| Unit Item Tables | 173 | 1 | 13 | `(4)WarChasers` |
| Sounds | 10 | 20 | 157 | 18 by a sound's length, `(6)BomberCommand`, `(8)FunnyBunnysEggHunt` |
| Destructable Objects | 1 | 4 | 182 | `(10)Skibi'sCastleTD`, `(6)BlizzardTD`, `(8)FunnyBunnysEggHunt`, `(4)WarChasers` |
| Items | 3 | 2 | 182 | `(8)FunnyBunnysEggHunt`, `(4)WarChasers` |
| Unit Creation | 153 | 33 | 1 | 23 by a facing's last digit, 5 by a stored colour, 4 by order, `(4)WarChasers` |
| Regions | 29 | 0 | 158 | |
| Cameras | 10 | 0 | 177 | |
| Random Groups | 4 | 0 | 183 | |
| Map Item Tables | 6 | 0 | 181 | |

The rewrite leaves 139 of the 187 scripts byte for byte (185 before this milestone, when only `war3map.w3i`'s parts
were written: the new parts are where the misses are). The whole script is byte-identical in 143 maps (its date line
aside), differs in 44 and is made for every one ([the nested functions](trigger-callbacks.md#measured) has why
the GUI maps differ). Of 40 downloaded maps, 30 stay as they are (most
hold parts in another form and are left alone) and 10 are rewritten (sound lengths, the order of items and
destructables, hand-ordered globals); none gets a whole script (22 have no trigger files, 14 hold variables, 3 a cut-off `war3map.wtg`, 1
parameters).

Why the parts differ, each a **TODO** unless it says otherwise:

- **Facings** (23 maps, mostly the `_LV` ladder versions): the last of the three decimals is one off in a few units
  per map. The file holds radians; the script's degrees are written with pi to seven digits, which misses fewer
  facings than pi itself, and World Editor's exact conversion is not found. The unit faces 0.001 degrees elsewhere.
- **Stored colours** (`(4)Duskwood`, `(8)BloodvenomFalls`, `(6)GnollWood`, `(6)SwampOfSorrows`, `(4)Monolith`): a
  neutral unit holds colour 0 in the file and the script has no `SetUnitColor` for it. Not a rule found in the
  file; the editor writes the colour the file holds.
- **Order** (`(10)ExtremeCandyWar2004` and `2005`, `(10)Skibi'sCastleTD`, `(8)AzerothGrandPrix`, the destructables
  of `(6)BlizzardTD` and `(8)FunnyBunnysEggHunt`, the latter's items): units a trigger names, and items and
  destructables of one type, stand in an order that is not the file's nor the creation number's. The same lines in
  another order.
- **Sound lengths** (18 maps): the install's localized dialogue and unit voices are the German files, the maps were
  saved with the English ones; the length written is the file's here, as World Editor on this install writes it.
  `(8)FunnyBunnysEggHunt`'s imported MP3 has a changing bit rate (9621 here, 9629 there).
- **`(6)BomberCommand`**: a 3D sound whose maximum distance is unset is written as the number stored
  (`4294967296.0`) where the map's script has `10000.0`.
- **Destructables with a height** (`(10)Skibi'sCastleTD`): World Editor writes `CreateDestructable`, the editor
  `CreateDestructableZ`, for some placements; the rule is not found.
- **`(1)TheDeathSheep`, `(4)WarChasers`**: saved by editor builds 4444 and 4654, before The Frozen Throne. Their
  forms are older throughout (selectable races, alliance calls, locals in `CreateAllDestructables`, a 19-wide type
  column); a rewrite brings them to 1.29.2's, as World Editor 1.29.2 does when it saves them.
- **Not written:** a destructable's item sets (no 1.29.2 script holds one); a hero's attributes, a random item and
  a random unit of a level are written as `common.j` and `Blizzard.j` name them, read off no map. A map whose script
  lies in `scripts\war3map.j` is not rewritten.

```bash
build/bin/maptool -jassgen "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -data War3Local.mpq -v
build/bin/maptool -jassgen New.w3m -data War3.mpq -data War3Local.mpq -save New-scripted.w3m   # as the editor's save
```

## Code and checks

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_jassgen.c`, `.h`, `w3_jassgen_local.h` | The parts' forms table, `W3_JassFind`, `W3_JassRewrite`, `W3_JassRefs`, `war3map.w3i`'s parts and `main` |
| `w3_jassgen_places.c` | The globals, Sounds, Regions, Cameras; `W3_VarName` |
| `w3_jassgen_units.c` | Unit Item Tables, Destructable Objects, Items, Unit Creation |
| `w3_jassgen_tables.c` | Random Groups, Map Item Tables, the drop function's pieces |
| `w3_jassgen_whole.c` | `W3_JassWhole`: the header, the Triggers section, the order of the sections |
| `w3_jassgen_trig.c`, `w3_jassgen_nest.c` | The Triggers section's pieces; a GUI trigger's functions ([the nested functions](trigger-callbacks.md)) |
| `w3_jassdata.c`, `.h` | What the generator asks of the data: a placed id's kind, a unit's abilities and team colour, autocast orders, a sound file's label and length (`W3_SoundLength`) |
| `w3_triggers.c`, `.h` | `W3_ReadTriggers`, `W3_WriteTriggers`, `W3_DefaultTriggers` (the triggers and functions are `w3_melee.c`'s `W3_LoadDefaultTriggers`, which [the melee rule](melee.md) compares a `war3map.wtg` with; this adds the names and comments) |
| `w3_newmap.c` | New Map writes the default triggers |
| `games/warcraft-3/editor/ed_mapscript.c`, `.h` | The open map and the data handed to the generator: `Ed_MapScriptParts` (a dialog's OK), `Ed_MapScriptSave` (a save), `Ed_MapScriptTell` (status bar and log), `Ed_MapScriptTriggers` (New Map) |
| `tools/maptool_jassgen.inc`, `maptool_mapscript.inc` | `maptool -jassgen` and its `-save` |

- `make test-commands`, `test_editor_mapscript.c` (`editor.mapscript_*`), in both editions:
  sounds, regions with weather and an ambient sound and cameras written as World Editor writes them; WAV and MP3
  lengths; the default triggers read from the fixture's `UI\TriggerData.txt` and written back to their bytes, with a
  missing section logged; a `main` whose script lacks World Editor's functions left alone; File > New Map, a
  Footman, a hero, a building, a random unit, a gold mine and an item placed, a region dragged, Ctrl+S, and the
  saved map's script holding each of them; a save of a changed map rewriting Unit Creation and saying so once.
  The fixture data names the triggers `Nahkampf-Initialisierung-R` and `-X` and gives The Frozen Throne another
  action order and a second trigger in a second category, so nothing passes on a name, an order or a count in C.
  The editor's fixture `Scripts\common.j` and `Blizzard.j` declare what a new map's script calls: a save checks a
  script that a dialog's OK rewrote, as it checks a typed one.
- `test_editor_scen.c` and `test_editor_newmap.c` hold the rewrite on a dialog's OK and New Map's files.
- `make test-wc3-map-launch`: `process_map_launch.generated_roc_script_creates_the_placed_unit_region_and_camera`
  and `generated_tft_...` launch `Maps/Launch-generated.w3m` and `.w3x`, which test-assets builds with `maptool
  -newmap -save`, `-objects -place`, `-add -region -camera` and `-jassgen -save`. With placed units not read from
  `war3mapUnits.doo` (`wc3_load_units_from_map_data 0`), the Footman the game holds is the script's; a probe
  function added to the running script (`G_TestProbeMapScript`) asserts the region's edges, the camera and the
  trigger's variable.
