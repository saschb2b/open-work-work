# Lobby Advanced Options (protocol 45)

The custom game and LAN/Internet create screens have Warcraft III's Advanced Options pane
(`UI\FrameDef\Glue\AdvancedOptionsPane.fdf`): Lock Teams, Teams Together, Full Shared Unit Control, Random Races,
Random Hero, Observers and Visibility. In 1.29.2 each one sets map flags that `IsMapFlagSet` answers, and the engine
applies some of them itself between `config()` and `main()`. Open Work Work does the same (issue #555).

## Data flow

| Step | Where |
|---|---|
| The pane's controls become one word of map flags (`WC3_MAP_*`, `wc3_option_checks[]`, `wc3_option_observers[]`, `wc3_option_visibility[]`) | `games/warcraft-3/common/game_options.h`, `games/warcraft-3/menu/screens/advanced_options.c` |
| The host publishes `lobby_options <bits>` after `lobby_config` (custom game Start, LAN lobby publish) | `game_setup.c` (`GameSetup_AppendLobbyConfig`) |
| The lobby keeps it unread and sends it to every guest | `server/sv_lobby.c` (`SV_LobbySetOptions`), `svc_lobby_setup` ([network](../../architecture/network.md#lan-lobby-and-startup)) |
| The load copies it into `mapInfo_t.lobbyOptions`, 0 without a lobby | `SV_ApplyLobbySettings` |
| The game starts `level.setup.map_flags` with it before the players are made | `G_GameOptionsInitMap` in `games/warcraft-3/game/g_game_options.c`, called from `G_SpawnEntities` |
| After `config()`: lobby teams and alliances, start locations, starting visibility | `G_GameOptionsAfterConfig`, the last step of `G_RunMapConfig` |

The pane is one frame tree: each screen moves it into its own `AdvancedOptionsPaneContainer` when it opens. The
options live for the process; whether 1.29.2 keeps them between games is not measured.

The read-only lobby summary is a separate tree. `GameChatroom.fdf` supplies an empty `AdvancedOptionsContainer`
below the map. Bind `AdvancedOptionsDisplay.fdf` there and fill it from `GameSetup_Options()` on each map or lobby
update so guests and saved lobbies see the host's settings. Checkbox values use GlobalStrings' YES and NO.
Observers and Visibility use the same localized rows as the create screen. Single-player Custom Game hides the
container. In the lobby a W3I with `hide_minimap_in_preview_screens` shows `Minimap-Unknown.blp` in the preview
frame even when the map contains a picture (WarChasers, #1011). See `menu_lobby_summary.*`.

## Measured in 1.29.2

Method: `Warcraft III.exe` 1.29.2 under Wine (private prefix, Xvfb at 800x600, run fullscreen: the windowed mode maps
the mouse wrongly), a copy of `(4)Adrenaline.w3x` whose `war3map.j` adds a 5 s periodic timer that writes
`IsMapFlagSet(ConvertMapFlag(2^i))` for i 0..23, every player's team, race, start location, alliances and
`IsFogEnabled`/`IsFogMaskEnabled` with `Preload`/`PreloadGenEnd` to `CustomMapData`. Clicks through
`XTestFakeButtonEvent`. Measured on 2026-12-12.

| Control | Map flags it sets |
|---|---|
| Lock Teams | 1024 `MAP_LOCK_ALLIANCE_CHANGES` and 512 `MAP_RESOURCE_TRADING_ALLIES_ONLY` |
| Teams Together | 64 (no name in `common.j`) |
| Full Shared Unit Control | 65536 `MAP_SHARED_ADVANCED_CONTROL` |
| Random Races | 262144 `MAP_RANDOM_RACES` |
| Random Hero | 131072 `MAP_RANDOM_HERO` (each player got a hero and 0 hero tokens) |
| Observers: Full Observers / Observers on Defeat / Referees / No Observers | 16+32 / 32 / 4194304 (no name) / none |
| Visibility: Default / Hide Terrain / Map Explored / Always Visible | 8 (`common.j` calls it `MAP_USE_HANDICAPS`) / 1 / 2 / 4 |

- **Defaults:** Lock Teams and Teams Together checked, No Observers, Visibility Default (`WC3_GAME_OPTIONS_DEFAULT`,
  0x648). A `-loadfile` run without a lobby sets only 32768 `MAP_LOCK_RANDOM_SEED`.
- **Direct launches and races:** Monolith with fixed settings gives its Random User slots real races, including
  the empty ones. `IsPlayerRacePrefSet(p, RACE_PREF_RANDOM)` still holds. In 1.29.2 the four named computers kept
  Night Elf. Setting the first User to Orc in W3I and `config()` kept Orc whether selection was enabled or disabled.
  Clearing fixed settings made both occupied seats Random in both variants. Lost Temple and Worm War likewise
  started with two Random preferences despite the authored races. `G_ResolveMapPlayers` applies that choice
  before loading and `G_StartRace` draws a race once at spawn. The score snapshot uses that race for its icon.
- **Which are offered:** single player's custom game disables Random Races and Observers; the LAN create screen enables
  all seven, also for maps with fixed player settings ((4)WarChasers, (1)TheDeathSheep): no map flag locks an option.
- **Teams:** a lobby's Team 1 is team 0. Teammates ally each other both ways with alliance bits 0..5 (63: passive,
  help request and response, shared XP, spells, vision) and never shared control, even with Full Shared Unit Control.
- **Start locations** were random in every melee run, whatever `SetPlayerStartLocation` in `config()` said;
  `GetGamePlacement` stays the script's 3. With Teams Together, allies started on locations the map's
  `SetStartLocPrio` ranks high for each other. Custom maps call `ForcePlayerStartLocation` for every player.
- **Always Visible:** `IsFogEnabled` and `IsFogMaskEnabled` false. Default and Hide Terrain both keep the black mask.
- **Full Shared Unit Control:** the Allies dialog's Share Units grants only `ALLIANCE_SHARED_CONTROL` (63 → 127), never
  `ALLIANCE_SHARED_ADVANCED_CONTROL`; the flag is what lets that grant use the ally's production and resources.
- **Lock Teams in the Allies dialog:** toward an ally, Ally and Share Vision are checked and greyed and Share Units
  stays enabled (63 → 127 on Accept); toward an enemy every control is greyed; Allied Victory is checked and greyed.
- **LAN lobby display:** with Random Races every race reads Random without the popup arrow; with Full Observers or
  Referees the lobby grows to 12 rows and the team popup adds Observer or Referee; the right pane shows
  `AdvancedOptionsDisplay.fdf` (Yes/No per option) under the map info.
- Start is refused while every player is on one team ("All players are currently on the same team...").

## What the game does

- `G_ApplyLobbyTeams`: a seated player (a lobby human or computer slot) gets its lobby team, unless the map groups its
  slots by its own forces (custom forces on a map that is not melee); teammates get alliance bits 0..5 both ways.
- `G_PlaceStartLocations`: a seated player whose location `config()` did not fix (`ForcePlayerStartLocation`, the
  W3I fixed start flag, placement Fixed or Use Map Settings) draws a free one. Teams Together seats one team after
  another and gives each player the free location its placed teammates rank highest (high before low), a random one
  among equals. Players no lobby seated keep what `config()` gave them. Every seated player, drawn or fixed, then has
  its view and camera at its location's position as `config()` left it (`G_StartAt`): `DefineStartLocation` may have
  moved it from the W3I's place, where `G_SpawnEntities` put the camera. DotA v6.78c's W3I starts the Sentinel at its
  base and its `config()` moves every location to the taverns, where 1.29.2's camera starts; a fixed location left
  ours at the base (`wc3_forced_start_camera.*`).
- `G_ApplyStartVisibility`: Always Visible sets `RDF_NOFOG | RDF_NOFOGMASK` for every player; Map Explored marks every
  fog cell explored.
- `G_AdvancedControlGranted` (`g_commands.c`): with Full Shared Unit Control, a basic shared-control grant counts as
  the advanced one for spending and seeing the owner's resources.
- `G_RaceDrawn` (`g_spawn.c`): Random Races plays every seated slot as a Random one (a drawn race, `RACE_PREF_RANDOM`);
  the host's lobby publishes every slot's race as Random and locks the race popups, as 1.29.2's shows.
- The Allies dialog (`hud_allies.c`) follows the Lock Teams measurement above.
- Random Hero needs nothing in C: Blizzard.j's melee start reads `IsMapFlagSet(MAP_RANDOM_HERO)`.

## Not matched yet

- The order in which 1.29.2 places teams and breaks ties between equally ranked locations (`TODO` in
  `G_PickStartLoc`).

## Tests

| Test | Covers |
|---|---|
| `wc3_lobby_options.*` (`games/warcraft-3/game/tests/t_lobby_options.c`, `tools/oww.py test wc3-engine 'wc3_lobby_options.*'`) | map flags before `config()`, lobby teams and alliances, drawn and Teams Together placement, forced and unseated players, Full Shared Unit Control, Always Visible, Map Explored, Lock Teams in the Allies dialog |
| `menu_advanced_options.*` (`games/warcraft-3/tests/test_menu_advanced_options.c`, `tools/oww.py test menu`) | the pane on both screens, what single player disables, the published `lobby_options`, Random Races in the lobby |
| `process_map_launch.options*` (`games/warcraft-3/tests/test_map_launch_options.c`, `make test-wc3-map-launch`) | `lobby_options` through a whole launch, Random Races |
| `server_net` lobby setup write test (`games/warcraft-3/tests/test_server_net.c`) | the options long in `svc_lobby_setup` |
