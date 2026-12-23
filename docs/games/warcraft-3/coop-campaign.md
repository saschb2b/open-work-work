# Co-op campaign (protocol 67)

Two machines play one campaign mission together on LAN: the second human shares control of the one campaign player
(issue [#558](https://github.com/saschb2b/open-work-work/issues/558)). Retail 1.29.2 has no co-op campaign; this is
beyond retail.

## Owner decision (2026-12-14)

A second human **shares control of the one campaign player**: the same units and the same resources, as retail's
Share Units with an ally gives them, so every mission and its script work unchanged. Taking over an allied computer's
slot is not the model: campaign maps fill their other slots with scripted computer players, and a second map player
would change what the script sees.

## How it plays

| Step | What happens |
|---|---|
| Host | Single Player, Campaign, a campaign, the play pop-up above Back on Local Area Network, a mission: its LAN lobby plays it as the host's campaign. Or LAN, Create Game, a map with one User player (every campaign mission; `Maps\Campaign\*.w3m` from the data), Play: a plain multiplayer game on that map |
| Lobby | the map's rows, then one Open row on the User player's map number: team "Share Units", N/A handicap, the player's race and colour, nothing to pick |
| Guest | LAN, the game in the list, Join: the guest takes the Share Units row (the computers fill every other row) |
| In game | one player, played from two machines: either orders its units, trains from its buildings and spends its gold and lumber; both see its vision, HUD, cinematics, transmissions, dialogs, quests, music and sounds; each machine has its own camera, selection and [options](#options-of-each-machine), and hears its own units' replies to its clicks and orders; a chat line names who typed it |
| A cinematic | the host's Escape skips it for both machines; a guest's does not, and the guest's machine alone shows "Only the host can skip the cinematic." above the bottom letterbox for a few seconds ([who skips](#who-skips-a-cinematic)) |
| A guest leaves | the player stays: no "waiting for player", no defeat; the host plays on, and the guest may come back to the running mission through the LAN list (Join on the game, as LAN rejoin) |
| The next mission | the guest follows the host into it on the same player, through the loading screen, with its own camera and selection again |
| The host leaves or the game ends | the guest is told at once (svc_disconnect) and returns to the menu |

Each machine keeps its own camera and selection (#1318): a click on one selects for that machine only, with its own
command card, info panel, portrait and inventory, and a pan on one leaves the other's view alone. What the map's script
does to the camera (a pan, a cinematic's camera, a target controller) reaches both machines; what it selects for the
player is selected on both, and `IsUnitSelected` answers true when either machine has the unit selected.

## Design calls

Made with the `game-design` skill (`references/interface/interface.md`, consistency with the screens players know;
`references/interface/menus-and-screens.md`, respect the player's time):

- **Each machine's own camera and selection, the script's for both** (#1318; `references/interface/guidance-and-feedback.md`,
  wayfinding: the mission points the camera at what matters; `references/interface/onboarding.md`, a teaching step
  must progress for whoever does it). A pan or click is one machine's. What the script does to the camera reaches both
  machines, since a cinematic or a "look here" pan is the mission speaking to the player; a camera shake alone moves
  no one's view. What the script selects is selected on both, and `IsUnitSelected` is true when either machine has the
  unit selected, so a "select your hero" step goes on whichever machine does it. A guest's view starts where the
  host's looks (the start location when the game begins).
- **The host's lobby offers the row**, not a new screen: the lobby is the LAN lobby of every other multiplayer
  game. The row reads GlobalStrings' `SHARE_UNITS` ("Share Units"), the Allies dialog's own words for what the guest
  gets.
- **The campaign screen hosts a mission** (#1320; `references/interface/interface.md`, consistency;
  `references/interface/menus-and-screens.md`, respect the player's time): the mission screen gets a pop-up above
  Back, a copy of the campaign screen's own Difficulty pop-up, that reads Single Player or Local Area Network (the
  main menu's words). Its title always says what a mission's button does now, so there is no hidden mode, and no
  second button per mission row clutters the list. On Local Area Network a mission's button opens the host's LAN
  lobby on that mission, played as the host's campaign: the host's difficulty, the Difficulty row in game, progress
  on a win, the next mission. The pick lasts until the game quits, so a host who comes back after a mission finds it
  set. A custom campaign (.w3n) gets no pop-up, since its missions live inside the .w3n and a guest cannot load one.
  The same map from LAN, Create Game stays a plain multiplayer game: a campaign session is the host's choice, made
  where campaigns are played.
- **Which maps get it:** a network lobby (not a single-player game, not a save's lobby) on a map with exactly one User
  player. Every campaign mission has one; a melee or custom map with several User players gives each guest a player
  of its own and gets no row.
- **The guest stays for the campaign** (#1319; `references/interface/menus-and-screens.md`, respect the player's time):
  a mission won leads into the next for both, as the campaign is one story played together; the guest does not rejoin
  by hand. It follows onto whatever player the next map gives the host, since the seat is the host's, not a map
  player number.
- **The guest's end:** the guest is never left waiting for a timeout. When the host's game ends or quits, the guest's
  game gets the server's disconnect at once and returns to the menu. A level change from a game whose other players
  have seats of their own (no campaign does this) still lets them go the same way.
- **Saves are the host's.** The game sees one player, played on the host's machine, so a save made from either
  machine is written as the host's ([multiplayer saves](multiplayer-save-load.md)). Loading it is the host's alone:
  a save's lobby lists the saved players, which have no Share Units row, so a guest has no row to join.

## Who skips a cinematic

Owner decision (2026-12-14, #2137): **the host only.** Both machines play the one player, so the map's
`EVENT_PLAYER_END_CINEMATIC` handler (Blizzard.j's skip trigger) cannot tell them apart, and Escape from either used
to end the scene for both: a guest could skip a scene the host was watching. Now:

- Escape (`button CmdCancel`, `CMD_CancelCommand`) and the `cancel` command (`CMD_Cancel`) skip only when the machine
  acting is the host's (`G_ClientActingView` is 0) or the seat has one machine (-1: single player, an ordinary
  multiplayer game, which behave as before).
- From a guest's machine (an extra view, > 0) the skip is refused (`G_CinematicSkipRefused`) and that view gets the
  hint for `UI_MessageDuration` of its text (DisplayTextToPlayer's automatic 0.1 s a character + 3 s, 6.7 s). The hint
  is drawn in the cinematic layer, the only layer cinematic mode leaves visible (`ps.uiflags` hides the rest), as one
  centred line in the message font 0.145 above the panel's bottom, just over `CinematicPanel.fdf`'s 0.14-high bottom
  border. The view pass writes it to the guest's machine only; the host's layer is written without it.
- The text is Open Work Work's own, `OWWSTRING_COOP_HOST_SKIPS` in `UI\OpenWorkWorkGameStrings.txt` (shipped in
  `games/warcraft-3/share/`, overridable by a locale's or a map's archive): retail's GlobalStrings has nothing like
  it (`WAITING_FOR_HOST` is the lobby's). A data set without the file shows the key, said once on stderr.
- The cheat `cinematic stop` still ends the scene from any machine.

## Options of each machine

Options belong to the person at the screen, so what is chosen on one machine counts on that machine (#3303):

| Choice | What each machine has of its own |
|---|---|
| Camera distance | where its camera starts in each mission, and what the script's `ResetToGameCamera` gives back |
| Custom Keyboard Shortcuts, the Hotkeys page | the hotkeys, places and tips of its command card |
| Quick Cast | whether its keys cast at once, and the area spell that waits for its key's release |
| Elapsed game time (`/time` too), worker count over gold mines | what its screen shows |
| Subtitles | the lines of gameplay scenes; a map that forces them shows them on both |
| HUD | Classic or Modern |
| Up to 24 units at once, a drag box leaves workers out | its selections |
| [Ally Plans](ally-plans.md) | what it shows its allies and sees of theirs |

The game kept all but the last by player. A client tells its choices before each begin and at each change, so the
guest's replaced the host's as soon as the guest joined, and later whichever machine spoke last won. The guest's camera
never started at its own distance either, since the host's begin had used up the player's one start.

The two switches beside the minimap, formation movement and creep camps, are no options and still the player's: a press
on one machine changes both.

## Data flow

| Step | Where |
|---|---|
| The campaign screen's play pop-up (`MissionPlaySelect`, a clone of `DifficultySelect`) sets how a mission's button plays; on Local Area Network the button opens the host's LAN lobby on the mission (`LAN_HostCampaignMission`), whose options gain `WC3_MAP_CAMPAIGN_SESSION` (bit 31, Open Work Work's own; any other map picked in that lobby drops it) | `SinglePlayer_CreatePlayMenu`, `SinglePlayerMenu_SetPlayMode`, `SinglePlayer_LaunchMission` in `menu/screens/single_player.c`; `LAN_HostCampaignMission` in `lan_join.c`; `GameSetup_SetCampaign`, `GameSetup_Options` in `game_setup.c`; `games/warcraft-3/common/game_options.h` |
| The game makes a campaign map loaded with that bit (`mapInfo_t.lobbyOptions`) a campaign session, as the campaign screen's own launch (`wc3_campaign_launch`) does; difficulty is the host's `wc3_campaign_difficulty` either way, and `status` says `campaign=1` | `G_InitMapDifficulty` in `games/warcraft-3/game/core/g_main.c`; `g_cmd_status.c` |
| The host's lobby appends the Share Units row after the map's rows when the map has one User player | `GameSetup_PopulateSlots` in `games/warcraft-3/menu/screens/game_setup.c` |
| The row is `LOBBY_TEAM_SHARED` (254) on the wire, on the host's map player, with no picks; it holds no colour, counts for no team and adds no player to Start's checks | `common/shared.h`; `GameSetup_SharedRow`, `GameSetup_SlotPicks`, `GameSetup_ColorHeld` in `game_setup.c`; `GameSetup_StartRefusal` in `game_setup_start.c`; `SV_LobbyColorHeld` in `server/sv_lobby_picks.c` |
| A joining guest takes the first Open row, the Share Units row, and plays its map player (`client_t.playernum`) | `SV_LobbyAssignClient` in `server/sv_lobby.c` |
| The load leaves the map player to the row that plays it | `SV_ApplyLobbySettings` in `sv_lobby.c` |
| Signon seats every connection of a player on the game's one client entity for it, so the game sees one client | `SV_ClientEdict` in `server/sv_user.c` (`ge->ClientEntity`) |
| What the game sends that player (svc_layout, svc_window, console prints, fog, owner sounds, minimap pings) goes to every spawned connection on the entity, unless the game addressed one view | `FOR_SEAT_CLIENTS` in `server/server.h`; `PF_Unicast`, `SV_StartSoundPolicy` in `server/sv_send.c`; `SV_MinimapPing` in `server/sv_minimap.c` |
| Each connection's snapshot is that entity's player state and that player's vision | `SV_BuildClientFrame` in `server/sv_ents.c` |
| Each connection's input and commands reach the entity | `SV_ParseClientMessage` in `server/sv_parse.c` |
| A connection leaving tells the game only when it was the player's last (`SV_SeatShared`); a shared seat's guest gets the player's rejoin token, its drop neither holds nor gives up the slot, and the token stays for the rest of the game, so a rejoin seats the guest on the player again with the game told nothing (#1321) | `SV_DropClientNotify` in `server/sv_init.c`; `SV_RejoinBegin`, `SV_RejoinDrop` in `server/sv_lan.c` |
| A unit's reply to a click or an order (its What?/Yes? response) remembers the view that queued it and plays, a frame later, addressed to that machine; an owner sound follows the addressed view as a unicast does, so an error sound of one machine's command is that machine's too. A sound the game makes on its own (a unit trained, the mission's sounds) still reaches both (#1391) | `unitResponse_t.view`, `G_UnitResponseView` in `g_commands.c`; `G_PlaySound` in `g_sound.c`; `G_ClientActingView` in `g_views.c`; `SV_StartSoundPolicy` in `server/sv_send.c` |
| A unit replaced by another (Possession's target, Brewmaster's three elementals) takes its place in each machine's selection that held it: the swap runs once per view whose bit the old unit had, that view in place (`FOR_SELECTING_VIEWS`); a view changed while another machine acts is synced in the next view pass (#1392) | `G_FirstSelectingView`, `G_NextSelectingView` in `g_views.c`; `brewmaster_split_start` in `skills/s_brewmaster.c`; `possession_select_target` in `skills/s_undead_abilities.c` |
| A chat line names the person at the machine that typed it: the guest's connection name (`game_import.ViewName`, the name `client_t.name` of the connection playing that view), in the player's colour; the host's machine speaks as the player, whose name a script may set (#1322) | `PF_ViewName` in `server/sv_send.c`; `G_ClientViewName` in `g_views.c`; `G_ChatDeliver` in `player/g_chat.c` |
| A level change from a running game (a campaign's ChangeLevel, the `map` command) saves the guests that share the host's player (`SV_SeatGuest`) and, after the reset, asks each to connect again (`client_connect`, Q2's reconnect) on the player the host gets in the next map; the client answers with `new` and loads the next map as at a lobby's start. Any other remote client is told the game is over before it is forgotten | `SV_Map`, `SV_SaveClient`, `SV_RestoreClient`, `SV_RestoreSeatGuests` in `sv_init.c`; `client_connect` in `CL_ConnectionlessPacket`, `client/cl_main.c` |
| Each connection of a player is a view, numbered at begin (`client_t.view`) and already for the preferences its client tells right before that, which went to the host's view else. View 0 is the host's machine: it speaks as the player and may skip a cinematic. It stays free while the host still loads, because a guest that had loaded sooner took both. The server names a connection's view to the game around its input, commands, begin, snapshot and datagram, and when it leaves while the player stays | `SV_FreeView` in `server/sv_user.c`; `SV_ClientView` in `server/sv_send.c`; `game_export.ClientView`, `clientViewEvent_t` in `server/game_connection.h` |
| The game swaps the acting view's camera, camera outputs, selection HUD stats, command menu, info panel cache and selection focus into the one client, and back after; everything else (resources, tech, script state) stays the player's | `G_ClientView`, `G_ExchangeView` in `games/warcraft-3/game/core/g_views.c` |
| An extra view selects with a `selected` bit above the players' (`MAX_PLAYERS`..31, four extra views in a game); script natives use every view's bit of the player | `G_ClientViewBit`, `G_PlayerSelectionMask` in `g_views.c`; `SelectUnit`, `ClearSelection`, `IsUnitSelected`, `GROUPENUM_SELECTED` |
| A snapshot's selection circles are the viewing machine's: the game marks `RF_SELECTED` (the server used to, from the player number) | `G_CustomizeEntity` in `g_main.c` |
| The frame's view pass runs the camera, cursor, dialogue, command card, info panel and selection sync once per view, each written to its machine only (`gi.UnicastView`) | `FOR_CLIENT_VIEWS` in `g_local.h`; `G_RunClients`, `G_UpdateClientCommandCards`, `G_UpdateClientInfoPanels`, `G_UpdateClientSelections` |
| A selection layer written with no machine acting (a death, a script) goes to the own view's machine; the others rebuild theirs in that frame's pass | `G_ViewRestLayer` from `UI_WriteEnd` in `hud/hud_write.c`; `G_SyncClientSelection` |
| A camera change made with no machine acting is copied to every view, by group (position and transition, quick position, target/pan/turn, noise), so a script's earthquake does not move a machine's view. The distance goes along only when the script set it: a pan leaves each machine its zoom, and a reset gives each its own default (#3303) | `G_SpreadRestCamera`, `G_SpreadDistance` in `g_views.c`; `G_CameraDistanceScripted` in `player/camera_prefs.c` |
| What a machine tells of its player's choices (camera distance, CustomKeys.txt, `userinfo`, `ui_hud`) arrives in its own view, before begin as well, and is kept by machine: the place of its selection bit, which is the player's number for the host's and 28 or more for a guest's. When a machine leaves, the game forgets what the next one in its place would not mention: a CustomKeys.txt and the Modern HUD are told only when they are on | `SV_EnterClientView` in `server/sv_user.c`; `G_ClientMachine` in `core/machine.h`; `G_ForgetMachine` in `core/g_views.c`; the choices in `player/` (`camera_prefs.c`, `g_custom_keys.c`, `g_quick_cast.c`, `selection_prefs.c`) and `hud/` (`hud_game_timer.c`, `hud_mine_workers.c`, `hud_cinematic.c`, `hud_write.c`) |
| A layer that depends on a choice (the console, the boards, the timer dialogs, the Hero and worker buttons, the messages) is written for each machine by itself. In a command only the machine that sent it is written to, and the next frame brings the others up to date. The error line under a command is one machine's, with its own end | `FOR_CLIENT_VIEWS` in the `UI_Write…` functions of `hud/`; `UI_WritePlayerConsole`; `messageLine_t.hidden`; `hud/hud_command_error.c` |
| The end of a scene and the fade of a text are worked out once per player before the frame's view pass, which then rewrites them on every machine. In the pass only the first machine was told, so a guest kept the faded text and the speaker's portrait | `UI_RunGameTexts` in `hud/hud_cinematic.c` |
| Escape in a cinematic from a guest's machine is refused and that view keeps the hint's end (`extraView_t.hint`); the view pass rewrites the guest's presentation when the hint ends, in that view's own turn (`G_NextView`), so the layer leaves without it (#2137) | `G_CinematicSkipRefused`, `G_CinematicSkipHint` in `player/g_cinematic_skip.c`; `G_SetViewSkipHint`, `G_ViewSkipHint` in `core/g_views.c`; `CMD_CancelCommand`, `CMD_Cancel` in `player/g_commands.c`; `WriteCinematicSkipHint` in `hud/hud_cinematic.c` |

The engine stays game-neutral: a "shared seat" is any player with more than one connection; nothing in `server/`
knows about campaigns. The game module learns which machine acts only from the view the server names
(`game_export.ClientView`); nothing in it knows about Share Units or LAN.

The lobby team byte grew one value the wire did not have: a v66 peer would read 254 as a team, hence protocol 67. The
save format is unchanged.

## What is left

Nothing from #558's follow-ups (#1318 to #1322, #1391, #1392, #2137, #3303) is open. A level change typed at the console (`map`)
is no campaign session on LAN, as it is none alone: the campaign carries only through the mission's own
ChangeLevel.

## Tests

| Test | What |
|---|---|
| `games/warcraft-3/tests/test_server_shared_seat.c` | both connections get the player's unicasts and owner sounds, both machines' input reaches the one client and both snapshots carry its state, a guest leaving keeps the player, the lobby seats the guest on the host's map player |
| `games/warcraft-3/tests/test_menu_lobby_shared.c` | the host's lobby on a one-User map (`Maps\SlotList-solo.w3m`, `tools/wc3fixturegen.py solo`) publishes the Share Units row; a two-User map gets none |
| `games/warcraft-3/tests/test_server_shared_seat_view.c` | each machine on a seat begins as its own view, tells its camera distance, its CustomKeys.txt and its options before begin in it, pans and gets snapshots in it, gets the unicasts addressed to its view only, and gives up its view when it leaves |
| `games/warcraft-3/game/tests/t_shared_options.c`, `wc3_mine_workers.each_machine_of_a_player_shows_its_own` | every choice of [the table above](#options-of-each-machine) stays its machine's, whoever speaks last; a script's pan leaves each its zoom, its distance reaches both and its reset gives each its own; a guest that left leaves nothing behind; the end of a text, a scene, an error and a line of a paused game reach the machines they are for |
| `games/warcraft-3/tests/test_server_shared_seat_carry.c` | a level change from a running game reconnects the Share Units guest on the host's player and sends it the next map's loading screen; a player of a seat of its own is let go |
| `games/warcraft-3/tests/test_server_shared_seat_name.c` | each view of a seat answers its connection's name; a view no machine plays, another seat's machine and a guest still loading answer none |
| `games/warcraft-3/tests/test_server_shared_seat_sound.c` | an owner sound reaches only the view the game addressed, and both machines when it addressed none |
| `games/warcraft-3/game/tests/t_shared_responses.c` | a reply queued in the guest's command plays addressed to the guest's machine, the host's to the host's, one the game queued to every machine |
| `games/warcraft-3/tests/test_server_shared_seat_rejoin.c` | the guest gets a token at begin (the host none), keeps it while away with the game told nothing and the player never given up, and a connect with it seats a new connection on the host's player and the Share Units row |
| `games/warcraft-3/game/tests/t_shared_swaps.c` | Possession selects the target on both machines when both had the banshee selected, and only on the guest's when only the guest had it, the host keeping its own selection |
| `games/warcraft-3/tests/test_menu_campaign_host.c` | the mission screen's play pop-up reads Single Player and then Local Area Network; Single Player starts the mission alone, Local Area Network opens the host's lobby on it with `WC3_MAP_CAMPAIGN_SESSION` in its options, another map in that lobby drops the bit, and the pick lasts |
| `games/warcraft-3/game/tests/t_campaign_lan_session.c` | a campaign map from a lobby with the bit is a campaign session at the host's campaign difficulty; without it, or on a map that is no campaign mission, it is none |
| `games/warcraft-3/game/tests/t_shared_chat.c` | a line the guest types names the guest in the player's colour; the host's names the player |
| `games/warcraft-3/game/tests/t_shared_views.c` | each machine selects on its own (the snapshot's selection circle included), pans its own camera, a script's camera reaches every machine (a camera shake moves no one's view), and the frame's camera pass runs each machine's camera |
| `games/warcraft-3/game/tests/t_shared_cinematic_skip.c` | the guest's Escape and `cancel` leave the cinematic running and the host's skips it; the hint reaches the guest's machine alone in the frame's view pass (the host's layer goes without it), stays for 6.7 s and is rewritten away after; a seat one machine plays skips as before |
| `python3 tools/lan_pair.py --guest native --coop-campaign` | Human01 on LAN: the guest joins Share Units, the guest's Escape leaves the intro running (`status` says `ui=cinematic`, a screenshot from each shows the hint on the guest's alone) and the host's skips it, each machine orders one of the player's units and both move, each pans elsewhere and `status` from each shows its own camera and selection, each says a line (named by who typed it), screenshots from both, with `--rejoin` the guest's game is killed, the host plays on, and the restarted guest rejoins from the LAN list and orders a unit again, then the host changes level to Human02 (`map`), both begin on one player and the guest's order moves a unit there, screenshots from both, then the guest leaves and the host plays on; with `--from-campaign` (Reign of Chaos) the host opens the lobby from the campaign screen and `status` shows the mission is a campaign session; with `--ally-plans` each machine is shown the other's pointer, order and selection under the other's name ([Ally Plans](ally-plans.md#tests)) |
