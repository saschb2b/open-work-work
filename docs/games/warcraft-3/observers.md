# Observers and referees (protocol 47)

With the Advanced Options' Observers set to Full Observers or Referees, a LAN lobby gets observer rows and each human
player may step onto the Observer (or Referee) team. An observer plays no slot: it watches every player's sight over
an explored map, orders nothing, and the end of a melee game shows it "Game over." (issue #556).

## Measured in 1.29.2

Method: two retail 1.29.2 instances on one machine, each in its own network namespace joined by a veth pair (the
method in [lobby picks](../../architecture/lobby-picks.md#what-retail-does)), on `(2)BootyBay.w3m` with the host, a
guest and a Computer (Easy). Measured on 2026-12-13.

| What | 1.29.2 |
|---|---|
| Lobby rows under Full Observers or Referees | 12 on a 2-player map: the map's rows, then observer rows up to 12 |
| Lobby rows under Observers on Defeat | the map's rows only; nobody can pick Observer |
| A human's team popup | the map's teams, then Observer (Referee under Referees) |
| A computer's team popup | the map's teams only; a computer cannot sit on an observer row |
| An observer's row | race "Observer", team "Observer" (still a popup), an eye icon for colour (disabled), handicap "N/A" |
| An observer's colour | none: the colour it had is free for the players |
| In game: vision | every player's sight together; the rest fogged but explored (no black mask), whatever Visibility says |
| In game: units and orders | none; the command card is empty and right-click does nothing |
| In game: resource bar | 0/0/0 with the observer's name; selecting a unit shows that unit's owner's gold, lumber, food and name |
| In game: Quests and Allies buttons | disabled |
| Game menu (observer) | Pause, Save and Load disabled |
| Game menu (referee) | Pause and Save enabled, Load disabled; the referee's pause has no timeout count |
| Chat (observer) | only "Send to Observers" takes; the line reads `[Observers] name: text` |
| The end | the host's defeat: "Computer (Easy) was victorious.", then the observer's "Game over." over one OK button |
| Score screen | lists only the players, never an observer |
| LAN list | the game's line ends in "(observers)" under Full Observers, "(referees)" under Referees, in gold; Observers on Defeat and No Observers add nothing |

The LAN list's tag: the host's LAN reply carries the lobby's options word (the `options` key, `SV_LanInfoText` in
`server/sv_lan.c`, read by no one on the server), the client keeps it in `menuLanGame_t.options` (`CL_AddLANServer`
in `client/cl_main.c`), and the browser ends the row in GlobalStrings' `GAMELIST_OBSERVERS` or `GAMELIST_REFEREES`
in the glue gold (`LAN_ObserverTag` in `games/warcraft-3/menu/screens/lan_join.c`). Game Creator and the map pane's
title name the host alone. Not matched yet: retail names the row "Local Game (hosty)" (`GAMENAME`) and adds the players count in gold,
"(1/2)" on Booty Bay, "(13/24)" under Full Observers or Referees with one player in; the row here names the map
([#730](https://github.com/saschb2b/open-work-work/issues/730)).

## Data flow

| Step | Where |
|---|---|
| The host's lobby appends observer rows on unused map player numbers while Full Observers or Referees is set, and offers a human's row the Observer team (`LOBBY_PICK_OBSERVE`) | `GameSetup_PopulateSlots`, `GameSetup_SlotPicks` in `games/warcraft-3/menu/screens/game_setup.c` |
| A slot that watches has team `LOBBY_TEAM_OBSERVER` (255) on the wire; a guest takes it with `lobby_pick` | `common/shared.h`, `SV_LobbyMayJoinTeam` in `server/sv_lobby_picks.c` |
| An observer holds no colour: the host's and the server's colour checks skip it | `GameSetup_ColorHeld`, `SV_LobbyColorHeld` |
| The load seats each human on team 255 on its map player as `playerType` none in no team, marked `lobbyObserver` | `SV_LobbySeatObserver` in `server/sv_lobby.c` |
| The game gives that player the `PLAYERSTATE_OBSERVER` stat, which `IsPlayerObserver` and `GetPlayerState(.., PLAYER_STATE_OBSERVER)` answer | `G_InitMapPlayer` in `g_spawn.c`, `api_player.h` |
| Vision: an observer shares every player's sight (not neutral's); its map is explored after `config()` | `G_ObserverSharesVision`, `G_ObserversAfterConfig` in `g_observers.c`, called from `G_FowPlayersShareVision` and `G_GameOptionsAfterConfig` |
| The end: Blizzard.j's `MeleeRemoveObservers` removes each observer with `PLAYER_GAME_RESULT_NEUTRAL`, which shows "Game over." (`GAMEOVER_NEUTRAL`) over OK (`GAMEOVER_OK`) | `G_RemovePlayerWithResult` in `g_events.c`, `UI_ShowGameResult` in `hud/hud_game_result.c` |
| The score screen leaves observers out | `G_ScorePlayerEligible` in `g_score.c` |
| The resource bar shows the viewed player: a player's own, an observer's selected unit's owner's (nobody's, 0/0/0, with nothing of a player's selected) | `G_ResourceBarClient` in `g_observers.c`, `G_RefreshResourceBar` in `hud/hud_infopanel.c` |
| A player's gold, lumber and food texts are bound to its own stats; an observer's carry the values as text (no stat of its own holds them) and the upkeep slot names the viewed player in white | `UI_SetResourceTexts` in `hud/hud_console.c` |
| Selecting another player's unit re-sends the observer's bar even when the values match: `hud.res_view` keeps whom each bar showed, runtime-only, so the save is unchanged | `G_RefreshResourceBar` |
| Quests and Allies have no OnClick for an observer, which writes the FDF's disabled look | `UI_WriteConsoleBackdrop` |

Not measured: what an observer's bar shows with a neutral unit selected (it reads as nothing selected) and what its
upkeep slot's tooltip says (it follows the viewed player, No Upkeep with nothing selected).

The server stays game-neutral: it never reads the options word. Which rows may watch is the host's `lobby_picks`
(`LOBBY_PICK_OBSERVE`), and the observer team is one more value of the team byte, so the wire grew no field; a v46 peer
would read team 255, hence protocol 47.

The observer stat is saved with the client, so a save keeps who watches without a new save version.

## Not done yet

The issue's checklist keeps what remains: the observer's and referee's game menu Save and Load (with multiplayer saves,
[#554](https://github.com/saschb2b/open-work-work/issues/554)), Observers on Defeat in game, and two things not
measured yet: whether Start refuses a game with fewer than two players (`NEED_AT_LEAST_TWO`), and whether a map with fixed player settings offers the
Observer team.

## Tests

| Test | What |
|---|---|
| `games/warcraft-3/tests/test_menu_lobby_observers.c` | the host's rows, team cycle, observer row text and the eye icon, a computer kept off the observer team, a guest's own row |
| `games/warcraft-3/tests/test_server_lobby_picks.c` (`a_guest_watches_where_the_host_lets_it`, `the_lobby_seats_observers_on_their_map_players`) | the server's checks and the seating at load |
| `games/warcraft-3/game/tests/t_lobby_observers.c` | vision, the explored map, `IsPlayerObserver`, no control, "Game over." and the score screen |
| `games/warcraft-3/game/tests/t_observer_resource_bar.c` | the observer's 0/0/0 and name, the selected unit's owner's economy through the per-frame refresh, Quests and Allies disabled, a player's bar still bound to its stats |
| `games/warcraft-3/tests/test_server_lan_options.c`, `test_menu_lan_options.c` | the LAN reply's options word; the row's tag for each Observers popup row, Game Creator and the map pane without it |
| `tools/lan_pair.py --guest native --observer` | a LAN game whose guest watches the host and a computer to the end; the guest's LAN list with the tag |
