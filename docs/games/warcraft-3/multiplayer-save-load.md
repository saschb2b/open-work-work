# Saving and loading a multiplayer game

Retail 1.29.2 lets the players of a LAN game save it and load it into a new lobby. Open Work Work saves a LAN game
as 1.29.2 does (issue [#554](https://github.com/saschb2b/open-work-work/issues/554) part 2), the host's save on every
machine and a guest's on the guest's; loading one into a lobby is still to come. Pausing a LAN game is done:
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
| The lobby a save makes | the saved rows, every popup locked: the host's own row, the other saved player's row "Open" |
| On the LAN list | "Local Game (ahosty) (1/2)", no tag |
| Start with a saved player missing | allowed: the countdown runs, the save loads, the missing player "has left the game." (the host won the melee at once) |

Not measured: a guest joining a loaded game's lobby. Under Wine the guest joined and left at once every time ("aguesty
has joined the game. / aguesty has left the game." in the host's lobby), also with the host's save file copied over its
own. Whether the guest's own copy matters, how a row is matched to a player (by name?) and whether pause timeouts
survive a load are open.

## What Open Work Work does

| What | Where |
|---|---|
| Save Game enabled for a player or a referee who has not saved yet, disabled for an observer; Load Game disabled | `G_MultiplayerSaveAllowed` (`games/warcraft-3/game/g_mp_save.c`), `MenuConfigureMainSaveLoad` (`game/hud/hud_menu.c`) |
| The panel lists the multiplayer saves' folder alone, with an empty name and Delete disabled; the game runs on | `MenuSaveStorage`, `MenuSelectSavePanel` (`hud_menu.c`); `GAME_CATALOG_MULTIPLAYER_SAVES`, `GAME_STORAGE_MULTIPLAYER_SAVE` (`common/game_storage.h`) |
| `menu_save_named` marks the saver in `level.mp_save.saved`, shows every connected client the box and dims every world (`ps.cinefade`, the pause's 0.6), then asks the engine for `SESSION_SAVE_MULTIPLAYER` | `G_MultiplayerSave` (`g_mp_save.c`) |
| The box: `GameSaveSplashDialog.fdf`, centred 0.1 above the screen's centre, its unanchored `DialogBackdrop` pinned to the dialog, white text for the saver, green (0,255,0) for the others; window `BZ_WC3_WINDOW_SAVE_SPLASH` | `UI_ShowSaveSplash`, `UI_HideSaveSplash` (`game/hud/hud_save_splash.c`) |
| The box comes down at the second frame after the save (the first carries it to every client) or when a pause starts | `G_RunSaveSplash` (from `G_RunFrame`), `G_EndSaveSplash` (from `G_PauseSet`) |
| No "Game saved." line after it, on any screen (single player keeps its confirmation) | `G_NotifySaveCommitted` (`g_events.c`) |
| The engine writes `<save dir>/multiplayer/<name>.sav` with the game's save alone: no local control groups, no campaign zone storage | `SV_SaveNamed(name, true)` (`server/sv_init.c`), `FS_MultiplayerSavePath` (`common/common.c`) |
| Once written, the host's save goes to every other connected machine, observers' too, and a guest's to that guest's machine, then leaves the host's folder | `G_MultiplayerSaveWritten` (`g_mp_save.c`, from `G_NotifySaveCommitted`), `gi.SendStorage`, `gi.EditStorage` |

`level.mp_save` lives in `level_locals_t` and is not saved: each map starts with nobody having saved, and a loaded game
lets every player save again (1.29.2 not measured). A quick save (`menu_save_quick`) works in single player only.

### Copies on the other machines

The game's state lives on the host's server, so the host writes every save, a guest's too, and then sends it where
1.29.2 had it (protocol 52, [network](../../architecture/network.md#save-transfer-protocol-52)):

1. `G_MultiplayerSave` notes the name each player number asked for (`level.mp_save.asked`). When the engine reports
   the save written (`GAME_CHECKPOINT_SAVE_COMMITTED`), `G_MultiplayerSaveWritten` picks the clients: every
   connected one for the host's own player (`gi.ClientIsLocal`), the saver alone for a guest. A save no player
   asked for, such as the console's, stays where it was written.
2. `SV_SendStorage` (`server/sv_savexfer.c`) reads the file whole into memory once, keeps it as each client's offer
   and puts `svc_save_offer` on that client's reliable stream. The client on the host's own machine is skipped: the
   file is already there. A newer offer replaces one not yet fetched (logged).
3. For a guest's save the game then deletes the host's copy (`GAME_STORAGE_REMOVE`); the offer holds the bytes.
4. The client (`CL_ParseSaveOffer`, `client/cl_mapxfer.c`) checks the name and asks with `getsave`; the host answers
   only a connected client at the offer's address, with `savedata` pieces in the map transfer's window and pace
   (`SV_XferSend`, `NET_MapXferPace`), and an empty piece when it has nothing for it. The client writes
   `<save dir>/multiplayer/<name>.sav.part` (`FS_CreatePartFile`), checks the CRC-32, renames it into place
   (`FS_ClosePartFile`) and sends `saveready <crc32>`, which frees the offer. A dropped client's offer goes with it
   (`SV_StorageTransferDrop`). A replay records the offer and ignores it.

A Lost Temple save at the game's start is about 39 MB here (retail's was 1.4 MB), so a copy takes about as long as a
map that size; the game runs on meanwhile.

Tests: `wc3_mp_save.*` (`games/warcraft-3/game/tests/t_mp_save.c`, the routing in
`the_hosts_save_goes_to_every_machine_and_a_guests_to_its_own`), `server_save_transfer.*`
(`games/warcraft-3/tests/test_server_save_transfer.c`: a save reaching a guest byte for byte through the real
entry points, the offer outliving the host's copy, a dropped guest's offer) and
`server_session.multiplayer_save_writes_its_own_folder` (`server/sv_init.c`). Two game processes:
`tools/lan_pair.py --guest native --save` checks the host's file, the guest's copy byte for byte and that the guest's
own save lands on its machine alone, and keeps a burst of screenshots from each instance, `<name>-saving-<n>.jpg`, a
client frame apart (the box lasts about one 100 ms server frame).

Not done:

- Whether 1.29.2 wrote the host's save on an observer's machine was not measured; here an observer gets it too.
- A save while a pause holds shows no box: no frame runs then to take it down (`TODO` in `G_MultiplayerSave`); what
  1.29.2 shows then was not measured.
- 1.29.2 showed the box as long as its synchronous save took; here it stays for one server frame.

## How to measure it again

Two retail instances on one machine, each with its own Wine prefix, network namespace and Xvfb display (the method in
[lobby picks](../../architecture/lobby-picks.md#what-retail-does)): both enter Local Area Network, the host creates a
game, the guest joins, the host starts. In game: Menu (F10), then Save Game, a name, Save. After the game: the LAN screen's Load Game.
