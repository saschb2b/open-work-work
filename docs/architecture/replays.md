# Replays

Every game the server runs is recorded to `<home>/replays/LastReplay.owr` (issue #552). This page is the recorder,
the file format and how a viewer seeks. Retail `.w3g` replays are a different thing (a log of player commands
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
| `SV_Map` (next map) and `SV_Shutdown` | `SV_ReplayStop`: the header is completed and `.part` renamed to `LastReplay.owr` |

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

## Tests

`games/warcraft-3/tests/test_server_replay.c` (`tools/oww.py test server-net 'server_replay.*'`) runs a game through
`SV_Frame` with one loopback client, decodes the client's own stream alongside, and checks that seeks forward, back
and forward again decode to what the client held then, that playing on from a seek matches, that the full view shows
what fog hid, that a `.part` cut off after a keyframe still loads, and that another format version is refused.
