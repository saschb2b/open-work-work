# Replays

Every game the server runs is recorded to `<home>/replays/LastReplay.owr` (issue #552). This page is the recorder,
the file format, how a viewer seeks, the client's playback and the main menu's replay list. Retail `.w3g` replays are a different thing (a log of player commands
replayed through a deterministic simulation) and are not read.

## What is recorded

Quake 2 recorded demos from what the server sent to one client. Open Work Work does the same on the server, for
every player who plays from a client, and adds a second view:

- **Events**: everything that player's client receives except its snapshots (HUD layouts, fog of war, sounds,
  configstrings, chat, cinematic and UI messages). A netchan tap (`netchan.tap`, called by `Netchan_BuildPacket` in
  `common/net.c`) hands the recorder each reliable batch and each unreliable message as it goes on the wire; the
  snapshot at the end of the unreliable message is cut off (`client_t.queued_frame` marks where
  `SV_QueueFrameWithDatagram` wrote it).
- **Snapshots, twice**: the recorder builds the player's snapshot again for the file through two recorder clients
  (`client_t` the server never sends to): one with the player's own vision (`REPLAY_VIEW_FOG`) and one with full
  vision (`REPLAY_VIEW_FULL`, `client_t.full_vision`, which asks the game's `CanSeeEntity` for
  `BZ_REPLAY_OBSERVER` = `MAX_PLAYERS`). Each view deltas against its own previous snapshot, never against what a
  lossy link acknowledged, and every `BZ_REPLAY_KEYFRAME_MSEC` (10 s of game time) both are written in full.

The game datagram inside each snapshot (blight, terrain masks, weather) is the bytes the player's client got that
frame, kept by `SV_ReplayDatagram`: `ge->WriteClientDatagram` changes per-player state (dirty rows, sweep cursors), so
it runs once per client and frame and the recorder must not call it again.

Who is recorded: the players whose clients are in the game on the machine that runs the server. A LAN host records
every human player; a LAN guest records nothing (its game runs on the host). AI players have no client and so no
perspective; full vision shows their units.

## Lifecycle

| Where | What |
|---|---|
| `SV_Map` (`server/sv_init.c`), after `sv.state = ss_game` | `SV_ReplayArm`: every game, loaded saves included, is armed unless `sv_replay 0` |
| `SV_SendClientMessages` (`server/sv_main.c`), at its end | `SV_ReplayFrame`: taps every connected client; on a new server frame writes a TICK and both views of every playing perspective |
| first data a spawned client is sent | the file opens (`LastReplay.owr.part`) with the signon, and that client's perspective begins (BEGIN) |
| `SV_DropClientNotify` | `SV_ReplayDropClient`: the perspective ends before `svc_disconnect` |
| `SV_Map` (next map) and `SV_Shutdown` | `SV_ReplayStop`: the header is completed and `.part` renamed to `LastReplay.owr`; with `sv_replay_autosave 1` (Options, Automatically Save Replays) it is also copied to `<YYYY-MM-DD HH.MM.SS> <map>.owr`, the game's start in local time and the map's file name without its folder and extension, which the next game does not replace |

A player who rejoins keeps the perspective of their player number; their new BEGIN starts it again. Everything runs
on the server thread ([threads](threads.md)); the reader (`Replay_ReadHeader`) uses only stack buffers, so the menu
can list replays while a game records.

## The file

`common/replay.h` holds the format; `BZ_REPLAY_VERSION` (1) is bumped whenever it changes, and a file of another
version, or one recorded with another `BZ_PROTOCOL_VERSION`, is refused with the reason on stderr, never misread.

| Part | Layout |
|---|---|
| Header | `BZ_REPLAY_HEADER_SIZE` (8192) bytes, written at the start and rewritten at the end: magic `OWRP`, version, protocol, flags (`REPLAY_FLAG_COMPLETE`), start and duration (game ms), ticks, date (Unix time, two longs), map path, lobby map name, the lobby's players (type, race, team, color, map player, name) and the perspectives (player number, name). `MSG_Write*` encoding, zero padded |
| Records | one raw-deflate stream (zlib, no wrapper): records of an 8-byte head (type, perspective, view, pad, uint32 size) and the payload |

| Record | Payload |
|---|---|
| `SIGNON` | what a connecting client gets at the start: configstrings, the loading screen (`svc_loading_screen` chunks of `sv.loading`; a client registers the map only under it) and entity baselines (`svc_spawnbaseline`) |
| `TICK` | `{sv.time, sv.framenum}`; every record after it has that game time |
| `BEGIN` | every configstring when a perspective begins (more of them follow as `EVENTS` when they exceed half a message) |
| `EVENTS` | what the perspective's client received, its snapshot cut out |
| `FRAME` / `KEYFRAME` | one view's `svc_frame` + game datagram + `svc_playerinfo` + `svc_packetentities`; a keyframe's base is -1 |

The stream is flushed (`Z_SYNC_FLUSH`) after every keyframe, so a game that crashes leaves a `.part` that loads up to
its last keyframe: the loader accepts a stream without its end and takes the length from the records.

## Seeking

`Replay_Load` inflates the whole file and indexes its records. `Replay_Seek(rp, perspective, view, time, visit)`
calls `visit` with what a cleared client parses to show that view at that time, in order: the signon records, the
perspective's latest BEGIN, its events up to the view's latest keyframe (snapshots before it skipped), the keyframe,
then events and that view's snapshots up to `time`. `Replay_Advance` continues from the returned cursor for playback.
Nothing is simulated, so a seek costs at most one keyframe interval of snapshots.

Known limits of a seek, both from what the client was sent:

- Blight and terrain-mask datagrams are incremental (dirty rows plus a sweep); after a seek they converge as the
  sweep comes round, not at once.
- Full vision builds snapshots with the perspective's `CustomizeEntity`, so what that player could never see
  (enemy invisible units) stays hidden there too.

## Playback

`client/cl_replay.c` plays a replay as Quake 2 played a demo: the client is "connected" to nothing (`cls.state`
moves as in a game, `CL_ReplayActive()` is true) and `CL_ReplayFrame`, called in `CL_FramePrepare` after
`CL_ReadPackets`, hands the records of the watched perspective and view up to the replay clock to
`CL_ParseServerMessage`.

| Step | What happens |
|---|---|
| `replay [file]` (`CL_ReplayStart`) | a name in `<home>/replays` or a path, `LastReplay.owr` without one; refused during a game. `CL_ClearState`, then only the SIGNON records: `CS_WORLD` starts the loading screen, the recorded loading screen lets `CL_PrepRefresh` load the map, and playback sets `cl.precache_ready` (a server's signon ends with a "precache" the recording starts after) |
| map loaded (`cl.refresh_prepped`) | the first perspective is shown from its BEGIN (`CL_ReplayShow`); its first snapshot makes the client active as in a game |
| every frame | the replay clock advances by the frame's milliseconds times the speed (0.5x carries half milliseconds), and `cl.time` is set to it, so snapshots interpolate towards it at any speed; at the end it stops, paused |
| seek, other player, fog/full (`CL_ReplayShow`) | `CL_ReplayReset` clears what records rebuild (HUD layers but the loading one, windows, fog planes, minimap pings, temp entities, music, sounds, frame history, every configstring that is not an asset registration) and `Replay_Seek` applies the records again with `cl_replay.seeking` set, so `CL_ParseSound` plays nothing; a player who joined later is shown from their BEGIN |
| what the client sends | `CL_SendCmd` clears the message and the reliable stream: orders, `begin`, sound receipts and chat go nowhere; `CL_SendDisconnect` sends nothing |
| full vision | `CL_ReplayViewFlags` adds `RDF_NOFOG` and `RDF_NOFOGMASK` to the view, so neither the world nor the minimap draws fog |

`client/cl_replay_bar.c` draws the controls below the HUD's top bar (`CL_ReplayDraw` after the HUD in
`SCR_DrawScreenField`) and takes every input first (`CL_ReplayInputEvent` in `CL_InputEvents`), so the HUD, the
world and the camera never see a click or a key: watching is read-only and the camera is the watched player's. The
console still opens.

| Control | Bar | Key | Command |
|---|---|---|---|
| Pause, play | Pause / Play | Space | `replay_pause` |
| Jump back, ahead 10 s | `<<`, `>>` | Left, Right | `replay_skip -10`, `replay_skip 10` |
| Speed 0.5x, 1x, 2x, 4x, 8x | `-`, `+` | `-`, `+` | `replay_speed -1`, `replay_speed 1` |
| Seek | click or drag the seek bar (seeks on release) | Home: the start | `replay_seek <seconds>` |
| Player watched | their name (next player) | Tab, 1..9 | `replay_view <n>` |
| Their fog or full vision | Their fog / Full vision | V | `replay_view <n> full` |
| Leave | | Escape | `disconnect` |

A seek applies every event of the perspective from its BEGIN (only snapshots are skipped up to the keyframe), so it
costs more the later the time sought; HUD state has no keyframes of its own yet.

## The replay list

Single Player's View Replay button (`menu_view_replay`) opens retail's `ViewReplayScreen.fdf`
(`games/warcraft-3/menu/screens/view_replay.c`, bound through `generated/view_replay_screen.h`). The glue sprite
layers have no View Replay pose; the screen takes `BattlenetCustom`'s, which LAN Join uses, since
`LocalMultiplayerJoin.fdf` anchors its list and map pane where `ViewReplayScreen.fdf` does (Custom Game's pose puts
its right panel too far right for the pane). The menu reads no file itself: two `menuImport_t` entries do it in the
client.

| Import | Client | What |
|---|---|---|
| `ListReplays` | `CL_ReplayList` | `FS_ListUserFiles("replays", ".owr")`: base names, newest first by modification time, as `FS_ListSaves` lists saves |
| `ReadReplay` | `CL_ReplayReadHeader` | `Replay_ReadHeader` of `<home>/replays/<name>.owr`; a name with a folder or `..` is refused |

| Frame | Filled with |
|---|---|
| `FileListFrame` | a `MapListBox` clone of the names; click selects (`menu_replay_select <n>`), double click watches |
| `MapInfoPaneContainer` | a `MapInfoPane` clone of the header's map, read as the lobby reads it (`LAN_ParseMapInfo`); a map not on this computer shows the header's map name and `UNKNOWNMAP_DESCRIPTION` |
| `NumPlayersLabel` / `Value` | the header's player count; two copies below carry `COLON_GAME_TIME` (the length) and `COLON_GAME_CREATION_TIME` (the header's date, local time), then one line per player: name, race, team (`TEAM_FORMAT`, as the lobby) |
| OK | `menu_replay_watch`: `replay "<name>"`, then the [playback](#playback) above; disabled for a replay of another format version, whose rows stay empty and whose pane says `REPLAY_CONFIRM` ("Incompatible Replay!") |
| Cancel | back to Single Player |

Leaving a replay returns to the main menu, as leaving a game does.

## Tests

`games/warcraft-3/tests/test_client_replay.c` (`tools/oww.py test core 'replay_playback.*'`) writes a replay of two
players as the recorder does and plays it through the real parser: the first player from the start, speeds and the
end, a seek back that clears a configstring set later and plays no sound, full vision, and a player who joined late;
also that the menu's imports list the replays folder and read a header by name only.

`games/warcraft-3/tests/test_menu_view_replay.c` (`tools/oww.py test menu 'menu_view_replay.*'`) opens the View Replay
screen from Single Player with two replays, checks the rows of the selected one, OK and double click, and that a
replay of another version cannot be watched. `test_replay_list.c` (`test commands 'replay_list.*'`) checks
`FS_ListUserFiles`; `test_server_replay_autosave.c` (`test server-net 'server_replay_autosave.*'`) records a game with
and without Automatically Save Replays.

`games/warcraft-3/tests/test_server_replay.c` (`tools/oww.py test server-net 'server_replay.*'`) runs a game through
`SV_Frame` with one loopback client, decodes the client's own stream alongside, and checks that seeks forward, back
and forward again decode to what the client held then, that playing on from a seek matches, that the full view shows
what fog hid, that a `.part` cut off after a keyframe still loads, and that another format version is refused.
