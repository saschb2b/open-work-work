# Scenario

Part of the [map editor](../editor.md), milestone M4: map properties (begun), beside
[Map Properties](map-properties.md).

The Scenario menu's other items open World Editor 1.29.2's Scenario dialog (`WESTRING_SCENARIOPROPS`) on one of its
pages: Player Properties, Force Properties, Techtree, Ability Properties, Upgrade Properties and Ally Priorities
(`WESTRING_MENU_PLAYERPROPS` ... `WESTRING_MENU_ALLYPRIPROPS`; the tabs `WESTRING_SCENTAB_*`). Like Map Properties it
works on copies of the map's files (`edCopies_t`: `war3map.w3i`, `war3map.wts`, `war3mapUnits.doo` and `war3map.j`);
Cancel drops them. OK writes changed names into `war3map.wts`, rewrites `war3map.j`'s World Editor parts ([the map
script](#the-map-script)) and makes one undoable edit (`CMD_PROPS`) named `WESTRING_SCENARIOPROPS`; an unchanged OK
makes none.

| Part | Where it comes from |
|---|---|
| Geometry | `UI\WorldEditLayout.txt`: `[ScenarioDialog]` (`Dlg`, `Tabs`, `Reset`, `Pane`), `[SD_Players]` (`SlotBase_Pos`, `SlotHeight`, `NumberW`, `SeparationX` and the heading and field parts), `[SD_Forces]` (the tree, the four buttons, the flag columns `LabelW` apart), `[SD_Techtree]` (Techtree and Abilities), `[SD_Upgrades]` (`Indent` per level), `[SD_AllyPri]`. A page's positions count from `Pane_Pos`; a row's (a check beside its name) from the row |
| Texts | `UI\WorldEditStrings.txt`: the tabs, headings, controllers (`WESTRING_PLAYER_HUMAN` ... `WESTRING_NONE`), force flags, the buttons (`WESTRING_FORCEPROPS_ADD`, `_REMOVE`, `_RENAME`), Reset (`WESTRING_SCENARIO_RESET` with the page's name), the priorities (`WESTRING_ALLYPRI_PRIORITY*`), the upgrade states (`WESTRING_UPGRADE_*`), the new player's and force's first words (`WESTRING_PLAYER`, `WESTRING_ICON_FORCE`) |
| Lists | Techtree: the Unit palette's units, buildings, heroes and items of the map's edition, by race and Melee or Campaign ([units and items](units-and-items.md)). Abilities: `Units\AbilityData.slk`'s rows `useInEditor` marks, by race (`race`) and type (unit, hero from `hero`, item from `item`), named and drawn from the profile files (`*AbilityFunc.txt`, `*AbilityStrings.txt`). Upgrades: `Units\UpgradeData.slk` (`race`, `maxlevel`) with each level's name from `*UpgradeStrings.txt`'s `Name` list. A row's `version` 1 is The Frozen Throne's |

The pages:

- **Players**: a row per player slot, 12, or 24 in a map that numbers its neutrals from 24 (editor version 6060 on
  or format 28 on, `W3_NeutralSlot`): number, name (a `war3map.wts` entry), colour, race, controller and fixed start
  location. An empty slot shows None with its other fields greyed. A controller given to an empty slot adds the
  player (`W3_AddPlayer`): Human, named `WESTRING_PLAYER` and its number in a new `war3map.wts` entry, its start where
  the map's start location for it stands or else a new start location at the playable area's centre, a member of
  the first force when no force holds its bit. None takes the player out (`W3_RemovePlayer`) with its start
  locations, its bit in every force and in the other players' ally priorities. The Unit palette's owners follow on OK.
- **Forces**: Use Custom Forces (`0x40`) and Fixed Player Settings (`0x20`); the tree of forces and their players;
  Add (a force named `WESTRING_ICON_FORCE` and its number, no flags), Remove (an empty force only;
  `WESTRING_ERROR_CANTREMOVEFORCE` otherwise), Rename (the force's name field, into `war3map.wts` on OK); a click on
  a player and then on a force moves it there (`W3_SetForce`); the four flags per force (allied, allied victory,
  shared vision, shared unit control, shared advanced unit control).
- **Techtree** and **Abilities**: Use Custom Techtree (`0x80`) or Custom Abilities (`0x100`); the players to apply
  to; race, type and (Techtree) Melee or Campaign; a check per object: unchecked is an entry of `war3map.w3i`'s tech
  list for those players.
- **Upgrades**: Use Custom Upgrades (`0x200`); the players; race; a menu per upgrade level (unavailable, available,
  researched) into `war3map.w3i`'s upgrade list, one entry per level and state.
- **Ally Priorities**: Modify Ally Priorities (`0x2`); the map's players; for the chosen one, a slot per other player
  with None, Low and High (`allyLow`, `allyHigh`; a player in both shows Low, which the script takes). Turning the
  flag off clears every priority.

Read off the 187 maps of the 1.29.2 install (`maptool -scenario`): a player's name is a `war3map.wts` entry "Spieler
n" in German maps ("Player n" in English ones), a force's "Streitmacht n"; a map without custom forces has one force
holding every player (`0xFFFFFFFF`, which removing a player leaves as it is); a start location stands at 1,059 of the
1,065 players' starts.

- **TODO**, what the maps cannot settle: World Editor's race for a new player, its tab order (its dialog resource),
  its race menus, what it does to forces when Use Custom Forces is turned off (they stay), the Abilities page's third
  menu (the map's own `war3map.w3a` abilities are not listed), each upgrade level's own icon (the first is shown for
  all), the names of levels a profile does not name, the warnings before a custom flag is turned off
  (`WESTRING_WARNING_REVERTINGTECHTREE`, `_REVERTINGALLYPRI`), Reset's defaults (greyed), and the colour box (World
  Editor draws the TeamColor texture; the editor fills the player's colour). Players move between forces by two
  clicks where World Editor drags them.

| File | What it does |
|---|---|
| `games/warcraft-3/common/w3_scenario.c`, `w3_scenario.h` | Players and forces added to and taken from `war3map.w3i` with their names, start locations and masks (`W3_AddPlayer`, `W3_RemovePlayer`, `W3_AddForce`, `W3_RemoveForce`, `W3_SetForce`, `W3_ForceMembers`); shared with `maptool -scenario` |
| `games/warcraft-3/editor/ed_scen.c`, `ed_scen.h` | The dialog (`ed_sc`): the tabs, the Players, Forces and Ally Priorities pages, OK and Cancel |
| `games/warcraft-3/editor/ed_scen_tech.c` | The Techtree, Abilities and Upgrades pages |
| `games/warcraft-3/editor/ed_scen_data.c` | What World Editor's data gives it (`eds`): the parts, numbers and texts, the abilities and upgrades with their names and icons |
| `games/warcraft-3/editor/ed_props.c`, `ed_props.h` | The copies both dialogs work on (`edCopies_t`, `Ed_WorkOpen`, `Ed_WorkOK`) and the script rewrite on OK (`Ed_WorkScript`) |
| `tools/maptool.c`, `maptool_jassgen.inc` | `-scenario`: the players, forces and flags; `-player N,TYPE,RACE`, `-force I,FLAGS`, `-team N,I` and `-unavailable ID` edit them as the dialog does, `-save` writes the map with `war3map.j` rewritten. `-jassgen`: [the map script](#the-map-script) |

```bash
build/bin/maptool -scenario "Maps/(2)BootyBay.w3m"   # players, forces, flags
build/bin/maptool -scenario Launch-scenario.w3m -data War3.mpq -data War3Local.mpq -player 2,2,1 -force 0,3 \
    -unavailable hfoo -save out.w3m
```

- **Checks.** `editor.scenario_data_follows_the_edition`, `editor.scenario_pages_edit_the_map_as_one_edit`,
  `editor.scenario_cancel_and_unchanged_ok_make_no_edit`, `editor.scenario_ok_rewrites_world_editor_script_parts`,
  `editor.scenario_players_and_forces_stay_consistent` and `editor.scenario_script_rewrite_keeps_world_editor_form`
  in `make test-commands` (`test_editor_scen.c`). The fixture layouts move the dialog's numbers off retail's (by 2 in
  Reign of Chaos, 4 in The Frozen Throne), except `SlotHeight` (21 and 20, so 24 player rows stay above OK); the
  strings carry `-R` and `-X`; `AbilityData.slk`, `UpgradeData.slk` and their profiles have rows of their own, with
  a hidden ability, a hero's, an item's and a version-1 ability and upgrade only The Frozen Throne lists. By mouse and
  keyboard in both editions, on the pathing maps: a Computer for an empty slot, a renamed player, custom forces with
  a new force, a player moved into it, allied victory and a new name, the Footman unavailable, a researched upgrade
  level and a high priority, OK as one edit; the map's script is not World Editor's and stays as it is, the status
  says so; Undo back to a save identical to the map, Redo. On `Launch-scenario.w3m`, with the script window open:
  OK rewrites the World Editor parts, and typing in the window afterwards keeps them.
  `process_map_launch.scenario_map_plays_its_new_player_forces_and_techtree`
  (`make test-wc3-map-launch`) plays `Launch-scenario.w3m`: a two-player map that `maptool -scenario` gives a third,
  computer player, allied victory for its force and the Footman unavailable, its script rewritten; the map's own
  asserts check the controllers, the alliances, allied victory and the tech limit in the game.

## The map script

World Editor writes `war3map.j` on every save, part of it from `war3map.w3i`. When Map Properties or the Scenario
dialog changes `war3map.w3i`, OK rewrites those parts in the same edit (`W3_JassRewrite`, `w3_jassgen.c`), in World
Editor's text form (four-space indents, `Player(N)`, reals with one decimal, fog with three, the file's line ends):

| Part | What it holds |
|---|---|
| `config` | the name, description, players and teams, placement, start locations, `InitCustomPlayerSlots`, `InitCustomTeams`, `InitAllyPriorities` calls |
| `InitCustomPlayerSlots` | each player's start location, colour, race, controller and fixed start location |
| `InitCustomTeams` | each force's players and its flags' alliance calls (`SetPlayerAllianceStateAllyBJ`, allied victory, vision, unit control) |
| `InitAllyPriorities` | each player's ally priorities |
| The Upgrades section | `InitUpgrades_PlayerN` and `InitUpgrades`: researched and unavailable levels |
| The TechTree section | `InitTechTree_PlayerN` and `InitTechTree`: `SetPlayerTechMaxAllowed` for units, `SetPlayerAbilityAvailable` for abilities |
| `main`'s lines | camera bounds, day/night models, fog, water, weather, sound environment, ambient sounds, music, and the `InitUpgrades` and `InitTechTree` calls |

The environment lines take `UI\WorldEditData.txt`'s `[TerrainLights]`, `[UnitLights]`, `[DayAmbience]`,
`[NightAmbience]` and `[SoundEnvironment]` by the map's tileset (or light environment). Every other byte of the script
stays as it was. A part the script holds in another form (written by hand, or by an optimiser) is left alone: the
editor logs it, the status bar says `WESTRING_CUSTOMSCRIPT` once, and the map's script is kept whole.
The [script window](script.md), open the while, shows the rewritten script at once (`Ed_ScriptReload` after the edit,
its Undo and its Redo).

Measured by `maptool -jassgen` (each part generated against the map's, then the whole rewrite against the script):
185 of the 187 maps of the 1.29.2 install come back byte-identical. The other two, `(1)TheDeathSheep` and
`(4)WarChasers`, were saved by editor builds 4444 and 4654, before The Frozen Throne: their selectable race, older
alliance calls, placement and missing sound environment differ, and the rewrite brings them to 1.29.2's form, as
World Editor 1.29.2 does when it saves them. Of 37 downloaded maps, 36 stay unchanged (13 match World Editor's form,
23 hold parts in another form and are left alone); one Footman War map is rewritten.

- **TODO**: no 1.29.2 map shares units or advanced unit control, so those flags' comments in `InitCustomTeams` are
  not read off a map; the rest of the script (triggers, regions, cameras, sounds, units) is M6's.

```bash
build/bin/maptool -jassgen "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -v
```
