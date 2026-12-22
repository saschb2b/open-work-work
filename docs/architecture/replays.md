# Replays

Every game the server runs is recorded to `<home>/replays/LastReplay.owr` (issue #552), and a LAN guest records its
own perspective of the game it joins (issue #637). This page is the recorders, the file format, how a viewer seeks,
the client's playback and the main menu's replay list. Retail `.w3g` replays are a different thing (a log of player commands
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
- **The views reuse the player's own snapshot** (#1269): building the player's snapshot fills a `snapshotMemo_t`
  (`server/sv_snapshot_memo.h`): the edicts it holds, each one's priority and its frame before off-screen scenery froze it;
  the customized states stay in `svs.client_entities`. `SV_BuildClientFrameFrom` builds the fog view from that list
  without asking `CanSeeEntity`, `IsSnapshotPriorityEntity` or `CustomizeEntity` again, and the full view asks
  `CustomizeEntity` only for what the player does not see. Each view still freezes scenery against its own previous
  snapshot, so the bytes are those of a build of its own (`test_server_replay_views.c` compares every snapshot record
  with one). A memo counts only in the send pass that built it (`svs.send_pass`), for the same entity, and while the
  ring still holds its states; a shared seat keeps none (each machine builds in its own view, the views at rest), and
  a computer's perspective has no client to take one from. On Divide and Conquer this took the recorder from 4.9 to
  2.0 ms of CPU a tick, from 42% of snapshot CPU to 23% (see [server tick](../games/warcraft-3/server-tick.md)). It relies on nothing between a client's
  snapshot and `SV_ReplayFrame` changing what snapshots show: other clients' builds and every `WriteClientDatagram`
  only read edicts and fog.

The game datagram inside each snapshot (blight, terrain masks, weather) is the bytes the player's client got that
frame, kept by `SV_ReplayDatagram`: `ge->WriteClientDatagram` changes per-player state (dirty rows, sweep cursors), so
it runs once per client and frame and the recorder must not call it again.

Who is recorded: the players whose clients are in the game on the machine that runs the server, and the lobby's
computer players ([below](#computer-players)). A LAN host records every human player; a LAN guest's client records its
own player ([below](#recording-on-a-guest)).

### Computer players

A computer player has no client, but the game keeps a player state and fog for it as for any player (WC3: every
player number has a game client, `MAX_CLIENTS` = `MAX_PLAYERS`). The recorder gives each computer slot of the lobby
(`replayPlayer_t.type` `LOBBY_SLOT_COMPUTER`) a perspective of its own (issue #638), flagged
`REPLAY_PERSPECTIVE_COMPUTER` in the header, begun at the recording's first frame (`SV_ReplayBeginComputers`):

| What | How |
|---|---|
| Snapshots | a recorder client on the game's entity of that player (`ge->ClientEntity`) builds them through `SV_BuildClientFrame`, the fog test (`CanSeeEntity`, `CustomizeEntity`) a client's snapshots go through; its fog view only, the clients' full views already show everything. The game datagram is asked for once a frame for it (`WriteClientDatagram`), since no client asks |
| Its fog | `ge->RecordPlayer(ent, true)` tells the game to send the entity what it sends a client about its world: WC3's whole fog plane, then each frame's changed rows (`G_FowRecordPlayer` sets `fowPlayerGrid_t.recorded`, which `G_FowSendDeltas` sends to as to a connected client, never faking `client_connected`); `RecordPlayer(ent, false)` when the recording ends |
| Events | what reaches the entity (`PF_Unicast`, which has no client for it, hands it to `SV_ReplayComputerEvents`), every multicast (`SV_Multicast`) and every configstring once all clients have it (`SV_QueuePendingConfigStrings`), so models registered later are known |
| Camera | the game's player state of that player: WC3 starts every player's camera on its start location, and only a map script moves a computer's |

In 1.29.2 at 1280×720, an Echo Isles probe gave the human two heroes and the computer one Footman. After
victory, loading `LastReplay.w3g` with `tools/oww.py retail` and choosing Computer (Normal) under Replay Vision
showed the console, fogged minimap, empty selection and 2 food instead of the human's 10 (#1722).

A computer has no `G_ClientBegin`. `G_RecordPlayer` sends its console and fog at recording start without
connecting it. The usual resource comparison sends changes while recorded. `SV_ReplayComputerEvents` keeps
the latest HUD messages per computer perspective for STATE because no connection slot owns them. Old files
without those events still show only the world. Client-only sounds and pings remain absent.
The viewer refuses its full vision (`Replay_HasView`), so Tab and 1..9 pass computers by while
full vision is shown. Campaign computers are not in a lobby and are not recorded.

It is on whenever the game is recorded (`sv_replay`, no option of its own): 1.29.2's replays let the viewer take any
player's vision, computers' included, so the computers' perspectives are parity, and the cost stays a local file's.
Measured 2026-12-13 on Lost Temple, 5 game minutes (`com_fast_forward`), an idle host and Normal computers, two runs
each:

| Computers | Before | After | Per computer |
|---|---|---|---|
| 1 | 1.44, 1.46 MB | 2.44, 2.72 MB | +1.0, +1.26 MB |
| 3 | 1.81, 1.79 MB | 5.09, 5.06 MB | +1.09, +1.09 MB |

About 0.2 MB a computer and game minute: a 40-minute game against three computers grows by about 26 MB, which the
host's copy to each LAN guest ([below](#the-hosts-copy-on-the-guest)) carries too. A computer's fog view compresses
worse than a client's two views together, whose fog and full snapshots share most of their entities.

### Recording on a guest

A guest's client (`client/cl_replay_record.c`) records what the host sent it, in the host's format, so the viewer
plays it: one perspective, its own fog view, no full view (`REPLAY_FLAG_GUEST`, which the viewer's Full vision then
refuses). The client is not told anything new and decodes nothing for it: `CL_ParseServerMessage` calls four hooks
(`CL_RecordMessage`, `CL_RecordCommand` before each command, `CL_RecordSnapshot` after `svc_packetentities`,
`CL_RecordMessageEnd`), and the recorder cuts the message at the command boundaries they give.

| What | How the guest records it |
|---|---|
| Events | every received message with its snapshot (`svc_frame` to the end of `svc_packetentities`) cut out, as the server's tap records them |
| Snapshots | written again after the parser applied them: the host deltas against the newest frame this client acknowledged, which a viewer that sought to a keyframe never decoded. Each is the client's entity table (`active_entities` and `modelless_entities`) and player state, delta against the last one written and in full every `BZ_REPLAY_KEYFRAME_MSEC`, with the game datagram's bytes as they came. A snapshot the parser discarded (its base no longer held) is not written, nor one without its player part, which ends the datagram. The recorder keeps its own copies of the player's texts and compares their words: the writer goes by a text's address alone, and a line that got the address of the one before was missing |
| Signon | built when the first snapshot opens the file: the client's configstrings, the signon's loading screen (kept, compressed, when `CL_ParseLoadingScreen` completes it) and every baseline the signon gave |
| Header | the last lobby setup's players (`Replay_LobbyPlayers`, as the host's), the map, one perspective: the player's number and `name` |

It runs when `sv_replay` is on, the option that controls the host's recorder, for a game on another machine
(not loopback, not a replay being watched). It starts with the first message after the map is loaded
(`cl.refresh_prepped`); what arrives before the first snapshot waits in memory until that snapshot opens
`LastReplay.owr.part`. It ends, and becomes `LastReplay.owr` with the autosaved copy in `Autosaved/Multiplayer`
(`sv_replay_autosave`), when:

- the host offers its replay (`svc_save_offer` of `GAME_STORAGE_REPLAY`): the host's recording ended with the score
  screen just sent, so the guest's ends there too and the score screen it shows offers OK only;
- the client leaves the game (`CL_ClearState`: a disconnect, a dropped link, a reconnect) or quits (`CL_Shutdown`).

A guest that rejoins starts a new recording, which replaces the first one's `LastReplay.owr` when it ends (the
autosaved copies keep both). The shared parts of both recorders, the file, its ticks, signon and configstring records
and closing it, are `common/replay_record.c` (`replayRecording_t`); the entity delta is `MSG_WritePacketEntities`,
which the server's snapshots use too.

### The host's copy on the guest

A LAN guest still ends up with the game's replay, as 1.29.2's guest wrote its own `LastReplay.w3g` (measured with
`tools/oww.py retail --lan`, #948): once the replay has ended with the score screen, the game sends the host's
`LastReplay.owr` to every player's machine (`G_SendScoreReplay` in `g_score_replay.c`, `gi.SendStorage` with
`GAME_STORAGE_REPLAY`), where it replaces that machine's `LastReplay.owr`. It goes as a multiplayer save does
([save transfer](network.md#save-transfer-protocol-52)): the guest fetches it while its score screen or end dialog shows.
The host's copy holds every player's view and full vision, so it replaces the guest's own recording, which its
offer has just closed; the guest's autosaved copy stays. A guest releases its offer with a matching `saveready` or a
disconnect.

The host's OK waits for guests that still fetch the replay, but for 2 seconds at most (`REPLAY_EXIT_WAIT_MS`,
`SV_ReplayTransferPending`): every screen is black meanwhile ([why](../games/warcraft-3/lan-game-end.md)). Then the host
logs `the game ends before NAME has the replay` and goes. A guest that is cut off keeps its own recording of the game.
`tools/lan_pair.py --guest native --replay` compares the two files and saves a named copy on the guest alone.

The host's copy comes into `LastReplay.owr.part` and replaces `LastReplay.owr` only once whole and matching the host's
CRC (`CL_XferPiece`, `FS_ClosePartFile`). So a host lost after a nonfinal piece, or a transfer that stalls, leaves the
guest's own recording of this game, closed at the offer, never the game before (#948): leaving drops the part
(`CL_MapTransferReset` in `CL_Disconnect`), a stall keeps the guest's file until the pieces come again, and the score
screen's Save Replay waits for the host's copy (`CL_ReceivedReplay`). Only the fixed name `LastReplay` is accepted
from the host (`CL_ParseSaveOffer`). Test: `server_replay_host_lost.*` in `test-server-net`, which loads the guest's
file after the cut and seeks it to its last event. 1.29.2's guest records its own file and has no such window; an
interrupted retail game was not measured (`tools/oww.py retail --lan` needs unprivileged user namespaces, which this
machine refuses).

## Lifecycle

| Where | What |
|---|---|
| `SV_Map` (`server/sv_init.c`), after `sv.state = ss_game` | `SV_ReplayArm`: every game, loaded saves included, is armed unless `sv_replay 0` |
| `SV_SendClientMessages` (`server/sv_main.c`), at its end | `SV_ReplayFrame`: taps every connected client; on a new server frame writes a TICK and both views of every playing perspective |
| first data a spawned client is sent | the file opens (`LastReplay.owr.part`) with the signon, and that client's perspective begins (BEGIN) |
| `SV_DropClientNotify` | `SV_ReplayDropClient`: the perspective ends before `svc_disconnect` |
| the score screen sent (`G_FlushScoreTransition`) | `gi.FinishReplay` (`SV_ReplayFinish`): each client's reliable data still queued, the score screen, is recorded, then `SV_ReplayStop` runs at once, so the replay is whole while the score screen shows and what the game sends after (Save Replay, its panel) is not in it; it answers whether this game's replay is `LastReplay.owr` |
| `SV_Map` (next map) and `SV_Shutdown` | `SV_ReplayStop`: the header is completed and `.part` renamed to `LastReplay.owr`; with `sv_replay_autosave 1` (Options, Automatically Save Replays) it is also copied to `Autosaved/Custom/Replay_YYYY_MM_DD_HHMM.owr`, or `Autosaved/Multiplayer/...` when the server opened the network port (a LAN game), named by the local time it is saved, which the next game does not replace ([measured in 1.29.2](#automatically-saved-replays-in-1292)) |

A player who rejoins keeps the perspective of their player number and starts it again with a new BEGIN.
The server records and compresses the game. A [disk worker](threads.md#replay-output) writes the compressed
blocks in order. `Replay_Close` drains it before updating the header. The menu can list replays independently
because `Replay_ReadHeader` uses only stack buffers.

## The file

`common/replay.h` holds the format; `BZ_REPLAY_VERSION` (4) is bumped whenever it changes, and a file of another
version, or one recorded with another `BZ_PROTOCOL_VERSION`, is refused with the reason on stderr, never misread.
Version 2 added `REPLAY_FLAG_GUEST`: a file may hold its perspective's fog view alone, which a version 1 viewer would
offer full vision of and show nothing. Version 3 added each perspective's flags (`REPLAY_PERSPECTIVE_COMPUTER`).
Version 4 added `STATE` records, where a seek starts ([Seeking](#seeking)).

| Part | Layout |
|---|---|
| Header | `BZ_REPLAY_HEADER_SIZE` (8192) bytes, written at the start and rewritten at the end: magic `OWRP`, version, protocol, flags (`REPLAY_FLAG_COMPLETE`, `REPLAY_FLAG_GUEST`), start and duration (game ms), ticks, date (Unix time, two longs), map path, lobby map name, the lobby's players (type, race, team, color, map player, name) and the perspectives (player number, flags, name). `MSG_Write*` encoding, zero padded |
| Records | one raw-deflate stream (zlib, no wrapper): records of an 8-byte head (type, perspective, view, pad, uint32 size) and the payload |

| Record | Payload |
|---|---|
| `SIGNON` | what a connecting client gets at the start: configstrings, the loading screen (`svc_loading_screen` chunks of `sv.loading`; a client registers the map only under it) and entity baselines (`svc_spawnbaseline`) |
| `TICK` | `{sv.time, sv.framenum}`; every record after it has that game time |
| `BEGIN` | every configstring when a perspective begins (more of them follow as `EVENTS` when they exceed half a message) |
| `EVENTS` | what the perspective's client received, its snapshot cut out |
| `FRAME` / `KEYFRAME` | one view's `svc_frame` + game datagram + `svc_playerinfo` + `svc_packetentities`; a keyframe's base is -1 |
| `STATE` | a run of records just before a perspective's keyframes: every configstring set since the signon, the kept HUD messages and what the game writes again ([Seeking](#seeking)) |

After each set of keyframes the recorder issues `Z_SYNC_FLUSH` and queues an `fflush` behind those bytes.
Crash recovery reaches the last completed flush. The loader accepts an unfinished stream and takes its length
from whole records. A keyframe still in the queue can be lost in a crash.

### A broken file

A replay goes through the client's own parser, so what holds for [what a host sends](network.md#what-a-host-sends)
holds for it. Two things only a file can do:

- Its records unpack to 4 GiB less 4 MiB at most (`Replay_Inflate`), as their places in the file are 32-bit numbers. A
  longer stream, which takes a file of a few MB to write, is played as far as it goes ("the record stream is damaged").
  One step more freed the records and then read them.
- Its date can lie billions of years away. The replay list leaves its date row empty
  (`menu_view_replay.a_date_no_calendar_holds_leaves_its_row_empty`); it crashed when such a file was selected.

## Seeking

`Replay_Load` inflates the whole file and indexes its records. `Replay_Seek(rp, perspective, view, time, visit)`
calls `visit` with what a cleared client parses to show that view at that time, in order: the signon records, the
perspective's latest STATE before the view's latest keyframe, its events from there to the keyframe (snapshots
skipped), the keyframe, then events and that view's snapshots up to `time`. `Replay_Advance` continues from the
returned cursor for playback and never shows a STATE. Nothing is simulated, and a seek applies at most one keyframe
interval of events and snapshots, however late (#639). A file without STATE records (a guest's recording) seeks from
the perspective's latest BEGIN and every event since, as version 3 did.

`SV_ReplayWriteState` writes a perspective's STATE in `SV_ReplayWriteViews` when its keyframe is due, before the
keyframe itself:

| Part | Where it comes from |
|---|---|
| Configstrings | each one set since the signon (`SV_ReplayConfigString` marks it in `sv_replay.changed` when every client has it); the signon has the rest |
| Kept messages | `SV_ReplayKeep`, called by `PF_Unicast` for every client, keeps the last unicast of each key (`SV_ReplayKey`): one HUD layer (`svc_layout`, one layer per unicast in `UI_WriteEnd`), one window by id (`svc_window`; a close drops it), the selection, the targeting cursor and its splat. It keeps them per client slot from `SV_ReplayArm` on, not from the perspective's BEGIN: `G_ClientBegin` authors most of the HUD before the recorder opens its file, and a STATE without it showed no HUD after a seek. A dropped client's are freed (`SV_ReplayDropClient`). At most `SV_REPLAY_MAX_KEPT` (64) per client; past that a message is logged and left out |
| The game's | `ge->WritePlayerState(ent)` with `sv_replay.capture` set, so `PF_Unicast` writes what reaches `ent` into the STATE (`SV_ReplayCapture`) and sends it to no one. WC3 writes the whole fog plane (`G_FowWritePlane`) and the music (`G_MusicSyncClient`), which change nothing in the game |

Its fog deltas overwrite whole rows (`G_FowWriteRows`) and every kept message replaces what it keys, so an event
recorded after a STATE that the STATE already holds changes nothing when applied again. The recorder keeps a unicast
when the game sends it, and the netchan tap records it when it leaves, so a seek can show a message that was still on
its way, about a frame early. Hero portraits' health bars (`svc_ui_entity_stats`) are not in a STATE: a seek never
cleared them before either (`CL_ReplayReset`), and the next batch puts them right.

Measured on a 40-minute Lost Temple game (an observer host and three Newbie computers, `com_fast_forward`, the release
build, `tools/oww.py build release`), seeking with the bar's `replay_seek`, the time of `CL_ReplayShow`, two warm
rounds of six seeks per perspective:

| Seek to (perspective) | Before (format 3) | After (format 4) | Delta |
|---|---|---|---|
| 0:30 (host) | 27–29 ms | 22–24 ms | −18% |
| 10:00 (host) | 46–52 ms | 22–24 ms | −53% |
| 20:00 (host) | 100–105 ms | 22–24 ms | −78% |
| 30:00 (host) | 126–145 ms | 22–24 ms | −83% |
| 40:29, the end (host) | 146–159 ms, 15,815 event records | 22–24 ms, ≤ 85 event records | −85% |
| early (Computer1) | 23–25 ms | 18–20 ms | −20% |
| late (Computer1) | 37–42 ms, 5,607 event records | 18–20 ms | −52% |

The STATE records cost about 10% of the file: the same 40-minute replay deflates to 57.9 MB with them and 52.6 MB
without (0.13 MB per game minute).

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
| `replay [file]` (`CL_ReplayStart`) | a name in `<home>/replays`, its folders included (`Autosaved/Custom/Replay_2026_12_13_0901`: relative, `/` only, no `..`), or any other path (absolute, or with `\` or `..`), `LastReplay.owr` without one; refused during a game. `CL_ClearState`, then only the SIGNON records: `CS_WORLD` starts the loading screen, the recorded loading screen lets `CL_PrepRefresh` load the map, and playback sets `cl.precache_ready` (a server's signon ends with a "precache" the recording starts after) |
| map loaded (`cl.refresh_prepped`) | the first perspective is shown from its BEGIN (`CL_ReplayShow`); its first snapshot makes the client active as in a game |
| every frame | the replay clock advances by the frame's milliseconds times the speed (0.5x carries half milliseconds), and `cl.time` is set to it, so snapshots interpolate towards it at any speed; at the end it stops, paused |
| seek, other player, fog/full (`CL_ReplayShow`) | `CL_ReplayReset` clears what records rebuild (HUD layers but the loading one, windows, fog planes, minimap pings, temp entities, music, sounds, frame history, every configstring that is not an asset registration) and `Replay_Seek` applies the records again with `cl_replay.seeking` set, so `CL_ParseSound` plays nothing; a player who joined later is shown from their BEGIN |
| what the client sends | `CL_SendCmd` clears the message and the reliable stream: orders, `begin`, sound receipts and chat go nowhere; `CL_SendDisconnect` sends nothing |
| full vision | `CL_ReplayViewFlags` adds `RDF_NOFOG` and `RDF_NOFOGMASK` to the view, so neither the world nor the minimap draws fog; a guest's recording (`REPLAY_FLAG_GUEST`) has none, and `CL_ReplaySetView` refuses it |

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

The mouse at the window's edge does not scroll either: `CL_ScrollFrame` reads where the mouse is, not an input
event, so `CL_MouseScroll` answers nothing while `CL_ReplayActive()` (issue #1326; before, a hidden window's mouse
in its corner scrolled every perspective to the map's top edge). A picture of a replay needs no camera settings:

```sh
build/bin/openwarcraft3 -data "$(cat .wc3data)" -tft +set vid_hidden 1 +replay ai.owr \
  +wait 200 +replay_seek 240 +wait 5 +replay_view 2 +wait 5 +replay_pause +screenshot 20 +com_frame_limit 400
```

A seek applies the latest STATE and at most one keyframe interval of events and snapshots ([Seeking](#seeking)).

## The replay list

Single Player's View Replay button (`menu_view_replay`) opens retail's `ViewReplayScreen.fdf`
(`games/warcraft-3/menu/screens/view_replay.c`, bound through `generated/view_replay_screen.h`). The glue sprite
layers have no View Replay pose; the screen takes `BattlenetCustom`'s, which LAN Join uses, since
`LocalMultiplayerJoin.fdf` anchors its list and map pane where `ViewReplayScreen.fdf` does (Custom Game's pose puts
its right panel too far right for the pane). The menu reads no file itself: two `menuImport_t` entries do it in the
client.

| Import | Client | What |
|---|---|---|
| `ListReplays(dir)` | `CL_ReplayList` | `FS_ListUserFiles("replays/<dir>", ".owr")`: the folder's folders by name, each with a trailing `/` (hidden ones left out), then the base names newest first by modification time, as `FS_ListSaves` lists saves; `dir` is `""` or a folder such as `Autosaved/Custom`, and one that leaves the replays folder is refused |
| `ReadReplay` | `CL_ReplayReadHeader` | `Replay_ReadHeader` of `<home>/replays/<name>.owr`, `name` relative to the replays folder (`Autosaved/Custom/Replay_...`); an absolute path, `\` or `..` is refused, and so is a replay of another format version or `BZ_PROTOCOL_VERSION`, which playback refuses too |

| Frame | Filled with |
|---|---|
| `FileListFrame` | a `MapListBox` clone of the folder shown: in a folder first `UP_ONE_LEVEL` ("(up one level)", `icon-folder-up.blp`), then its folders (`icon-folder.blp`), then its replays (`icon-file-melee.blp` with no player count, as retail); the first row is selected. Click selects (`menu_replay_select <n>`); double click or Return (`menu_replay_open`) opens a folder with "(up one level)" selected, goes up with the folder left selected, or watches a replay. Each visit starts in the replays folder |
| `MapInfoPaneContainer` | a `MapInfoPane` clone of the header's map, read as the lobby reads it (`LAN_ParseMapInfo`); a map not on this computer shows the header's map name and, in the empty preview's box, `UNKNOWNMAP_DESCRIPTION` (`UI_MapPreviewNote`: the pane is too low for a description, in whose hidden frame the words stood unseen); a folder or an unreadable replay leaves it empty and hides `MaxPlayersIcon`, as retail shows no icon without a map |
| `NumPlayersLabel` / `Value` | the header's player count; two copies below carry `COLON_GAME_TIME` (the length) and `COLON_GAME_CREATION_TIME` (the header's date, local time), then one line per player: name, race, team (`TEAM_FORMAT`, as the lobby) |
| OK (`KEY_VIEW_REPLAY`, "View Replay") | `menu_replay_watch`: `replay "<folder/name>"`, then the [playback](#playback) above; disabled for a folder, whose pane stays empty, and for a replay of another format version or protocol, whose rows stay empty and whose preview's box says `REPLAY_CONFIRM` ("Incompatible Replay!"). Retail keeps the button on a folder and answers it with "The replay file could not be loaded." |
| Cancel (`KEY_BACK`, "Back") | back to Single Player |

Leaving a replay returns to the Single Player menu, as in 1.29.2: `CL_Disconnect` runs `menu_replay_ended` instead of
`menu_main` when a replay was playing (`CL_DisconnectMenu`), and the menu shows Single Player for it.

A replay of a game that ended on the score screen ends on that score screen, recorded like any window, with OK only,
as 1.29.2's does (#845): the replay ends with the score screen ([Save Replay](#save-replay)), before the game sends
Save Replay. The replay's controls take every input, but while a
presentation window is open its mouse goes to the window (`CL_ReplayWindowMouse`), never to the HUD or the world. OK
fades to black like in the game; with no server to take the next step, `CL_WindowDraw` queues `disconnect` instead of
forwarding `scorescreen_continue`, and the replay returns to Single Player.

A replay of a game that ended without a score screen (`EndGame(false)`, a dropped host) stops, paused, at its last
frame, holds it `CL_REPLAY_EXIT_MSEC` (1000 ms) of real time whatever the speed, and returns to Single Player
(`CL_ReplayFrame` calls `CL_Disconnect`). A seek back starts the hold again from the next end; an open presentation
window (the score screen) holds the replay until its OK. Measured in 1.29.2 with `tools/oww.py retail` (2026-12-13) on
a copy of Lost Temple whose `main` starts a 20 s timer that calls `EndGame(false)`, its replay captured at 25 frames a
second:

| Speed | Last advancing frame to the first Single Player frame | Fade |
|---|---|---|
| 1x (two runs) | 1000 ms, 1040 ms | none: a hard cut to the menu's backdrop, its panel then slides in (buttons usable about 1 s later) |
| 4x | 1120 ms | none |

The hold is real time: at 4x it is not a quarter of 1x's. The replay's clock stops at the game's last second and the
last frame does not move during the hold.

### Automatically saved replays in 1.29.2

Measured with `tools/oww.py retail` (2026-12-13), what the replay list follows:

| What | 1.29.2 |
|---|---|
| Automatically Save Replays | off by default (no `Gameplay\autosaveReplay` value in the registry) |
| Where | `Replay\Autosaved\Custom` after a single-player custom game, `Replay\Autosaved\Multiplayer` after a LAN game (one human and a computer was enough); `LastReplay.w3g` is written too |
| Name | `Replay_YYYY_MM_DD_HHMM.w3g`, the minute the file was saved: games of 0:37 and 0:42 saved at 09:01:23 and 09:06:18 were named `0901` and `0906`, though both began the minute before |
| View Replay list | folders first with the folder icon, then replays by name without the extension, with the map icon; the first row is selected and a folder shows an empty map pane |
| Opening a folder | double click; its first row "(up one level)" (`icon-folder-up`) is selected |
| Delete | none on View Replay (its FDF has only View Replay and Back; Delete does nothing); deleting is in the score screen's Save Replay panel |
| After a replay | its end shows the score screen with OK only; OK leads to the Single Player menu. Without a score screen (`EndGame(false)`) the last frame holds about 1 s, then Single Player |
| After a game | the score screen's OK leads back to where the game was made: Custom Game, or the LAN screen |

Not measured: the folder of a campaign mission's replay.

## Save Replay

Once recording ends, `G_OfferScoreReplay` in `g_main.c` offers Save Replay to local score viewers. A LAN guest's
`wc3ScoreView_t.replay` stays in WAITING until `ClientStorageReady` confirms receipt of this game's replay.
The panel is ScoreScreen.fdf's `SaveReplayPanel` in a window of its own
(`hud/hud_save_replay.c`, `BZ_WC3_WINDOW_SAVE_REPLAY`, a presentation window, so it draws over the score screen), its
list the `MapListBox` chooser the game menu's Save panel uses (`hud/hud_file_list.c`). The commands are
`g_score_replay.c`'s and answer only the viewer the button was offered to:

| Control | Command | What |
|---|---|---|
| Save Replay | `scorescreen_replay` | the panel, its list the replays folder's replays (`GAME_CATALOG_REPLAYS`, newest first), its name box empty |
| a replay | (client) | fills the name box (`EditTarget`), with no selection when the panel opens |
| a folder | `scorescreen_replay "Autosaved/"` or `scorescreen_replay "../"` | double click enters one listed child or goes up once. Inside a folder the first row is the selected `UP_ONE_LEVEL`. A directory never fills the box or enables Delete |
| the name box, the list | (client) | Save is greyed until the box holds a name and Delete until a row is selected; Enter in the box clicks Save ([gated buttons](client-windows.md)) |
| Save | `scorescreen_replay_save "<name>"` | copies the root `LastReplay.owr` to `<name>.owr` in the current folder. A matching name asks first in Glue\DialogWar3.fdf's box (`OVERWRITE_REPLAY_MESSAGE`, `BZ_WC3_WINDOW_REPLAY_ASK`), whose Yes sends the command again with `yes` and saves over that replay's own spelling. The panel closes and the score screen shows Replay Saved, greyed |
| Delete | `scorescreen_replay_delete "<name>"` | asks (`DELETE_REPLAY_MESSAGE`), then removes the replay and shows the panel again with an empty name box |
| Cancel, the box's No | `close_window` | closes the panel, or only the box |

Each score viewer owns a relative folder ending in `/` or empty at the root. The game resolves the parent itself.
`FS_ReplayDirectory` checks every directory component for links before listing or editing. The chooser uses the same
icons as View Replay, with `UILABEL_ICONS` on the visible label only. Its hidden value keeps the trailing slash.
Protocol 64 gives a list with a fetch command two clicks on that value within 500 ms to request its children.
For guests, protocol 65 sends `local_replays scorescreen_replay` as the fetch command and only the three icon
indices and parent label as list data. The receiving client fills the rows, navigates, edits and confirms in
`client/cl_window_replay.inc`. The game gets only `overwrite`, `delete` or `saved` after the command name.
The client fills the translated question's placeholder with its pending choice. Yes uses that choice alone.
Guest commands cannot reach the host's file handlers, and private controls never expand into outgoing commands.

For the shared chooser's borders and initial selection see
[the in-game menu](../games/warcraft-3/in-game-menu.md).

### Save Replay in 1.29.2

Measured with `tools/oww.py retail` (2026-12-13) after Quit Mission in a custom game:

| What | 1.29.2 |
|---|---|
| Score screen | Save Replay left of OK; the game's replay was already complete (`Autosaved/Custom/Replay_...w3g` written) |
| The panel | title "Save Replay"; the list shows the folders (Autosaved) first, then the replays; the name box is empty; Save and Delete greyed, Cancel not |
| A row | fills the name box and enables Save and Delete |
| Typing a name | enables Save only |
| Save, a new name | the panel closes; the button becomes Replay Saved, greyed and inert; the file is `Replay\<name>.w3g` |
| Save, a name a replay has | "Are you sure you want to overwrite the existing replay file '<name>'?", Yes and No; No leaves the panel as it was |
| Delete | "Are you sure you want to delete the replay '<name>'?", Yes and No; Yes refreshes the list with the name box empty and Save and Delete greyed |
| Double click on Autosaved | opens it: "(up one level)" selected, then Custom and Multiplayer and its replays |
| Enter in the name box | saves |
| Cancel | closes the panel; Save Replay stays |

## Tests

`games/warcraft-3/tests/test_client_replay.c` (`tools/oww.py test core 'replay_playback.*'`) writes a replay of two
players as the recorder does and plays it through the real parser: the first player from the start, speeds and the
end, a seek back that clears a configstring set later and plays no sound, full vision, and a player who joined late;
also that the menu's imports list the replays folder and read a header by name only. `test_client_replay_folders.c`
(`test core 'replay_playback.*'`) lists, reads and plays a replay in `Autosaved/Custom` by its name there and refuses
a folder that leaves the replays folder. `test_client_replay_score.c` (`test core 'replay_playback.the_score*'`)
clicks the score screen's OK through the replay's input: in a replay it disconnects, in a game it tells the server.
`test_client_replay_exit.c` (`test core 'replay_playback.*'`) plays a replay to its end at 8x and checks that it
leaves `CL_REPLAY_EXIT_MSEC` later and not a millisecond before, that a seek back starts the hold again, and that a
replay ending on its score screen stays. `test_replay_edge_scroll.c` (`tools/oww.py test wc3-engine
'client_input.replay_playback*'`, the engine binary that links `client/cl_input.c`) puts the mouse in the window's
corner: in a game it scrolls, in a replay it does not.

`games/warcraft-3/tests/test_menu_view_replay.c` (`tools/oww.py test menu 'menu_view_replay.*'`) opens the View Replay
screen from Single Player with two replays, checks the rows of the selected one, OK and double click, and that a
replay of another version cannot be watched; `test_menu_view_replay_folders.c` opens `Autosaved` and `Custom`, goes
back up, watches a replay in a folder and returns to Single Player after a replay. `test_replay_list.c` and
`test_replay_folders.c` (`test commands 'replay_list.*'`) check `FS_ListUserFiles`; `test_server_replay_autosave.c`
(`test server-net 'server_replay_autosave.*'`) records a game on this computer, a LAN game (the server's port open)
and one without Automatically Save Replays.

A guest's copy: `games/warcraft-3/game/tests/t_score_replay_guests.c` (`test wc3-engine 'wc3_score_replay_guests.*'`)
checks the game sends `LastReplay` to every player's machine once a recorded game's score screen is up, and nothing
for an unrecorded one; `test_server_save_transfer.c` (`test server-net 'server_save_transfer.the_hosts_replay*'`)
carries the host's replay to the guest's machine through the real server and client, over the guest's last one.
`test_server_client_local_replay.c` covers an early OK, the bound of its wait, a stale receipt and a forbidden destination.
`t_score_replay_guest_panel.c` checks the guest cannot edit host files. `test_net_window_guest_replay.c` drives
the private panel through save, overwrite and delete with an installed recording.

`games/warcraft-3/tests/test_server_replay_finish.c` (`test server-net 'server_replay_finish.*'`) ends a recording
with the score screen queued and checks that the score screen is in `LastReplay.owr` and what is sent after is not.
`games/warcraft-3/game/tests/t_score_replay.c` (`tools/oww.py test wc3-engine 'wc3_score_replay.*'`) drives the Save
Replay panel through the real commands and the replays folder: its rows, a save, the overwrite and delete boxes, a
refused name, and no panel without a replay or for another machine's player.
`games/warcraft-3/game/tests/t_save_replay_gates.c` (`'wc3_save_replay_gates.*'`) checks that the panel names Save
and Delete as its box's and list's gated buttons and Save as Enter's, with no row selected;
`tests/test_net_window_gates.c` (`tools/oww.py test core 'net.window_gates*'`) checks the client keeps them current.

`games/warcraft-3/tests/test_server_replay_guest.c` (`tools/oww.py test server-net 'server_replay_guest.*'`) runs a
game on the host through `SV_Frame` for a guest on a simulated LAN: every packet crosses into the guest's real
netchan and `CL_ParseServerMessage`, one in 23 is lost, and the guest acknowledges what it got, so the host deltas
against older frames as over UDP. The host's replay offer ends the guest's recording; its `LastReplay.owr` holds one
perspective with no full view, and each seek, decoded by the same parser on a cleared client, gives what the guest's
client held then, never the enemy the host kept in its fog. It also checks that `sv_replay 0` records nothing and
that a guest leaving early keeps its file.

`games/warcraft-3/tests/test_server_replay_computer.c` (`test server-net 'server_replay_computer.*'`) records a lobby
game of a client and a computer through `SV_Frame`: the computer's perspective shows its own unit and hides the
client's, has the computer's camera, the fog the game sent its entity and a model registered after it began, and no
full view; the end tells the game to stop. `test_client_replay_computer.c` (`test core 'replay_playback.*'`) watches
one, and `games/warcraft-3/game/tests/t_replay_computer_fog.c` (`test wc3-engine 'wc3_replay_computer_fog.*'`) checks
the game sends a recorded computer's fog to its entity until the recording ends.
`t_replay_computer_console.c` checks the first console and subsequent resource changes. The server test
seeks past the second keyframe and checks the computer's layers stay out of the human view.

`games/warcraft-3/tests/test_server_replay_state.c` (`test server-net 'server_replay_state.*'`) runs a game through
`SV_Frame` whose HUD changes all game long (layers, one sent only before the recorder opened its file, a window opened and closed, another left open, the selection, a
configstring, fog sent as row deltas) and checks that a late seek shows what playing up to that time shows, that it
visits nothing older than one keyframe interval, and that what the game wrote again for a STATE never reached the
client. `games/warcraft-3/game/tests/t_replay_player_state.c` (`test wc3-engine 'wc3_replay_player_state.*'`) checks
that `WritePlayerState` writes the whole fog plane and takes no change from the client's next deltas.

`games/warcraft-3/tests/test_server_replay.c` (`tools/oww.py test server-net 'server_replay.*'`) runs a game through
`SV_Frame` with one loopback client, decodes the client's own stream alongside, and checks that seeks forward, back
and forward again decode to what the client held then, that playing on from a seek matches, that the full view shows
what fog hid, that a `.part` cut off after a keyframe still loads, and that another format version is refused.
