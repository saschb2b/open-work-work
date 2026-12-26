# Saving and loading a multiplayer game

Retail 1.29.2 lets the players of a LAN game save it and load it into a new lobby. Open Work Work saves a LAN game
as 1.29.2 does (issue [#554](https://github.com/saschb2b/open-work-work/issues/554) part 2), the host's save on every
machine and a guest's on the guest's, and loads one into a new LAN lobby (part 3,
[Loading into a lobby](#loading-into-a-lobby)). Pausing a LAN game is done:
[Multiplayer pause](pause-and-modal-ui.md#multiplayer-pause).

## What 1.29.2 does

Measured 2026-12-13 with two 1.29.2 instances under Wine (host "ahosty", guest "aguesty", Booty Bay, no computers).

| What | 1.29.2 |
|---|---|
| Save Game in the game menu | enabled for every player (host and guest); a referee's too; an observer's disabled |
| The Save panel | lists only multiplayer saves (empty at first), an empty name box; the game runs on while it is open |
| Saving | every screen dims for a moment under a "Saving Game..." box (`SAVING_GAME`): white text for the saver, green for the others; no "Game saved." line follows |
| The file | `<user>/Saved Games/Warcraft III/Multiplayer/<name>.w3z` |
| Where it lands | the host's save was written on both machines (1380113 and 1377777 bytes); a guest's save only on the guest's |
| How often | after one save that player's Save Game stayed disabled (still four minutes later) |
| Load Game in the game menu | disabled in a multiplayer game |
| Load on the LAN screen | "Load Game" beside Create Game opens "Load Multiplayer Saved Game" (`LOAD_MULTIPLAYER_SAVED_GAME`): the saves with their map's preview, Load Game and Back |
| The lobby a save makes | the saved rows, every popup locked: the host's own row, the other saved player's row "Open"; each race as it was picked ("Random" for both, whose races had been drawn) |
| On the LAN list | "Local Game (ahosty) (1/2)", no tag |
| Start with a saved player missing | allowed: the countdown runs, the save loads, the missing player "has left the game." (the host won the melee at once) |

After a load (measured 2026-12-13 with `tools/oww.py retail --lan`, #884; the host paused once and then saved, then
loaded that save and started without the guest):

| What | 1.29.2 |
|---|---|
| Pause timeouts | counted afresh: the host's first pause after the load showed "<2 timeouts remaining>" again, as its first pause before the save had |
| Save Game | enabled again for the host, who had saved once before the load |

A guest without its own copy of the save is refused: a box says that the game needs a saved game file that could not be
found, and the host's lobby hears nothing of it (2026-12-24).

Not measurable here: how 1.29.2 matches a joining player to a saved row. Under Wine a guest that has the save starts
into the lobby and leaves at once every time ("aguest has joined the game. / aguest has left the game." in the host's
lobby): with its own copy (written when the host saved, 2.4 KB bigger than the host's), with the host's copy, and with
the same player name as its saved row, on 2026-12-13 and again on 2026-12-24. Only two copies on Windows could tell.
Ours seats a player by name and needs no copy on the guest ([Loading into a lobby](#loading-into-a-lobby)).

## What Open Work Work does

| What | Where |
|---|---|
| Save Game enabled for a player or a referee who has not saved yet, disabled for an observer; Load Game disabled | `G_MultiplayerSaveAllowed` (`games/warcraft-3/game/session/g_mp_save.c`), `MenuConfigureMainSaveLoad` (`game/hud/hud_menu.c`) |
| The panel lists the multiplayer saves' folder alone, with an empty name and Delete disabled; the game runs on | `MenuSaveStorage`, `MenuSelectSavePanel` (`hud_menu.c`); `GAME_CATALOG_MULTIPLAYER_SAVES`, `GAME_STORAGE_MULTIPLAYER_SAVE` (`common/game_storage.h`) |
| `menu_save_named` marks the saver in `level.mp_save.saved`, shows every connected client the box and dims every world (`ps.cinefade`, the pause's 0.6), then asks the engine for `SESSION_SAVE_MULTIPLAYER` | `G_MultiplayerSave` (`session/g_mp_save.c`) |
| The box: `GameSaveSplashDialog.fdf`, centred 0.1 above the screen's centre, its unanchored `DialogBackdrop` pinned to the dialog, white text for the saver, green (0,255,0) for the others; window `BZ_WC3_WINDOW_SAVE_SPLASH` | `UI_ShowSaveSplash`, `UI_HideSaveSplash` (`game/hud/hud_save_splash.c`) |
| The box comes down at the second frame after the save (the first carries it to every client) or when a pause starts | `G_RunSaveSplash` (from `G_RunFrame`), `G_EndSaveSplash` (from `G_PauseSet`) |
| No "Game saved." line after it, on any screen (single player keeps its confirmation) | `G_NotifySaveCommitted` (`g_events.c`) |
| The engine writes `<save dir>/multiplayer/<name>.sav` with the game's save alone: no local control groups, no campaign zone storage | `SV_SaveNamed(name, true)` (`server/sv_init.c`), `FS_MultiplayerSavePath` (`common/common.c`) |
| Once written, the host's save goes to every other connected machine, observers' too, and a guest's to that guest's machine, then leaves the host's folder | `G_MultiplayerSaveWritten` (`session/g_mp_save.c`, from `G_NotifySaveCommitted`), `gi.SendStorage`, `gi.EditStorage` |

`level.mp_save` lives in `level_locals_t` and is not saved: each map starts with nobody having saved, and a loaded game
lets every player save again, as 1.29.2's does. A quick save (`menu_save_quick`) works in single player only.

### Copies on the other machines

The game's state lives on the host's server, so the host writes every save, a guest's too, and then sends it where
1.29.2 had it (protocol 52, [network](../../architecture/network.md#save-transfer-protocol-52)):

1. `G_MultiplayerSave` notes the name each player number asked for (`level.mp_save.asked`). When the engine reports
   the save written (`GAME_CHECKPOINT_SAVE_COMMITTED`), `G_MultiplayerSaveWritten` picks the clients: every
   connected one for the host's own player (`gi.ClientIsLocal`), the saver alone for a guest. A save no player
   asked for, such as the console's, stays where it was written.
2. `SV_SendStorage` (`server/sv_savexfer.c`) reads the file whole into memory once, packs it once for all of them
   (zlib level 1, since protocol 83), keeps the packed bytes as each client's offer and puts `svc_save_offer` on that
   client's reliable stream. The client on the host's own machine is skipped: the file is already there. A newer offer
   replaces one not yet fetched (logged).
3. For a guest's save the game then deletes the host's copy (`GAME_STORAGE_REMOVE`); the offer holds the bytes.
4. The client (`CL_ParseSaveOffer`, `client/cl_mapxfer.c`) checks the name and asks with `getsave`; the host answers
   only a connected client at the offer's address, with `savedata` pieces in the map transfer's window and pace
   (`SV_XferSend`, `NET_MapXferPace`), and an empty piece when it has nothing for it. The client unpacks each piece
   into `<save dir>/multiplayer/<name>.sav.part` (`FS_CreatePartFile`), checks the CRC-32, renames it into place
   (`FS_ClosePartFile`) and sends `saveready <crc32>`, which frees the offer. A dropped client's offer goes with it
   (`SV_StorageTransferDrop`). A replay records the offer and ignores it.

A Lost Temple save is about 5 MB here (retail's was 1.4 MB; [sizes](automatic-saves.md#what-a-save-costs)) and crosses the
network as 0.8 MB, in under a second between two programs on one machine; the game runs on meanwhile. Before save version
356 it was 42 MB, which before protocol 83 crossed as they were and took 38 s there. The hitch and load times of those
larger saves are in [host transfer](../../architecture/host-migration.md#saves), with the size and time of compressed
ones.

Tests: `wc3_mp_save.*` (`games/warcraft-3/game/tests/t_mp_save.c`, the routing in
`the_hosts_save_goes_to_every_machine_and_a_guests_to_its_own`), `server_save_transfer.*`
(`games/warcraft-3/tests/test_server_save_transfer.c`: a save reaching a guest byte for byte through the real
entry points, packed bytes that are damaged or unpack to more than the offer said, the offer outliving the host's copy,
a dropped guest's offer) and
`server_session.multiplayer_save_writes_its_own_folder` (`server/sv_init.c`). Two game processes:
`tools/lan_pair.py --guest native --save` checks the host's file, the guest's copy byte for byte and that the guest's
own save lands on its machine alone, and keeps a burst of screenshots from each instance, `<name>-saving-<n>.jpg`, a
client frame apart (the box lasts about one 100 ms server frame).

Not done:

- Whether 1.29.2 wrote the host's save on an observer's machine was not measured; here an observer gets it too.
- A save while a pause holds shows no box: no frame runs then to take it down (`TODO` in `G_MultiplayerSave`); what
  1.29.2 shows then was not measured.
- 1.29.2 showed the box as long as its synchronous save took; here it stays for one server frame.

## Host Keeps Saves

Beyond 1.29.2 (#2209, from the fog-leak audit, [fog leaks](../../architecture/fog-leaks.md)): a save is the whole world,
so a guest who saves, or who receives the host's copy, can read every unit through fog. The host may check **Host Keeps
Saves** in Advanced Options for a LAN game; it is off by default, which keeps 1.29.2's copies exactly.

| What | With the option | Where |
|---|---|---|
| The checkbox | Open Work Work's own, a copy of the Random Hero row under Visibility; LAN only (single player's custom game greys it out); publishes `WC3_MAP_HOST_SAVES` (bit 24 of the options word, past 1.29.2's map flags) | `AdvancedOptions_AddSaves` (`menu/screens/advanced_options.c`), `common/game_options.h` |
| Save Game | enabled for the host alone; a guest's and a referee's stay disabled | `G_MultiplayerSaveAllowed` (`session/g_mp_save.c`) |
| The host's save | written on the host's machine only: no `svc_save_offer` to anyone | `G_MultiplayerSaveWritten` |
| The "Saving Game..." box | still on every screen, green on the guests': everyone sees that the game was saved | `G_MultiplayerSave` |
| When the host leaves or is lost | the game ends for everybody: no guest gets the copy that a [host transfer](../../architecture/host-migration.md) needs | `G_CanHost` (`session/g_host_transfer.c`) |
| Load | unchanged: the host's server always loaded its own copy. The option rides in the save's lobby options and `level.setup.map_flags`, so a game loaded from such a save keeps it | `saveHeader_t.lobby_options`, `GameSetup_Options` |

Why these choices (the game-design skill, `references/interface/guidance-and-feedback.md`, error prevention): a guest's
Save panel lists the guest's own folder, so a Save Game that wrote only on the host would be a button whose result the
guest never sees; it is disabled instead. The box stays, an honest signal that a save happened. Guests see Host Keeps
Saves in the [lobby summary](lobby-options.md#data-flow) whenever the host enables it, even with all other defaults.
No wire or save format changed: the bit travels in the options word that `svc_lobby_setup`, the LAN reply and the save
header already carry. Tests: `wc3_host_saves.*` (`games/warcraft-3/game/tests/t_host_saves.c`), `menu_host_saves.*`
(`games/warcraft-3/tests/test_menu_host_saves.c`).

## Loading into a lobby

The LAN screen's Load Game makes a lobby from a save; its Start loads the save instead of the map.

| What | Where |
|---|---|
| Each multiplayer save's header holds its players as fixed lobby rows (map player, Human or Computer, the race picked in the lobby, Random for a drawn one, team or the observers' team, colour, AI level, handicap, name) and the lobby's options: the players a map uses (an empty slot was made type none at the start) and every watcher | `G_MultiplayerSaveRows` (`session/g_mp_save.c`), `saveHeader_t.lobby` (`g_save.c`, save version 200) |
| The engine reads them without loading the game: `game_export.GetSaveLobby` into a `saveLobby_t` (`common/shared.h`) | `G_GetSaveLobby` (`g_save.c`), `SV_ReadMultiplayerSave` (`server/sv_lobby_load.c`) |
| Load Game (`LoadButton`) opens `LocalMultiplayerLoad.fdf`: the saves' folder in its file list, newest first, and the selected save's map in the map pane; Load Game, Return or a double click hosts the lobby, Back returns. A save whose map is not on this computer cannot be loaded (retail's "map not found" text) | `screens/lan_load.c` (`menu_lan_load`, `menu_lan_load_select`, `menu_lan_load_ok`), `mi.ListMultiplayerSaves`, `mi.ReadMultiplayerSave` |
| The host's lobby is on the save's map with the save's rows and options: the host in the saved player of its own name, else the first saved player; each other saved player's row Open, a computer still a computer; every popup locked, the host's name popups too | `GameSetup_SetLoad`, `GameSetup_PopulateSavedSlots`, `GameSetup_SlotPicks` (`screens/game_setup.c`) |
| The host publishes the lobby as any other, picks all zero, then `lobby_load "<name>"`; the server checks that the save is a game on the lobby's map and keeps its name (`lobbyState_t.load`, server only: guests get the rows as any lobby's) | `GameSetup_PublishLobby`, `SV_LobbyLoad` (`server/sv_lobby_load.c`) |
| A guest joins through the LAN list into the first Open row, its saved player's when one is open; the server maps a client to its game player by player number, so it plays the units of that row | `SV_LobbyAssignClient` (`server/sv_lobby.c`) |
| At the countdown's end the server queues `mpload "<name>"` in place of `map`: the loading screen of the save's map, `SV_Map` with the lobby's players, the game read from the save, `GAME_CHECKPOINT_USER_RESTORED` (the map's game-loaded triggers) | `SV_LobbyCountdownFrame` (`server/sv_lobby_countdown.c`), `Com_LoadMultiplayerGame_f` (`common/common.c`), `SV_LoadMultiplayerGame` (`server/sv_init.c`) |
| A saved player whose row is still Open at Start leaves at the first frame: "has left the game.", the map's leave triggers, and the player is no longer connected (it was saved connected) | `SV_LobbyLoadGone`, `SV_LoadedPlayersGone` (from `SV_RunGameFrame`), `G_PlayerConnection` (`g_main.c`) |

Tests: `wc3_mp_load.*` (`games/warcraft-3/game/tests/t_mp_load.c`: the rows a save keeps, a gone player
disconnected), `server_lobby_load.*` (`games/warcraft-3/tests/test_server_lobby_load.c`: the save must be of the lobby's
map, the countdown loads it, the gone players leave before the first frame runs), `menu_lan_load.*`
(`games/warcraft-3/tests/test_menu_lan_load.c`: the list, a missing map, the fixed rows the host publishes, a later
lobby being a new game) and `commands.mpload_loads_a_multiplayer_save_on_its_map`. Two game processes:
`tools/lan_pair.py --guest native --load` saves, sends both back to the main menu, loads the host's save into a lobby,
joins the guest and starts it.

### What a load must not keep

Until v0.23.0 a loaded LAN game was dark on every screen until somebody paused and resumed it (seen with
`lan_pair.py --load` on 2026-12-25), and units could be missing from it: Lost Temple's Gold Mine at one start, seen with
the [host transfer](../../architecture/host-migration.md), which loads a copy of the running game the same way.

| What stayed | Why | Now |
|---|---|---|
| The dimmed world (`ps.cinefade`) | a multiplayer save is written under the "Saving Game..." box, and each client's `ps` is saved whole; the box and the pause that dim the world are not | `ReadClient` clears it |
| Removals queued by the map's start | a load runs the map's `main()` first. What that removes is freed at the first frame's end, by its slot and spawn time, and both fit the loaded game's unit in the slot: init units all have spawn time 0 | `ReadGame` forgets the queue (`G_ResetDeferredFrees`) |
| Units that a script had just removed | the save was written before the frame's queue had run, with the unit still in it | `WriteGameFile` runs the queue first |

Tests: `wc3_host_transfer.the_maps_start_takes_nothing_from_the_loaded_game`, `.a_copy_holds_nothing_that_was_removed`,
`.a_game_saved_in_a_pause_loads_undimmed` (`games/warcraft-3/game/tests/t_host_transfer.c`).

Not done, or not measurable in 1.29.2 under Wine:

- `lan_pair.py --load` used to fail at "both players spawned in the loaded game", because the loader refused a save
  once a unit the map's `main()` registered events on was gone
  ([#816](https://github.com/saschb2b/open-work-work/issues/816), fixed). Lost Temple and Divide and Conquer saves
  from 20 minutes into a game now load with one human player. The two-process run was not repeated.
- How 1.29.2 matches a joining guest to a saved row (by name, or the first open one) could not be measured: its guest
  left a loaded game's lobby at once every time. Here a guest takes the first Open row, which may be another saved
  player's.
- The guest's copy of the save plays no part here: the host's server loads its own.
- A loaded game lets each player save again and counts pause timeouts afresh, as 1.29.2 does (measured above):
  `level.mp_save` and the pause state are not saved.

## How to measure it again

`tools/oww.py retail --lan --fullscreen --driver CMD` runs the two instances, each with its own Wine prefix, network
namespace and Xvfb ([measuring retail](../../retail-measurement.md)): both enter Local Area Network, the host creates a
game, the guest joins, the host starts. In game: Menu (F10), then Save Game, a name, Save. After the game: the LAN screen's Load Game.
