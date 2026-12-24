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
| A map with forces and fixed settings (WarChasers) | the player's popup lists the forces, then Observer, which moves it to the first open observer row under "Observers:"; that row's popup lists the forces again |
| Start with an observing host and one computer | refused: "There must be at least two non-observer players to start the game." ([Start](../../architecture/lobby-picks.md#start)) |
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
in the glue gold (`LAN_ObserverTag` in `games/warcraft-3/menu/screens/lan_join.c`).

The row's name is 1.29.2's: GlobalStrings' `GAMENAME` with the host player's name, "Local Game (hosty)", and the
lobby's Game Name reads the same. The LAN reply's `host` key names the loopback client, the host's own
(`SV_LanHostName`); `hostname` stays the map's name, which the map pane shows as its title, and Game Creator names
the host. A host from before the key, or a dedicated server, names no one, and its row keeps the map's name. In the
lobby a guest takes the host from the row of client 0 (`GameSetup_ShowGameName` in `game_setup.c`). Tests:
`server_lan_host.*`, `client_session.lan_reply_names_its_host_player`, `menu_lan_game_name.*`.

After the name, in gold, the taken slots, as 1.29.2 writes them (measured 2026-12-13 with `tools/oww.py retail --lan`,
[#730](https://github.com/saschb2b/open-work-work/issues/730)):

| Lobby, the host alone unless said | 1.29.2's row |
|---|---|
| Booty Bay | `Local Game (ahost) (1/2)` |
| Booty Bay, the other row Computer (Easy) | `(2/2)` |
| Booty Bay, the other row Closed | `(2/2)` |
| A four-player map | `(1/4)` |
| Full Observers or Referees (twelve rows) | `(13/24) (observers)` / `(13/24) (referees)` |

So every row but an Open one counts, out of the lobby's rows; under Full Observers or Referees out of 24, with the
slots beyond the twelve rows counted as taken (13 = 24 - 11 Open rows; it fits the one value measured). The reply's
`open` key counts the Open rows (`SV_LanOpenRows`), the client keeps it in `menuLanGame_t.open` and the browser
writes the count (`LAN_CountText`); a running game listed for a rejoin shows none. Tests: `server_lan_count.*`,
`menu_lan_count.*`.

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
| The score screen leaves observers out | `G_ScorePlayerEligible` in `session/g_score.c` |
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

## Tournament and Cinema

For a wall display, connect the projector to a computer running a separate copy of the game. Set its LAN name to
`Projector` (case sensitive). The host enables **Full Observers** or **Referees** in Advanced Options. Fill the
playing seats first and join from the projector before starting. On an eight-player map the ninth connection
then gets an observer row. Check the eye icon. The name only starts Cinema for a seat already allowed to watch.
Use Full Observers for a public display so the screen has no referee pause privilege.

Any observer can click **Cinema** or enter `cmd tournament cinema`. The timer and both banks of player names stay on
screen while the camera visits one scene at a time. Gold appears beside supply, or lumber if the player has no food
capacity. The map keeps its own timers and boards. Clicking the lower caption opens Stats. **Close** returns to the
regular HUD. Commands and camera choices apply to one viewer. The projector is live, so keep it out of the players'
line of sight in a competitive match.

| Observer control | Key | What it shows |
|---|---|---|
| Tournament or `cmd tournament stats` | S | Race, gold, lumber, supply, upkeep (None, Low or High, from the player's food used and the map's `UpkeepUsage` thresholds, as the resource bar names it) and actions per minute. Click a name for that player's shared sight and **Show all players' vision** to restore combined sight. The map remains explored. |
| Heroes | H | Living heroes, levels, HP, mana and inventory icons. Click a portrait to follow and **Free camera** to release. |
| Production | P | The producer's current item, progress and waiting icons, including research and upgrades. |
| Army | A | Workers and live non-worker unit count with total gold and lumber costs. Click a player for counts by unit type. |
| Trends | T | Gross resources gathered over the last minute and five-second samples of cumulative gold mined and current army gold cost. Each graph uses its own peak. |
| Cinema | C | The projector view above. |

The keys (issue [#1262](https://github.com/saschb2b/open-work-work/issues/1262), a design call beyond retail, which
has no observer boards): each board's key is its title's first letter, which its tab draws in gold, as retail marks a
hotkey. The open board's key, or a click on its tab, closes it; another board's key switches to that board. The keys
work from the collapsed bar and from Cinema too. The letters are ones no observer key binds (Q is Quests, digits are
control groups, F1 to F12 are taken) and an observer orders nothing, so no command card claims them. They are
frame hotkeys beside each tab's OnClick (`tv_label`, `tv_keys` in `hud_tournament.c`), which the client sends as a
click (`SCR_LayoutKeyEvent`) for any key the player has not bound; where no tab is drawn, a frame of no size carries
the key, out of reach of a click or the gamepad.
| `cmd tournament series 5 2 1 "Club final"` | In Cinema, show the event name, best of three or five and the two scores. Set them manually for each game. |

The shortcuts scheduler updates the open board once per game second. `game/g_tournament.c` counts dispatched
selection and gameplay inputs once per command, even when the order reaches a group or fails validation. Camera,
chat and automated AI decisions do not count. APM is a match average. Army cost uses the unit table, excluding
buildings, illusions and unfinished training. The view and history reset at map load. `game/hud/hud_tournament.c`
unicasts the observer's shortcut layer, leaving player shortcuts and custom boards alone. An [OWR replay](../../architecture/replays.md)
records the observer's actual panels and camera. Choose that perspective to watch them back. Panel clicks are live only.

### Choosing shots

`game/g_director.c` uses damage after mitigation, with extra weight for attacks on heroes and structures and for
finishing blows. The director holds a shot for at least four game seconds. After eight seconds it favors the active
lane shown least recently, so two busy lanes cannot monopolize the screen. Tower fire belongs to the tower owner's
lane even when the target is a neutral creep.
At cuts the director also searches near buildings for groups of moving enemies, so a wave can appear before its
first hit. A quiet tour rotates between players with live units, favoring a hero or town hall. This works from units,
alliances and movement. A map's scripted wave number, paths, leaks and lives are only available if the map displays them.

### Delayed video and OBS

Run `python3 tools/oww.py broadcast --delay 30` on the observer computer. Open the first local URL in a browser
that supports sharing a single window. Choose the observer window and leave that tab open. The second URL goes in
an OBS Browser Source or a viewer's browser. For other computers on a trusted LAN, add `--lan 192.168.1.20` with
the observer computer's own private IPv4 address. Without it the viewer is local only. Anyone with the viewer URL
can see the chosen window, including chat. Traffic is plain HTTP. Keep the link private and off the public internet.

Viewers can join mid-match without a game seat. They receive the same video-only feed with a delay of 0–120 seconds,
without camera controls. The local game window always stays live. The relay holds at most 192 MiB of pending JPEGs,
reducing frame rate for long delays or complex scenes. **Stop sharing** clears pending frames too. For a delayed finish
keep the window shared through the delay, then stop sharing and exit the relay with Ctrl+C.

## Observers on Defeat

Measured on 2026-12-13 with the method above on `(4)LostTemple.w3m` with a timer that runs Blizzard.j's
`MeleeDoDefeat` on the guest after 45 seconds (host, guest and a Computer (Easy); Observers on Defeat), and a JASS
report before and after.

| What | 1.29.2 |
|---|---|
| The defeat | "guesty was defeated." for everyone; the guest's dialog "You failed to achieve victory." with Continue Observing and Quit Game (Blizzard.j's `MeleeDefeatDialogBJ`, Continue Observing only under `MAP_OBSERVERS_ON_DEATH` while the game goes on) |
| JASS, right after `MeleeDoDefeat` | `IsPlayerObserver` true, `PLAYER_STATE_OBSERVER` 1, slot `PLAYER_SLOT_STATE_LEFT`, gold kept; the host's `ALLIANCE_SHARED_VISION` to it false |
| After Continue Observing: vision | every player's sight together; its own former base (given to Neutral Passive) fogged |
| Resource bar | nothing selected: its own gold and lumber, food "0", "No Upkeep"; a player's unit selected: that owner's, as a lobby observer's |
| Buttons, menu, chat | Quests and Allies greyed, Menu and Chat live; the command card empty; Pause, Save and Load greyed; Enter opens "To Observers:" |

The engine makes the player an observer in `RemovePlayer` itself, before the dialog: `G_ObserveOnDefeat` in
`g_observers.c`, called from `G_RemovePlayerWithResult`, sets `PLAYERSTATE_OBSERVER` for a defeat
(`PLAYER_GAME_RESULT_DEFEAT`) while the options word has `WC3_MAP_OBSERVERS_ON_DEATH`, which Full Observers sets too.
From there the lobby observer's code applies: vision through `G_ObserverSharesVision`, chat to observers, no pause, the
disabled buttons. Two things set the defeated apart (`G_ObservesSinceDefeat`): its bar with nothing of a player's
selected is its own (`G_ResourceBarClient` returns the client, so `UI_SetResourceTexts` binds its own stats), and it
keeps its score screen row (`G_ScorePlayerEligible`). A defeated computer becomes an observer the same way; retail's
was not measured. Tests: `games/warcraft-3/game/tests/t_observers_on_defeat.c`; the whole path is
`tools/lan_pair.py --guest native --on-defeat`, where the guest destroys its own town hall.

The observer's game menu greys Pause, Save and Load; a referee's Pause is unlimited and it saves
([multiplayer saves](multiplayer-save-load.md)).

## Joining a game in progress

Beyond 1.29.2, where observers sit down in the lobby or not at all (issue #557). With server-authored snapshots a
client can watch a running game without simulating anything, so the host may let people join it to watch.

| What | Open Work Work |
|---|---|
| The host's option | Advanced Options, **Join In Progress**, right under the Observers popup (Visibility one row lower); off by default |
| When it is offered | only under Full Observers; greyed and off otherwise: Referees would hand a late joiner a referee's unlimited pause, and the other rows have no observers at all |
| The LAN list | everyone sees the running game as `Local Game (hosty) (in progress - observe)`; a player holding a rejoin token for it still sees `(in progress - rejoin)` |
| Joining it | the map downloads first when it is not here, then the ordinary loading screen and signon; no lobby |
| In game | a lobby observer's view: every player's sight over an explored map, nothing to order, the observer HUD, Tournament and Cinema |
| Refused | the main menu's box shows the host's reason: "The host does not let observers join this game." (option off, or no empty map player left) or "This game has ended." |
| Observer Delay | right under Join In Progress: None (a new game's), 1, 2 or 5 Minutes; greyed while Join In Progress is off ([broadcast delay](#broadcast-delay)) |

The choices are the game-design skill's (`references/interface/menus-and-screens.md`, the dependent-control rule): a
checkbox, not two more Observers rows, because it is one yes or no that depends on the popup; greyed rather than
hidden so a host sees it exists and what turns it on. The label is ours; GlobalStrings has no key for it.

| Step | Where |
|---|---|
| The checkbox is a copy of the Random Hero row, made once per pane load; `menu_advanced_check 5` toggles `WC3_MAP_OBSERVERS_JOIN`, which `AdvancedOptions_Bits` keeps only under Full Observers | `AdvancedOptions_AddJoin` in `menu/screens/advanced_options.c`, `common/game_options.h` |
| The bit travels in the options word into `level.setup.map_flags`, as every option does; no 1.29.2 map flag uses `0x40000000` | `G_GameOptionsInitMap` |
| The game decides who may watch from which map player: one below the neutrals that the lobby and the map left empty (`!used` or type none, not a lobby observer), with no client and no unit of its own (a custom map's script may give an empty player units) | `G_ObserverSeat` in `g_observers.c`, the game export `ObserverSeat` |
| Seated, it is an observer under the name it joined with, in no team, its map explored | `G_ObserverSeat` |
| The server offers a number no client holds and no LAN player was given a rejoin token for, says `observe` in the LAN reply while one is free, and seats a connect whose userinfo has `\observe\1` and this game's id | `server/sv_observe.c`, `SV_LanInfoText` |
| The client lists the game, and joins it as a rejoin without a token: `CL_RejoinUserinfo` sends `\name\<name>\game\<id>\observe\1`, `CL_RejoinSignon` downloads the map or sends `new` | `CL_AddLANServer`, `CL_LANConnectServer`, `client/cl_rejoin.c` |
| The LAN row's text | `LAN_CopyGame` in `menu/screens/lan_join.c` |

From its begin on, a late observer is a LAN player like any other: it gets a rejoin token (`SV_RejoinBegin`), its
number stays its own for the game, and a lost connection is held for `sv_rejoin_minutes` as a player's.

From the Internet list the same seat is offered by the host's room, which the service lists again while the game
takes a late observer: [Internet observers](../../architecture/internet-observers.md) ([#1260](https://github.com/saschb2b/open-work-work/issues/1260)).

### Broadcast delay

A late observer sees the game live unless the host delays it, so one could tell a player what the others do now
(ghosting). Observer Delay holds a late observer's whole view back by 1, 2 or 5 minutes ([#1261](https://github.com/saschb2b/open-work-work/issues/1261)):
the units and the fog, its HUD and panels, sounds, pings and the players' chat all arrive that long after the server
authored them. Its camera is its own and stays live. The loading screen stays up for the delay after its begin, then
the game appears as it was at that begin.

The choices are the game-design skill's: one choice of four that only matters with Join In Progress on, so a popup
under that checkbox, greyed while it is off (the dependent-control rule). None is a new game's default, the same as
before the option existed; a host who lets strangers watch sees the choice right below the checkbox. The rows are ours.

| Step | Where |
|---|---|
| The popup is a copy of Visibility's, made once per pane load; `menu_advanced_delay <row>` keeps the row in `WC3_MAP_OBSERVERS_DELAY` (bits 28-29), which `AdvancedOptions_Bits` publishes only with Join In Progress | `AdvancedOptions_AddDelay` in `menu/screens/advanced_options.c`, `wc3_option_observer_delay` in `common/game_options.h` |
| Seating a late observer, the game hands the server the row's seconds | `G_ObserverSeat`, the export `ObserverSeat`'s `delay` |
| The server keeps the delay on that map player's rejoin slot, so a rejoin there waits as long | `SV_ObserveConnect`, `rejoinSlot_t.delay` |
| From its begin (before `ClientBegin`, whose HUD it gets late too), the game's messages to it go into its delay line | `SV_DelayBegin`, `SV_ClientMessage` in `server/sv_delay.c` (`PF_Unicast`, `SV_Multicast`, sounds, pings) |
| Each send, a record goes in: those messages, the game datagram, and a builder client's snapshot of the world now as a lossless delta against the record before | `SV_DelayCapture` |
| Once the oldest is the delay old in real time (a pause reaches the observer late too), it comes out into the client's own frame ring with its old frame number and game time, the camera from the live player state; acknowledgements, delta bases and the rate limit are the ordinary ones | `SV_DelaySend`, `SV_DelayRelease`, `SV_QueueFrameWithDatagram` |
| Until then the observer gets keepalives | `SV_DelaySend` |

Configstrings set during the game are delayed with their frame: a record keeps them in a part of their own that comes
out onto the reliable stream ahead of that frame's messages and snapshot, which may name them (`SV_DelayReliable`,
`SV_QueueConfigString`). Sent live, a model or hero name registered now told the observer what a player had just
queued ([#2210](https://github.com/saschb2b/open-work-work/issues/2210)). HUD layers and whatever else the game says
once are in that part too ([in the game](../../architecture/lossy-start.md#in-the-game)). A record waits in the line while
the reliable stream has no room for it. A delayed observer is offered no
multiplayer save, the world as it is now (`SV_SendStorage`); a replay comes at the game's end and still is. Not
delayed: its rejoin token and its camera. A delayed observer's events are not a replay perspective (`SV_ReplayTap`): they would come out beside
snapshots the recorder builds live. A line past 256 MiB drops the observer (`SV_DELAY_MAX_BYTES`); five minutes of a
busy game take tens of MiB. Its clicks on the delayed world reach the live game, so a unit it selects shows its panel
the delay later, as it was then; a unit that died since selects nothing.

## Tests

| Test | What |
|---|---|
| `games/warcraft-3/tests/test_menu_lobby_observers.c` | the host's rows, team cycle, observer row text and the eye icon, a computer kept off the observer team, a guest's own row |
| `games/warcraft-3/tests/test_menu_lobby_start.c`, `test_server_lobby_observer_seats.c` | Start's refusals, and the observers' seat on a map's forces |
| `games/warcraft-3/tests/test_server_lobby_picks.c` (`a_guest_watches_where_the_host_lets_it`, `the_lobby_seats_observers_on_their_map_players`) | the server's checks and the seating at load |
| `games/warcraft-3/game/tests/t_lobby_observers.c` | vision, the explored map, `IsPlayerObserver`, no control, "Game over." and the score screen |
| `games/warcraft-3/game/tests/t_tournament.c` | Recipient isolation, tabs, vision, camera rotation, combat, and two lanes with neutral runners |
| `games/warcraft-3/game/tests/t_tournament_keys.c` | Stats' upkeep per player against the map's thresholds and the next second's food; each board's key from the collapsed bar, from another board and on itself |
| `python3 tools/lan_pair.py --guest native --projector` | Eight seats on Garden of War and a ninth observer, automatic camera shots and replay recipient checks |
| `python3 tests/test_broadcast.py` | Delay, bounded buffering, late viewers and the separate local publisher URL |
| `games/warcraft-3/game/tests/t_observer_resource_bar.c` | the observer's 0/0/0 and name, the selected unit's owner's economy through the per-frame refresh, Quests and Allies disabled, a player's bar still bound to its stats |
| `games/warcraft-3/tests/test_server_lan_options.c`, `test_menu_lan_options.c` | the LAN reply's options word; the row's tag for each Observers popup row, Game Creator and the map pane without it |
| `games/warcraft-3/game/tests/t_observers_on_defeat.c` | Observers on Defeat: who becomes an observer for each Observers choice, what JASS answers, the defeated observer's own bar and score row |
| `tools/lan_pair.py --guest native --on-defeat` | a LAN game whose guest destroys its own town hall, presses Continue Observing, observes and sees the host's base |
| `tools/lan_pair.py --guest native --observer` | a LAN game whose guest watches the host and a computer to the end, opening Stats, Army and Cinema by their keys; the guest's LAN list with the tag |
| `games/warcraft-3/game/tests/t_observer_join.c` | Join In Progress: a late observer's seat, name, explored map and sight, no control; refused without the option, on a number with units or a client, on a neutral |
| `games/warcraft-3/tests/test_server_observer_join.c` | the LAN reply's `observe`, a seat no client or token holds, the refusals and their reasons |
| `games/warcraft-3/tests/test_menu_join_in_progress.c`, `client_session.lan_list_shows_a_running_game_that_takes_observers`, `client_rejoin.a_game_joined_without_a_token_asks_to_observe` | the checkbox under Full Observers only, the published bit, the LAN row, the list and the connect's userinfo |
| `tools/lan_pair.py --guest native --observe-late` | a 1v1 LAN game that a third instance joins from the LAN list as an observer; its LAN list and its view |
| `games/warcraft-3/tests/test_server_observer_delay.c` | through `SV_Frame`: nothing but keepalives for a minute, then each snapshot a minute old (frame, game time, the unit's position, that frame's chat), the live camera; a second begin on the seat waits again |
| `games/warcraft-3/game/tests/t_observer_delay.c`, `games/warcraft-3/tests/test_menu_observer_delay.c` | each row's seconds from the seat; the popup under Join In Progress, greyed without it, the published bits |
| `tools/lan_pair.py --guest native --observe-late --observe-delay 1` | the observer's first snapshot comes a minute after its begin and names the host's game time of its begin |
