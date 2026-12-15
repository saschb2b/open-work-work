# Lobby Advanced Options (protocol 45)

The custom game and LAN/Internet create screens have Warcraft III's Advanced Options pane
(`UI\FrameDef\Glue\AdvancedOptionsPane.fdf`): Lock Teams, Teams Together, Full Shared Unit Control, Random Races,
Random Hero, Observers and Visibility. In 1.29.2 each one sets map flags that `IsMapFlagSet` answers, and the engine
applies some of them itself between `config()` and `main()`. Open Work Work does the same (issue #555).

## Direct map seed and start locations

Test Map sets `MAP_LOCK_RANDOM_SEED`. Opening Monolith twice in 1.29.2 gave races 1, 3, 4, 4 in the first
four slots. At the first instruction of `main`, `GetRandomInt(0,9999)` returned 8185. A probe inserted with
`oww_parity.prepare` runs after the nine `RandomDistChoose` calls in `InitRandomGroups` and saw 8704, 7940,
452, 7275 instead. The direct stream covers race draws, placement and the integer and real JASS natives.
The simulation's own draws (`G_Rand`: damage dice, misses, reaction delays) are seeded from the same seed at that
point, so a direct launch plays the same game in every run ([same game every run](server-tick.md#same-game-every-run)).
The lobby, campaign sessions and external agents retain their existing random source. Replays play recorded
messages and snapshots. They do not repeat these draws.

The [published JASS generator analysis](https://www.hiveworkshop.com/threads/jass-prng-reverse-engineered.364064/)
and [PyJASSPrng](https://github.com/huntergregal/PyJASSPrng) describe the four cycles. To reproduce the
equivalent feedback words in `g_direct_random.c` from JASS alone, call `SetRandomSeed(0)` and log 270 calls
to `GetRandomInt(-2147483647,2147483647)`. Add 2³¹ to each observed result to recover the unsigned draw.
The first result is step 2 because an explicit seed advances once. For each consecutive difference modulo
2³² ending at step n, form 32 binary equations. Output bit b is the XOR of bits b, b−3, b−2, b−1 (mod 32)
from words at −7n mod 61, −6n mod 59, −3n mod 53 and −n mod 47. Eliminate highest numbered bits first
(word × 32 + bit). Rank is 1949. Set the three free bits to zero. The next 210 draws and independent
positive and negative seeds check the result. Real draws use the low 23 bits divided by 2²³.

Equal bounds draw nothing. Reversed bounds draw once and count up from the low bound
(`tools/parity/probes/random-reversed.j`, five seeds, #1198). `GetRandomInt(low, high)` returns
`low + ((|high − low| + 1) × draw >> 32)` and wraps past the 32-bit range: `GetRandomInt(2147483647,0)` gave
−776178540, so it is not clamped. `GetRandomReal(low, high)` returns `low + fraction × |high − low|`, and
`GetRandomReal(3,2)` lies between 3 and 4. `G_RandomWidth` (`g_local.h`) holds the width for both streams.

To find the initial seed, match a pair of launch draws' difference against all four phases and walk the
accumulator and phases backwards until the value modulo each period equals its phase. Monolith gives
`0x77617233` (war3) with no initial advance. Each ordinary slot with no assigned race takes one draw,
including unused slots through number 23 on classic maps.

After `config`, reserve every forced start, including those of empty slots. Each occupied team in turn
shuffles the available locations in ascending order by swapping each new entry i with a draw from 0 to i.
The first entry needs no draw. Give the team's unforced players these locations in order. Even teams
with only forced players shuffle. Removing the four force calls in Monolith produced 2 for the human and
6, 7, 1, 0 for the computer team. Putting all five on team 0 gave 2, 3, 7, 4, 1. On Lost Temple the two
seats drew 1 and 0, or 0 and 2 with the first player forced to 0. Empty users kept their script locations.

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
Observers and Visibility use the same localized rows as the create screen. The summary stays hidden while every
option it lists is at a new game's default (Lock Teams and Teams Together on, No Observers, Visibility Default),
as 1.29.2 does (#1277). Single-player Custom Game hides the container.

The LAN list and the lobby share this display. `AdvancedOptions_Summary` reads the selected advertisement or the
host's lobby word, independent of the guest's create screen. Join In Progress, Observer Delay and Host Keeps Saves
all default to off or None. Each non-default setting adds a copy of the Visibility label and value below it (#2295).
The delay bits index the create popup's `wc3_option_observer_delay`. Both panels are 0.125 high, so the extra rows
need compact spacing. On each update, skip hidden rows when anchoring the next one and restore the standard
text and spacing when the last extra row disappears.

In the lobby a W3I with `hide_minimap_in_preview_screens` shows `Minimap-Unknown.blp` in the preview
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
- **Summary only for changed options** (#1277, the host on Booty Bay): with all defaults the map panel ends after
  Tileset. Ticking Random Hero, or unticking Lock Teams, shows all seven rows. The guest's view of a default lobby
  is not measured separately; it gets the same transmitted options.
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
