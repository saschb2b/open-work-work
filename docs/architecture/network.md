# Network Architecture

OpenWarcraft3 uses the same runtime-dispatch networking model as Quake 2.  A
single send/receive API (`NET_SendPacket` / `NET_GetPacket`) handles all
communication; only the lowest layer changes path depending on whether the
destination is in the same process (loopback), on LAN (UDP), or in an EOS Internet room (P2P).

## Address types (`netadr_t`)

Every packet is addressed with a `netadr_t`:

```c
typedef enum {
    NA_LOOPBACK,    // in-process ring buffer (zero copy, zero latency)
    NA_IP,          // unicast UDP
    NA_EOS,         // EOS P2P, authenticated lobby Product User ID
    NA_BROADCAST,   // broadcast UDP
} netadrtype_t;

typedef struct {
    netadrtype_t type;
    unsigned char ip[4];   // network byte order
    unsigned short port;   // network byte order
    char peer[33];        // EOS Product User ID, used only for NA_EOS
} netadr_t;
```

The `type` field is the only routing key.  `ip` and `port` are only
inspected when `type` is `NA_IP` or `NA_BROADCAST`.

## Out-of-band packet buffer lifetime

`Netchan_OutOfBand` builds a packet with a four-byte marker followed by the
payload. Its temporary packet storage is sized to the exact payload and
allocated on the heap, rather than reserving `MAX_MSGLEN` (256 KiB) on the
caller's stack. The payload must fit within `MAX_MSGLEN - 4`; packets outside
that limit or whose buffer cannot be allocated are not transmitted. This
matters especially for the WebAssembly engine thread's limited stack during
listen-server startup; the packet layout and routing remain unchanged.

## Loopback (listen-server / single-process)

When the executable starts with `+map` it runs both the server and the local
client in the same process.  The local client slot is assigned address type
`NA_LOOPBACK`; no socket is involved.

Two 256 KiB ring buffers carry traffic in each direction:

```
  bufs[NS_CLIENT]  ←  client writes (clc_move, clc_connect, …)
  bufs[NS_SERVER]  ←  server writes (svc_packetentities, svc_serverdata, …)
```

Sending to `NA_LOOPBACK` appends a 4-byte little-endian length prefix followed
by the payload into the appropriate ring buffer.  Receiving polls the other
side's ring buffer. A packet larger than the reader's `sizeBuf_t.maxsize` is
dropped with a log line and the next one is read, as `NET_GetUDPPacket` drops
an oversize datagram; it used to be copied past the buffer's end (issue #439).

```c
// common/net.c
void NET_SendPacket(NETSOURCE netsrc, int length, const void *data, netadr_t to) {
    switch (to.type) {
    case NA_LOOPBACK:
        NET_SendLoopPacket(netsrc, length, data);
        break;
    case NA_IP:
    case NA_BROADCAST:
        NET_SendUDPPacket(length, data, to);
        break;
    }
}

int NET_GetPacket(NETSOURCE netsrc, netadr_t *from, LPSIZEBUF msg) {
    int r = NET_GetLoopPacket(netsrc, from, msg);  // loopback first
    if (r) return r;
    return NET_GetUDPPacket(netsrc, from, msg);    // then real socket
}
```

## UDP (remote client)

When the client searches LAN servers or starts a remote connection, it calls
`NET_Config(true)`.  This opens a client socket on an ephemeral port.  When a
LAN lobby is hosted, the server socket opens on `game_port`, defaulting to
`PORT_SERVER` (27910).

The client socket stays open after the LAN list, also while the client plays on loopback. As in Quake 2, a client takes
messages and `client_connect` from its own server alone, on loopback as over UDP and EOS (`cls.netchan.remote_address`,
checked in `CL_ReadPacketMessage` and `CL_ConnectionlessPacket`). From any other machine it takes `info` alone, the LAN
list's answer (`client_session.a_client_on_loopback_hears_its_own_server_alone`).

UDP datagrams are sent raw, matching Quake 2.  An out-of-band packet begins
with the normal `-1` message marker in the payload; there is no extra network
length prefix. A sequenced packet larger than `NETCHAN_DATAGRAM_SIZE` (1400 bytes) leaves as several datagrams; see
[Netchan fragments](#netchan-fragments-protocol-28).

## What a host sends

The host of a joined game can be any computer with a changed program, and a replay is a file from anywhere. The client
checks what it takes from them. Our own server keeps to every limit below, so a real game never meets one. Each of
these used to read other memory, crash the client or keep it busy for good.

| What | Checked in | Past its limit |
|---|---|---|
| The number of a picture, model, font, sound, unit or name in a snapshot, an event or a layout | `client/cl_tables.h`, the one place that reads those tables by number (`make lint` holds the rest of the client to it) | read as 0, which names nothing; told once per table |
| A number under which something is stored | `client/cl_parse.c`, while it reads the message | the thing is left out, or the message ends there |
| A frame's payload | `drawers[]` in `client/cl_scrn.c`, with the bytes each type's drawer needs | the frame is not drawn; told once per type |
| The tiles of a selection panel | `SCR_MultiselectCount` | as many as its payload holds |
| Frames that hang on each other, or hold each other, in a circle | `client/cl_layout.c` | the circle ends the walk; each frame is followed once |
| A window's scrollbar without a command, a list's command that fills its field | `client/cl_window.c` | the bar only moves; the command ends with its field |

A new field that names an entry of these tables is read through `client/cl_tables.h`, and a new frame type with a
payload gets its size in `drawers[]`.

One thing is bounded but slow: a host can still send layers of a thousand frames in long chains, which are measured
anew for every picture.

Tests: `tools/oww.py test core` with `client_layout.a_*`, `client_layout.rows_that*`, `client_layout.frames_that*`
(`games/warcraft-3/tests/test_client_layer_numbers.c`, `test_client_layer_circle.c`) and `net.window_*`
(`tests/test_net_window_host.c`), and `test wc3-engine` with `client_entities.a_number_past*` and
`client_sound.an_event_past*` (`client/cl_host_numbers_test.inc`). They put something behind each table that must never
be drawn. What a broken replay file can hold besides is in [Replays](replays.md#a-broken-file).

## Initialisation

`NET_Init()` is called once from `main.c` and only clears loopback state. UDP
sockets are opened and closed through `NET_Config(multiplayer)`, matching
Quake 2:

| Mode | Call | Effect |
|------|------|--------|
| Local map (`+map`) | `NET_Config(false)` or no multiplayer config | Loopback only; no UDP sockets |
| LAN lobby host | `NET_Config(true)` | Server socket on `game_port`, client socket on an ephemeral port |
| LAN search / remote connect | `NET_Config(true)` | Client socket on an ephemeral port, server socket available if hosting |

`NET_Shutdown()` calls `NET_Config(false)` to close any open sockets.

## Connection handshake

### Remote client → server

1. Client calls `CL_Connect(host, port)` which resolves the hostname via
   `NET_StringToAdr` and sends an out-of-band `"connect <version>\n<userinfo>"` datagram to the
   server (the version comes from `BZ_PROTOCOL_VERSION`).
2. The server's `SV_ReadPackets` reads the datagram, checks that the payload
   starts with `"connect"`, validates the protocol version, and calls `SV_DirectConnect(from, userinfo)`
   to allocate a new client slot with `NA_IP` type. Missing or mismatched versions are rejected before allocation, with
   a `client_reject` that says who has to update ([games of another version](lan-versions.md)).
3. The server replies `"client_connect <version>"`; the client validates that version before clearing its state
   and sending the `"new"` command. This also rejects an old server's unversioned reply.
4. From this point the normal `clc_*` / `svc_*` message exchange proceeds over
   UDP, identical to the loopback exchange.

### Local client (loopback)

`SV_Map` calls `SV_ClientConnect()` which allocates slot 0 with type
`NA_LOOPBACK` and sends the same versioned `"client_connect"` reply through the ring buffer.
Map restarts and lobby-to-game transitions also retain this versioned reply.

## Command-line interface

```sh
# Listen server + local client (loopback; no real socket traffic)
openwarcraft3 -data=/path/to/Warcraft3 +map Maps\Campaign\Human02.w3m

# Remote client, default port (PORT_SERVER = 27910)
openwarcraft3 -data=/path/to/Warcraft3 -connect=192.168.1.10

# Remote client, explicit port
openwarcraft3 -data=/path/to/Warcraft3 -connect=192.168.1.10:27910
```

| Argument | Description |
|----------|-------------|
| `-data=<folder>` | Warcraft III data folder containing MPQs and optional loose maps |
| `+map <path>` | Internal MPQ path of the map to load; starts a listen server |
| `-map=<path>` | Compatibility form for `+map <path>` |
| `-connect=<host[:port]>` | Hostname or IP of the server to join; starts a remote-client session |

`+map` and `-connect` are mutually exclusive.  Omitting both (with a valid
`-data`) starts the client menu.

## Entity snapshot flags

`entityState_t.flags` is a `uint32_t` serialized as `NFT_LONG` by `common/msg.c`. Engine-level bits describe generic client
presentation/interaction capabilities; game modules decide when to set them in server-authored snapshots. `EF_HOVER_HEALTH` means the
client may expose the entity's compressed health/mana through a server-declared world-hover layout. WC3 authors hover
capabilities per recipient. `EF_HOSTILE` and `EF_NEUTRAL` are recipient-relative
presentation relationships; when neither is set, game-specific renderers may treat the entity as friendly. Any new field, flag, or
packed value in `entityState_t` requires a `MSG_WriteDeltaEntity`/`MSG_ReadDeltaEntity` round-trip test; WC3 snapshot flag tests live in
`games/warcraft-3/tests/test_server_net.c`.

Protocol version 83 adds `svc_ground_image` (#3164), a picture that a script keeps on the ground: `groundImage_t`
(`common/ground_image.h`, 32 bytes), or its first 8 bytes for one that went. It goes on the reliable stream, only to the
machines whose player sees the picture ([script images](../games/warcraft-3/script-images.md#in-open-work-work)). The
same version packs the [start data](start-data.md) and names all that a map can bring at its start
([named media](named-media.md), #2207). For that the pools of names grew, so every configstring after `CS_MODELS` has
another number. The top bit of the number in `svc_configstring` is `CS_LATER`, a file the client loads when it first
shows it. A labelled `hover_value` holds the number of a second name in its bits 16 to 30.
`entityState_t.look_at` brings two bytes more, the number of the name of the part that points there, and with a named
part an offset of three 16-bit numbers ([turned by a script](../games/warcraft-3/turret-heads.md#turned-by-a-script),
#2935). The three are one field, `NFT_LOOK_AT`, as the delta's change mask has one bit left.
`svc_host_transfer` and the connectionless `hosting` pass a LAN game on to another machine when its host leaves or is
lost ([host transfer](host-migration.md#messages), #2936).

Protocol version 80 extends the target range of [sound bus gain](#sound-bus-gain-protocol-74) to policy
groups. A version 79 client would discard those gains. Packet size and snapshot fields are unchanged.

Protocol version 79 adds `MINIMAP_PING_RESET_RECALL` to the flags byte of `svc_minimap_ping` (#2475). The
client validates the same 17-byte payload, forgets remembered positions and leaves visible pings alone.
A version 78 client would draw a marker and retain its old recall list.

Protocol version 78 assigns bit 31 of the existing entity flags to `EF_NO_BOUNDARY_TINT` (#2334). The flag is
authored in the recipient's snapshot and is carried by the existing four-byte delta field, including replays.
Clients pass it to the renderer as `RF_NO_BOUNDARY_TINT`. It affects only the playable-boundary model tint.
Version 77 clients would still tint these models. The authoritative entity and save formats are unchanged.

Protocol version 70 adds a float after a `TE_TEXT_TAG`'s font: the tag's exact em in UI pixels at 600 lines
(height × 600, before the font size rounds it). The client takes the tag's whole-pixel glyph steps at the 0.05 tag's
size and scales them to that em, as 1.29.2 spaces every text tag
([text glyph spacing](../text-glyph-spacing.md)). A v69 client would misread the message.

Protocol version 69 adds a bit to `uiLabel_t.flags`, now `UILABEL_KEEP_CROSSING`: a cut line (`UILABEL_CUT_AT_WRAP`)
keeps the letter that crosses its end, as 1.29.2 cuts a multiboard cell
([multiboard cells](../games/warcraft-3/multiboard-and-texttag.md#hud)). A v68 client would drop that letter. Clients
up to v0.22.0 cut it at the frame's edge; since #2987 it is drawn whole, a change of the drawing alone.

Protocol version 81 adds `entityState_t.look_at`: what a part of the model points at, as an entity number or a packed
ground point (`LookAtPackPoint`), 0 for nothing. The game fills it per viewer and leaves a target the viewer cannot see
out; the client resolves it to a place each drawn frame, and the game's renderer decides which part turns and how
([turret heads](../games/warcraft-3/turret-heads.md)).

Protocol version 68 adds `EF_FRAME_CLOCK`: the entity's `frame` runs forward and loops within its sequence, so the
renderer advances it between two snapshots and reads a smaller newer sample in the same sequence as a loop, not a step
back. The game sets it only while the animation runs ([doodad animation](../games/warcraft-3/doodad-animation.md#render-rate-frames));
`tests/test_net_frame_clock.c` holds the round trip.

Protocol version 8 adds `entityState_t.hover_value`, an optional recipient-filtered `DWORD` for a live numeric detail attached to a
server-authored world-hover name frame. Zero means absent; present values are transmitted as the displayed value plus one so a
depleted resource can still display zero. Game modules own when it is populated and the frame owns its label. WC3 uses the generic
field for Gold Mine reserves, those of Haunted/Entangled mine overlays included. Clients
and servers must use the same protocol version because this field is inserted into the entity delta schema.

Protocol version 19 expands each fixed-size `CS_GENERAL` hover-name record from 15 to 31 display characters. To keep each
configstring payload at `MAX_PATHLEN`, each configstring now packs eight records instead of sixteen; the total name pool remained
256 entries and has 4,096 since protocol 83. The record layout is shared by all game modules and clients, so mixed protocol
versions are rejected.

## Sequenced netchan, acknowledged deltas and rate (protocol 20)

UDP (`NA_IP`) is lossy, so its packets (lobby, startup and game) follow Quake 2's netchan. Loopback and EOS (which is
reliable-ordered) are lossless: they carry no header, sequence or acknowledgement, and frames delta against the last one
sent. They are not byte-identical to protocol 19, though: the reliable stream (live configstrings) rides in front of
the message, and when the two do not fit one packet the reliable part goes alone first, then the message
(`netchan.lossless_streams_too_large_for_one_packet_go_as_two`; it used to send neither and let the message grow until
it overflowed). The rest of this section applies to `NA_IP`.

- **Header.** Every in-game datagram starts with two 32-bit words: its own sequence number, whose top bit says the packet
  carries the reliable message, and the highest sequence it has received from the peer, whose top bit is the parity of the
  reliable messages received. Bit 30 of the sequence word marks a fragment (protocol 28, below). `Netchan_Process` drops
  stale, duplicated or overtaken packets, and acknowledgements for packets never sent, so the game never parses the same
  unreliable data twice or out of order. Out-of-band packets (`-1` marker) are untouched.
- **Sessions.** Every `client_connect` starts a new netchan session on both ends: the server rebuilds or resets the slot
  (`SV_Map` -> `SV_RestoreLobbyClients` when a lobby starts its game, `SV_RestoreSeatGuests` for a shared seat's guests at
  a running game's level change, `SV_DirectConnect` for a repeated connect from the same
  address, which also forgets the old session's delta bases via `SV_ResetDeltaBase`), and the client resets in
  `CL_ClearState`, which `CL_ConnectionlessPacket` runs on that reply. Before this the client kept its lobby sequence
  numbers, so after a UDP lobby started the game each side dropped the other's packets as stale and startup deadlocked
  (`client_session.connection_reply_restarts_sequenced_netchan`, `server_net.udp_lobby_to_game_restarts_both_netchans`,
  `server_net.udp_same_port_reconnect_restarts_server_netchan`).
  At a map change the host counts on from the old session's last packet (`Netchan_Restart`), and the client takes any
  higher number. So `Netchan_Process` knows an acknowledgement of the old session, which may still lie in the host's
  socket after the map has loaded. Counting from 0 let such a packet pass once the host had sent as many new packets
  as the guest had got in the lobby. The guest's `new` was then dropped as a duplicate, and the last guest to join hung
  on the loading screen in 2 of 25 quick starts
  ([#3020](https://github.com/saschb2b/open-work-work/issues/3020),
  `server_net.lobby_packet_read_after_the_start_does_not_strand_a_guest`).
  A restart also drops what the client had queued, so anything sent once per session is sent again. An EOS connect
  carries no attempt number: one repeated before a slow relay brought the first answer restarts the session after the
  lobby setup. The guest's `mapready` was lost with it and never repeated, and the host could not start ("does not have
  the map yet"). `CL_MapTransferSession` forgets the confirmation, the setup that answers the new `new` confirms again,
  and the host announces it once (`client_session.a_repeated_connection_reply_confirms_the_lobby_map_again`,
  `server_net.eos_map_transfer_sends_the_map_one_p2p_packet_per_piece`).
- **Two streams.** `netchan.message` is unreliable: snapshots, sounds, effects, a client's pointer and camera are sent once.
  `netchan.reliable` is resent whenever a later packet is acknowledged without it. All that is said once goes through it:
  live configstrings (`SV_QueuePendingConfigStrings`), a join, a game's start, every command of a client, and the HUD layers,
  windows and other messages a client keeps until the next one ([over a lossy link](lossy-start.md)). One reliable batch is
  in flight at a time, so the server collects what a click makes the game tell a client
  ([one message in flight](lossy-start.md#one-message-in-flight)). The message is never dropped to make room: a reliable
  message that does not fit beside it waits, and `Netchan_Transmit` sends it in a second packet straight after. A message
  that overflowed (truncated) is dropped with a log, as Quake 2 does, and `netchan.unreliable_sequence` then does not name
  that packet.
- **Live configstring scans.** The zeroed server starts with `strings_synced` false so the first scan includes the
  directly assigned world name. After every nonempty slot has been queued, sends skip the table until
  `SV_SetConfigString` writes again. A blocked recipient leaves the scan pending. This flag tracks queueing only,
  independent of reliable delivery and acknowledgements.
- **Datagram budget.** A startup reply plus whatever reliable message the same packet may carry (a new batch, or a resend of
  the one in flight) plus the 8-byte header stays within `BZ_SIGNON_SIZE`: `SV_SignonLimit` subtracts the pending reliable
  bytes from `SV_DatagramLimit`, and `SV_QueueConfigString` bounds a loading client's batch by `SV_DatagramLimit`
  (`server_net.udp_signon_reply_and_reliable_stream_fit_one_datagram`). `BZ_SIGNON_SIZE` is `NETCHAN_DATAGRAM_SIZE`, so a
  startup page is one unfragmented datagram and a lost one costs one page. Snapshots and the reliable stream of a client in
  the game are not bounded by it: a packet that is larger goes as fragments.
- **Acknowledgements.** A peer that received data answers with at least a bare header-only packet. A bare acknowledge is never
  acknowledged back. The server answers a reliable message in the frame it reads it (`SV_SendAnswers`), other data with its
  next snapshot.
- **Deltas against what the client holds.** After sending, the server records which snapshot the packet carried, only if
  the netchan really put the message in it (`unreliable_sequence`); when the client acknowledges the packet, that snapshot
  becomes the delta base (`client->lastframe`), instead of "the last one sent". The `svc_frame`
  header names the base. The server keeps `UPDATE_BACKUP` snapshots per client, indexed by how many were built for it (a
  rate-limited client skips game frames), and sends a full snapshot (`-1`) when the base is more than `UPDATE_BACKUP - 3`
  snapshots old or its entities have left the ring. The client keeps its last `UPDATE_BACKUP` applied snapshots (entity table and
  player state) and, when the named base is not the one it just applied, rebuilds that base before applying the delta
  (`CL_RestoreDeltaBase`); every full snapshot, the first one included, clears the entity table first, so the client
  draws only what the snapshot names. Only static scenery (`SVF_STATIC_SCENERY`) has a signon baseline
  (`SV_CreateBaseline`): a unit's or an item's would tell every client its map-start spot, model and owner, seen or
  not (#2211, [fog leaks](fog-leaks.md)); the others are sent empty and their first snapshot deltas from a null state.
  Signon baselines are delta references: `CL_ParseBaseline` puts each on the table
  before the first frame, and that frame removes every one it leaves out. For this the server lists each entity new to
  a snapshot even when nothing changed since its baseline (`SV_EmitPacketEntities` forces it, as Quake II does). Before
  protocol 37 it wrote nothing for such an entity and the first full snapshot kept the baselines, so a unit the server
  never sends a player (Footmen Frenzy's four invisible Spirit Hawks) hung frozen over the map all game
  (`client_frames.first_full_snapshot_drops_baselines_it_does_not_carry`,
  `server_net.new_snapshot_entity_unchanged_since_its_baseline_is_still_listed`). "Entity table" means every entity the snapshot
  carried: `SV_BuildClientFrame` also sends entities with only a looping sound or an event, which the client lists in
  `cl.modelless_entities` beside the model ones in `cl.active_entities`, and a delta for an entity already in the
  snapshot decodes from its current state, not its baseline, whether or not it has a model
  (`client_frames.entities_without_a_model_survive_delta_base_rebuild`). Each of these snapshots has its own copies of
  the player's texts (`MSG_CopyPlayerState`), since the reader frees a text it replaces. They were shared: a guest whose
  acknowledgement came late while a transmission spoke freed one twice (`client_text_frames.*`).
- **Missing base.** If the named base is not held, the client reads past the frame (header, player state, entities) without
  applying or saving it, stays on its last good frame, and queues one `nodelta` string command on its reliable stream. The
  netchan still acknowledges that packet, so the server's `SV_NoDelta_f` -> `SV_ResetDeltaBase` sends the next snapshot in
  full and forgets every earlier packet's snapshot as a base. It used to apply the delta onto whatever was current and keep
  the corrupt result as a base (`client_frames.delta_against_missing_frame_is_discarded_and_requests_full_frame`,
  `server_net.nodelta_request_sends_full_frame_and_forgets_earlier_frames`,
  `server_net.overflowed_frame_is_not_sent_or_used_as_delta_base`). Lossless transports keep no history and never discard.
- **Rate.** `sv_rate` (registered in `Cvar_Init`; bytes per second, default `0` = unlimited) models a client's link: after
  `SV_SendClientDatagram` sends, the client is busy for `bytes / sv_rate`, counting every packet `Netchan_Transmit` sent
  (headers and the reliable stream included), and snapshots due in that window are skipped rather than queued. The next one
  deltas against what the client acknowledged, so a slow client sees a lower update rate, not a growing backlog
  (`server_net.rate_charges_reliable_bytes`).

Tests: `netchan.*` and `server_net.udp_deltas_use_acknowledged_frames_and_configstrings_survive_loss` (lossy link, default run),
the `client_frames.*` suite, and the `stress_net.*` suite (`make test-stress`):
a 33.6 kbps link with latency, jitter that reorders packets and 8% loss, asserting every delta base is a frame the client
holds and every unit name arrives.

## Netchan fragments (protocol 28)

A full snapshot of a LAN game with hundreds of visible units (spawn maps such as Footmen Frenzy) is 60-90 KB. It
used to leave as one UDP datagram. Above the MTU the IP layer split it, so one lost piece lost the snapshot; above
65,507 bytes (about 9 KB on macOS) `sendto` refused it with `EMSGSIZE`. The frame was still recorded as sent, the
client never acknowledged it, the next snapshot was full again, and the joined player froze. Now any sequenced
(`NA_IP`) packet up to `MAX_MSGLEN` travels as datagrams of at most `NETCHAN_DATAGRAM_SIZE` (1400) bytes, like Quake 3.

A packet of up to 1400 bytes (header included) goes whole, exactly as in protocol 27. A larger one goes as fragments,
sent back to back by `Netchan_SendDatagrams` from `Netchan_Transmit`. Each fragment is 16 bytes of header, then payload:

| Bytes | Field |
|---|---|
| 0-3 | sequence word: the packet's sequence, bit 31 reliable as before, bit 30 `NETCHAN_FRAGMENT_BIT` |
| 4-7 | acknowledge word, as before |
| 8-11 | u32 offset of this fragment in the payload (the packet without its 8-byte header) |
| 12-15 | u32 size of the whole payload |
| 16- | `NETCHAN_FRAGMENT_SIZE` (1384) payload bytes; the last fragment carries the rest |

The payload is what `Netchan_BuildPacket` built: the reliable message, if any, then the unreliable message. Words are
little-endian, like every `MSG_WriteLong`. A payload of an exact multiple of 1384 bytes needs no empty trailer.

- **Reassembly.** `Netchan_Process` checks the sequence and acknowledgement as for any packet, then hands a fragment
  to `Netchan_Reassemble`. It keeps one packet in `netchan.fragments`, with a bit per fragment received, so fragments
  may arrive in any order and a repeated one is not counted twice. A fragment of a newer packet drops the partial one;
  a fragment of an older packet is ignored. A fragment whose offset is not a multiple of 1384, whose length does not
  match its offset, or whose total disagrees with the packet's other fragments is logged and dropped. When the last
  missing fragment arrives, the whole packet is copied into the caller's buffer behind its header and processed like
  an unfragmented one: only then do the sequence, the acknowledgement and the reliable bit count. `Netchan_Reset`
  forgets a partial packet, because the next session's sequences start at 1 again. The reassembly buffer is
  `MAX_MSGLEN` inside every `struct netchan`, so the 24 server slots grow by 6 MiB of zeroed static memory.
- **Loss.** Losing one fragment loses its packet, like losing a whole packet before. The unreliable message is not
  resent: the next snapshot deltas against what the client acknowledged. A reliable message is resent when a later
  packet is acknowledged without it. A reliable message rides in the same packet as the snapshot, so on a lossy link
  it arrives only with a snapshot whose every fragment arrived; LAN loss is low enough for this not to matter.
- **Failed sends.** `NET_SendPacket` returns whether the transport took the packet (a closed socket, `sendto` failing,
  an unroutable address; each is logged; a test packet hook always takes it). When any datagram of a packet fails,
  `Netchan_Transmit` logs "packet N to ADDRESS not sent" and clears `netchan.unreliable_sequence`, so
  `SV_WriteFrameToClient` does not record the snapshot in `client->sent_frames` and it can never become a delta base.
- **Socket buffers.** `NET_UDPSocket` asks for `BZ_UDP_SOCKET_BUFFER` (1 MiB) send and receive buffers, so the fragments
  of a full snapshot wait in the socket until the next `NET_GetPacket` loop. Windows' default is 64 KiB; Linux clamps the
  request to `net.core.rmem_max`/`wmem_max` (doubled), about 416 KiB by default.
- **Not fragmented.** Loopback carries any size in its ring buffer, and EOS already splits packets in
  `Online_Send`/`Online_ReadFragment` and delivers them reliably and in order; neither is sequenced. Out-of-band packets
  are sent as they are; the map transfer keeps its chunks at `BZ_MAPXFER_CHUNK`.

Tests in `games/warcraft-3/tests/test_server_net.c`: `netchan.large_packet_goes_as_small_fragments_and_reassembles_exactly`
(100 KB in 74 datagrams of at most 1400 bytes, byte-exact), `netchan.lost_fragment_drops_only_its_packet`,
`netchan.reordered_and_duplicated_fragments_reassemble_once`, `netchan.packets_around_the_datagram_size` (1400 bytes
whole, 1401 as two fragments, two full fragments without a trailer), `netchan.fragments_cross_a_real_udp_socket` (the
same 100 KB through `NET_SendUDPPacket` on 127.0.0.1; without fragments `sendto` fails with `EMSGSIZE`),
`netchan.snapshot_is_never_dropped_for_the_reliable_stream` (a 250 KiB snapshot and a 12 KiB reliable message, both
fragmented), and `server_net.unsent_frame_is_not_recorded_as_a_delta_base`.

The `stress_net` modem link now drops single fragments, so a big snapshot arrives only if all its fragments do: in
`stress_net.mass_spawn_deltas_stay_decodable_over_lossy_modem` (900 units, 8% loss per datagram) 9 snapshots arrive
in 90 s instead of 23. The old figure let a snapshot larger than the MTU be lost or kept as one piece; a real IP path
splits it too, and drops it when any piece is lost.

## Network traffic optimizations (protocol 38)

Protocol 38 cuts LAN (`NA_IP`) and online (`NA_EOS`) wire traffic by over 50% across both signon and live gameplay
without changing game rules or save formats:

- **Stateless payload compression (LAN and EOS).** `Net_DeflatePayload` / `Net_InflatePayload` (`common/net.c`)
  provide shared stateless raw deflate (`windowBits = -15`, `Z_BEST_SPEED`) for both transports on payloads of at
  least `NETCHAN_COMPRESS_MIN` (64) bytes; tiny or incompressible payloads go raw so packets never expand.
  - **LAN (`NA_IP`):** `Netchan_BuildPacket` compresses sequenced payloads before `Netchan_SendDatagrams` fragments
    them, setting bit 29 (`NETCHAN_COMPRESSED_BIT`) in the sequence word while sequence counters use the lower 29 bits
    (`NETCHAN_SEQUENCE_MASK`). `Netchan_Process` inflates after fragment reassembly and before advancing
    `incoming_sequence`, rejecting corrupt, truncated, or oversized streams.
  - **Online (`NA_EOS`):** `Online_Send` calls `Online_PreparePayload` before `Online_WriteFragment` splits the
    message into `ONLINE_FRAGMENT_DATA` chunks, setting bit 31 (`ONLINE_SIZE_COMPRESSED_BIT`) in the fragment header's
    `size` word (lower 31 bits `ONLINE_SIZE_MASK` carry the wire length). `Online_ReadFragment` checks that all
    fragments agree on the full `size` word and inflates after reassembly, rejecting corrupt, empty, or oversized
    streams.
- **Bit-exact compact entity deltas.** `common/msg.c` encodes the three highest-churn `entityState_t` fields as
  bit-exact deltas relative to the baseline/previous state: `origin` (`NFT_DELTA_VEC3`: 1-byte changed-axis and
  raw/delta mode mask followed by only changed axes as zigzag-varint order-preserving float32 deltas or raw 4-byte
  floats when a varint would take 4+ bytes, skipping unchanged `z` on flat terrain), `angle` (`NFT_DELTA_ANGLE`:
  zigzag-varint signed 16-bit step delta), and `frame` (`NFT_DELTA_LONG`: zigzag-varint `uint32_t` delta, turning
  per-tick `+FRAMETIME` animation advances into identical 2-byte deltas that deflate collapses).
- **Per-tick and `begin` unicast coalescing.** `SV_Frame` and `SV_Begin_f` set `sv.defer_unicast` so `PF_Unicast`
  appends `svc_layout`, `svc_fogofwar`, and HUD updates into `client->netchan.message` (flushing early if the buffer
  passes `MAX_MSGLEN / 2`) instead of sending a separate UDP datagram per call. On `(4)LostTemple.w3m`, `ClientBegin`'s
  initial FOW/layout/music burst drops from 71 datagrams to one compressed packet, and per-tick unicasts share the
  same compressed datagram as `svc_frame`. Standalone `PF_Unicast` calls outside a frame still flush immediately.
- **Dense baseline pages and off-screen static scenery.** `SV_Baselines_f` reserves `BZ_BASELINE_MAX_BYTES` (128 bytes)
  instead of 512 bytes per baseline within `SV_SignonLimit`, cutting signon baseline round trips by ~30% while keeping
  every page unfragmented. `SV_BuildClientFrame` freezes `state->frame` for off-screen `SVF_STATIC_SCENERY` edicts
  (`tier < SNAPSHOT_TIER_ON_SCREEN`) at the frame this client's previous snapshot carried for the entity
  (`SV_FrozenSceneryFrame`, a merge by entity number), so explored off-screen trees and doodads emit zero per-tick
  animation deltas and resume their live frame once they enter the camera's view box. Scenery new to the snapshot, a
  slot now holding another model, or a previous snapshot the shared entity ring has overwritten takes the entity's
  current frame.
- **Why not frame 0.** `frame` is the model's animation time and the renderer derives the sequence from it
  (`R_FindSequenceAtTime`); there is no sequence field, so the client cannot clamp to "the sequence it was told". The
  freeze used to write 0, which lies outside every sequence: the renderer skipped every keyed track and drew the bind
  pose with each geoset's static alpha, so geosets that `Stand` hides by a geoset animation drew (the fishing-village
  huts' `PortraitBackground` quad in `ASv0`..`ASv4`, and the other doodads in
  [the editor's shadows](../editor/shadows.md)). The view box (2048 by 1536 units around `ps.vieworigin`) only
  approximates the camera: the top corners of a 16:9 view, a zoomed-out camera, tall models whose origin lies past
  the top edge, and the shadow pass all show scenery the server ranks off screen (#434). A frozen frame is always one
  the game authored, so it stays inside the sequence the scenery was last shown in; such scenery only stops animating.

Measured on `(4)LostTemple.w3m` (4-player melee, Host ↔ UDP Guest + 2 AI): signon S→C wire traffic dropped from
292,862 B to 127,087 B (-56.6%) and gameplay S→C bandwidth dropped from 6.88 KiB/s to 2.73 KiB/s (-60.3%). In
`stress_net`, 256 unit names complete in 6,520 ms instead of 14,800 ms (-55.9%) and the 900-unit mass-spawn test
delivers 154 snapshots instead of 9.

Tests: `tests/test_net_traffic.c` (`net.entity_delta_*`, `netchan.compresses_compressible_payload_and_skips_tiny_or_incompressible`),
`tests/test_online_packet.c` (`online_packet.compresses_*`, `online_packet.skips_compression_*`,
`online_packet.rejects_corrupt_mismatched_empty_and_oversized_compressed_packets`), and
`games/warcraft-3/tests/test_server_net_traffic.c` (`netchan.compressed_large_packet_uses_fewer_fragments_and_reassembles_exact`,
`server_net.unicast_coalesces_during_frame_and_begin`, `server_net.offscreen_static_scenery_freezes_animation_frame`,
`server_net.baselines_pack_densely_and_compress_within_signon_budget`), and
`games/warcraft-3/tests/test_server_scenery_frame.c` (`server_net.offscreen_scenery_*`: the last frame shown stays
inside its sequence with no delta, scenery first seen off screen, a reused slot, a left-out entity and a wrapped ring).

## Cinematic filter player state (protocol 23)

Protocol 22 adds `cinefilter_blendmode` to the generic player-state delta
schema; protocol 23 appends `cinefilter_uv` (`NFT_BOX2`) and
`cinefilter_texmapflags`. It is appended after the existing filter fields so prior player-state
delta bit assignments remain stable. The texture, RGBA tint/opacity, and blend
mode are carried in player-state deltas. Clients and servers must use protocol
23 together; the connection handshake rejects older peers before they can
decode snapshots with these fields.

The WC3 cinematic portrait model index reuses player stats slot 29, and
`cinematic_portrait` is now a presence flag. This changes WC3's use and saved
meaning of those existing values without changing the generic stats wire
structure. WC3 save format 78 rejects older saves.

## Entity heading encoding

Protocol version 9 keeps `entityState_t.angle` two bytes wide but encodes its radian value as an unsigned
16-bit turn: 65536 steps span `2*pi`, rounding to the nearest step and wrapping negative/multi-turn input.
Decode the short as unsigned before converting back to radians. Quarter turns are exact; the maximum
rounding error is half a step, about 0.00275 degrees. Camera Euler vectors retain their existing degree encoding.

Versions through 8 scaled this radian field as if it held degrees (`angle / 360 * 65535`). That coarse,
non-periodic grid introduced a 0.2991-degree bias when SC2 shifted placed-object heading by a quarter turn
before serialization and restored its native model basis afterward. The wire meaning changed, so mixed
version 8/9 peers are rejected by the versioned connection request/reply. Earlier builds declared
`BZ_PROTOCOL_VERSION` but did not negotiate it. Struct layouts and save data
are unchanged. `net.entity_delta_preserves_radian_headings` covers signed, wrapped, cardinal and arbitrary
headings; `sc2_control.snapshot_preserves_authored_placement` exercises the codec and renderer together.
See [coordinate contracts](https://github.com/saschb2b/open-work-work/blob/main/AXIS.md).

`playerState_t.viewoffset` and `playerState_t.eyeoffset` are generic, game-evaluated transient offsets
of the look-at target and the derived orbit eye (camera shake). They follow Quake 2's `viewoffset` /
`kick_angles` split: the game module samples whatever waveform it owns once per server frame, the
values ride ordinary player-state deltas (no bytes while zero), and the client only interpolates the
previous and current sample before re-aiming the view. They are deliberately separate from
`vieworigin`, so game logic, input focus movement and camera getters keep reading a steady camera.
Protocol 15 briefly sent WC3 noise parameters (magnitude, velocity, `vertOnly`) and evaluated the
waveform in `client/cl_view.c`; protocol 17 replaced that with these offsets, and older peers are
rejected by the versioned handshake.

## Key files

| File | Purpose |
|------|---------|
| `common/net.c` | `NET_SendPacket`, `NET_GetPacket`, loopback buffers, UDP socket, `Netchan_*` |
| `common/net_interfaces.c` | This computer's IPv4 networks: LAN search targets, the network watch |
| `common/net.h` | `netadr_t`, `netchan_t`, `NETSOURCE`, public API |
| `common/main.c` | CLI parsing, `NET_Init`, mode selection |
| `server/sv_init.c` | `SV_ClientConnect` (loopback slot), `SV_DirectConnect` (UDP slot) |
| `server/sv_main.c` | `SV_ReadPackets` — OOB routing and per-slot dispatch; `SV_CheckTimeouts` |
| `server/sv_lan.c` | LAN discovery (`info`), map transfer, rejoin slots and tokens |
| `client/cl_main.c` | `CL_Connect`, `CL_ReadPackets`, the LAN list |
| `client/cl_rejoin.c` | Rejoin tokens in `<home>/rejoin.txt`, the rejoin connect and its map check |
| `server/sv_handover.c`, `server/sv_takeover.c`, `client/cl_handover.c` | A game that goes on without its host ([host transfer](host-migration.md)) |

## See Also

- [Epic Online Services integration](epic-online-services.md) — optional Internet transport, Battle.net entry point, credentials and verification requirements
- [Server-Authored UI Payloads](ui-payloads.md) — `svc_layout` frame payload contract and unsigned size-byte handling
- [Replays](replays.md) — the recorder's netchan tap (`netchan.tap`) and the `.owr` format
- [Fog leaks](fog-leaks.md) — which channels a player's fog filters, the open leaks and how to check a new message

## LAN lobby and startup

Waiting connections receive pending messages or `svc_nop` every 200 ms (`BZ_KEEPALIVE_MSEC`; why not Quake 2's second is in
[start-up over a lossy link](lossy-start.md#finding-out-about-a-loss)), including the listen server's loopback client. `ss_lobby` runs transport without advancing the simulation. Keepalives continue
for `cs_connected` peers while other players are already running the map; leaving the lobby uses the normal
disconnect/shutdown path ([leaving a LAN lobby](#leaving-a-lan-lobby)). The client's ordinary timeout remains enabled
for a vanished host.

Startup follows Quake II's client-requested pages: the loading screen for every client, and the configstrings and
baselines for the client on the host's own machine. Since protocol 83 another machine fetches those two as one packed
block ([start data](start-data.md)). Remote startup messages are
bounded by `BZ_SIGNON_SIZE` (1400 bytes, leaving UDP/IP header room within a 1500-byte LAN MTU); loopback
retains the engine message budget. `svc_mirror` asks for the next `configstrings <index>` or `baselines <index>`
page. The final baseline reply is `precache`, which opens the client registration gate, as the end of the block does;
registration then queues `begin`. Opening that
gate at the first baseline request would let registration and gameplay overtake the remaining entity pages.
The server runs these commands in `ss_game` alone (`in_game` in `server/sv_user.c`'s `ucmds`): a guest gets its player's
entity from `new`, so in a lobby nothing it sends reaches the game (`server_lobby_commands.*`).
The early loading presentation still puts its media before the eight binary loading-layout configstrings.

`SV_SetConfigString` does not queue live resynchronization while `ss_loading`: every connecting client fetches
those values through signon. Runtime changes in `ss_game` still mark the slot for broadcast. Broadcasting the
initial table as well as serving signon pages defeats the packet budget by filling a connected client's pending
message before its next request.

The September 10 reproduction used two macOS processes and `Maps/(2)PlunderIsle.w3m`. The idle host timed out
after 10,034 ms without server traffic. The remote configstring reply was 25,395 bytes and failed `sendto`
with `EMSGSIZE` (40); paging exposed 10,772 bytes of queued initial-table updates already included in that reply. A subsequent remote-only
world-registration crash resolved to `G_WorldReadFile` calling an uninitialized game import. A listen server
masks that boundary error because it initializes the game module before client registration. Since protocol 28 no
sequenced packet is sent as one oversized datagram ([netchan fragments](#netchan-fragments-protocol-28)); the paging
still matters, because a startup page that fits one datagram is lost or delivered whole.

An instrumented two-process audit of the same ROC map measured the complete configstring reply's table
at 14,612 bytes, including each entry's opcode, index and string terminator (excluding the early binary loading slots):

| Pool | Entries | Wire bytes |
|------|--------:|-----------:|
| Models | 54 | 2,066 |
| Sounds | 111 | 4,950 |
| Images | 129 | 7,301 |
| Font/size pairs | 7 | 173 |
| World/scope and other metadata | 7 | 122 |
| Total | 308 | 14,612 |

The original packet decomposes exactly as `10,772 + 14,612 + 11 = 25,395`: queued duplicate updates,
the table, and `svc_mirror` plus `"baselines"` and its terminator. These are indexed resource names and metadata,
not asset-file contents. After suppressing loading-time live updates, the audit observed zero pending bytes
at the first configstring request. The table volume is reasonable for the map's units, creeps, projectiles,
world models, sound sets and UI, but is not a minimal dependency list:

- Loading preparation registers 2 models, 59 images and 4 font styles (3,780 wire bytes). Its media is sent
  early and again in the complete table. Native `Loading.fdf` includes `StandardTemplates.fdf`; eagerly
  indexing these declarations accounts for 3,580 bytes of images, including unused button/scrollbar templates.
  A future reduction belongs in registration of consumed FDF resources, not filtering arbitrary network entries.
- Sixteen image entries (914 bytes) resolve to paths also used by other entries. They are distinct raw skin keys
  or a literal path versus a skin key, not repeated registrations of the same key. `SV_RegisterMedia` deduplicates
  raw keys; merging resolved paths would change their independently addressable configstring identity.
- `CS_WORLD` and `CS_ASSET_SCOPE` legitimately repeat the map path for different consumers; font sizes likewise
  require distinct entries. The figures above describe this map/edition, not a fixed protocol budget.

The pools hold every name of a map's data and not only those in use: 4,095 models, 8,191 pictures and 8,191 sounds
([what fills them](named-media.md#the-pools)). `SV_RegisterMedia` cannot recycle an occupied slot while retained layouts
still reference its number. Signon serializes only the names there are, and the renderer's own texture registry has no
limit.

A sound has a slot for every (file, alias) pair (`SV_SoundIndexAlias`): the game registers each variant of a row of
UnitAckSounds and UnitCombatSounds as `<row>#<variant>`, 3,330 in 1.29.2. The first pool of 1,024 was full 30 s into
Legion TD Mega 3.44, and every later sound, the map's own `QuestFailed` among them, was refused
(`SV_RegisterMedia: no room for the sound …`). The slot index is a short on the wire (`svc_sound`) and in
`entityState_t.sound`; the client's mixer table grows by itself. Test: `server_sound_index.*`.

Runtime resource publication is ordered with dependent UI payloads. `SV_RegisterMedia` marks a new slot unsynced;
`SV_QueuePendingConfigStrings()` appends those `svc_configstring` records to every current client before `PF_Unicast()` appends and
transmits the layout/window payload that may contain the new index. The regular frame-send path calls the same queue helper. Do not
restore deferred-only publication: an immediate unicast can otherwise reach the client one packet before the configstring it uses.

To repeat the audit, temporarily log nonempty entries and `SV_ConfigStringWireSize` at the first
`SV_Configstrings_f` request, then run the bounded paired reproduction below. The loading layout now travels
separately through `svc_loading_screen`; see the [loading transport contract](../games/warcraft-3/loading-and-assets.md#loading-screen-ownership).
Inspect raw keys as well as `ge->GetThemeValue` output to distinguish aliases from duplicate registration;
remove the instrumentation and rebuild afterward.

Reference implementations: [Quake II server sending](https://github.com/id-Software/Quake-2/blob/master/server/sv_send.c)
(`SV_SendClientMessages`) and [startup commands](https://github.com/id-Software/Quake-2/blob/master/server/sv_user.c)
(`SV_Configstrings_f`, `SV_Baselines_f`). These lifecycle rules use this engine's existing messages. Over UDP the pages, the
guest's requests for them, the lobby's setups and the HUD of a begin go on the reliable stream, so a lost packet costs a
moment and not the start: [start-up over a lossy link](lossy-start.md).

Regression coverage lives in `games/warcraft-3/tests/test_server_net.c` (idle loopback/UDP keepalives,
loading-time versus runtime updates, complete paged UDP configstrings/baselines) and `tests/test_net.c`
(the precache gate). `make test-server-net` requires permission to bind local UDP sockets.

WC3 builds `common/world_w3.c` into the executable with `BZ_CLIENT_WORLD`. The engine's `CM_LoadMapFormat`
therefore uses engine filesystem/allocation functions. The same WPM reader feeds either the client's terrain-cell
storage (placement previews) or the game's routing buffers; routing jobs and edict-dependent obstacle handling
remain in `common/routing.c`, compiled only into the game module. `CM_SetupPathMap` and
`CM_GetPathingFlagsAt` have client implementations for this reason. Do not fix remote registration by initializing
a local server, skipping WPM data, or guarding NULL game imports. The crash originally traversed
`CL_PrepRefresh -> CM_LoadMap -> G_WorldReadFile` with `gi.ReadFile == NULL`; compiling only the map-format reader
without its path-data consumer still reaches `G_WorldMemAlloc` through `CM_ReadPathMap` and crashes.

In-engine input tests must set client collision bounds explicitly: game test-world bounds are not the client world.
The `client_world` regression checks terrain-cell lookup, replacement, and teardown. `nm build/bin/openwarcraft3`
should show defined text symbols for `CM_LoadMapFormat`, `CM_SetupPathMap`, and `CM_GetPathingFlagsAt`.

Keep the implementations included by `games/warcraft-3/game/g_world.c` under hidden symbol visibility.
The executable and game deliberately own separate `world` records, map readers, and path buffers. ELF symbol
interposition otherwise redirects game calls to identically named executable functions. Linux CI diagnostics
confirmed `CM_SetupTestPathmap(64, 64, ...)` entered the client initializer and left game routing at `0x0` with
NULL storage, causing movement/footprint failures and a crash; macOS's normal symbol binding masked the error.
Hide the whole game world implementation, including its state, rather than only the two pathmap functions.
`wc3_pathfinding.terrain_flags_and_routing_share_game_storage` checks blocked/open replacement through both
flag and routing queries; the existing client-world tests independently exercise the engine copy. On Linux,
`readelf -Ws build/lib/libgame-wc3-test.so` should show game `CM_*` implementations and `world` as local symbols.

The Warcraft III host UI opens explicitly when the operator runs `lobby_start`. The LAN create screen uses
`lobby_prepare` to publish its map without requesting another screen transition. Lobby packets can open the
setup screen for a joining guest. While leaving that screen, packets cannot replace the pending destination.

### Leaving a LAN lobby

A LAN lobby's session lasts as long as its screen, as in the original: a host that leaves cancels the game. When the
game setup screen of a LAN lobby (`GameSetup_IsLanLobby`: not single-player Custom Game, `online_mode` 0) is left
for any other screen, `UI_RequestScreen` (`games/warcraft-3/menu/menu_main.c`) runs `disconnect`. Every route out
goes through it: the host's Cancel (`menu_startserver`, back to the LAN create screen) and Escape
(`menu_multiplayer`, the LAN list), a guest's Cancel and Escape (`menu_lobby_leave`), and a typed `menu_main`.
On the host, `CL_Disconnect_f` (`client/cl_main.c`) then calls `SV_Shutdown`, which sends each guest
`svc_disconnect`, closes the `NS_SERVER` UDP socket (`NET_ConfigSource(NS_SERVER, false)`), clears `svs.lan_session`
and leaves the server dead: `SV_NeedsFrame` is false, so nothing reads the server socket, no stale datagrams queue on
`game_port`, and `SV_LanInfo` answers no `info` query. Switching away from a LAN lobby to `menu_online` or
`menu_single_player_skirmish` runs `disconnect` before mutating `online_mode` or reusing `gameSetupScreen`, and
`LANJoin_Init` waits until `lanJoinScreen` is installed before probing so a leaving host's queued `disconnect` shuts
its server down before the browser broadcasts. Every lobby host command (`lobby_start_local`, `lobby_prepare`,
`lobby_start`) switches a non-dedicated client back to `NA_LOOPBACK` via `CL_UseLoopback()`, `CL_DisconnectInternal`
clears `cls.netchan.remote_address`, `CL_Disconnect_f` checks `SV_IsActive()` directly, and connecting to a remote
host shuts down any active local server (`#2780`: previously, hosting after any prior remote UDP/EOS session left
`remote_address` non-loopback so `CL_Disconnect_f` skipped `SV_Shutdown` and left a zombie lobby answering on LAN).
Once a lobby starts (`ss_loading`, or `ss_game` with `svs.lobby.active`), `SV_DirectConnect` refuses ordinary remote
connects (non-rejoin, non-observe) with `client_reject`, and re-hosting on a different map drops previous remote
lobby guests with `svc_disconnect`. Internet mode (`online_mode` 1) closes `NS_SERVER` and ignores LAN UDP `info`
queries. A host's `disconnect` in the lobby does not reset to the main menu; the menu that ran it picks the next
screen. Release 0.2.0 only changed screens, so the server kept running and stayed listed, the host's own list
included.

A guest whose host left or removed it gets `svc_disconnect`, or the client timeout (`CL_TIMEOUT_MSEC`, 10 s) when it
is lost, and `menu_disconnected`. The host keeps nothing of a guest it drops, so it can't resend the message: it sends
three copies at once (`SV_SendDisconnect`, `SV_UDP_DISCONNECT_COPIES`), and the guest has left by the second.
From a LAN guest's lobby `menu_disconnected` opens the LAN list with a `DialogWar3` box (`LAN_ShowLobbyClosed`: "You
were removed from the game, the game creator canceled it, or the connection was lost."); OK closes it. Anywhere else `menu_disconnected` still shows the main menu's disconnected box.

The Internet room (`online_mode` 1) keeps its own leave path (`CL_OnlineLeave`), and single-player Custom Game
(`lobby_start_local`, loopback only) keeps its lobby when Escape returns to the single-player menu.

An open LAN game list (`LANJoin_Refresh`, `games/warcraft-3/menu/screens/lan_join.c`) re-queries every
`LAN_REFRESH_MSEC` (2 s). `CL_LANRefreshServers` (`client/cl_main.c`) ages listed hosts instead of wiping the list on
each probe and drops any host that misses `CL_LAN_MAX_MISSED` (3) consecutive replies, so answering games do not
flicker and cancelled games leave an open list without reopening it. The interval counts the frame's milliseconds,
which `M_Refresh` (`games/warcraft-3/menu/menu_main.c`) hands each screen's `refresh`; it used to hand them the clock,
so past 2 s the list probed on every frame, a host answering four frames late (a loaded machine) was dropped and
listed again on every probe, and Join met an empty row (issue #2238, `test_menu_lan_refresh_clock.c`). `LAN_LoadGames`
keeps the player's selection by host address across refreshes while that host remains listed, and Join reads the
client's list again before it connects, so a row that left since the last frame is refused, never joined by its old
index. Discovery leaves the selection empty. In 1.29.2
Join Game stays enabled even on an empty list and shows NetworkStrings' `NETERROR_NOGAMESPECIFIED` until a row
is chosen. Up and Down leave the initial name edit alone. After a click the arrows, Home and End move the
highlight and Return joins that game. The LAN pair driver explicitly selects a row before pressing Join.

The list row counts occupied lobby slots. The selected game's player badge, suggested players, size, tileset and
preview come from the guest's copy of the map, read on selection and again when the screen reopens after a download.
In 1.29.2, selecting Lost Temple shows "FFA or 2v2", "Small" and "Lordaeron Summer". A path missing on the guest
shows its filename including extension, the unknown preview and three question marks. The Advanced Options
summary comes from the host in both cases.
To measure this with a single instance, advertise both paths to the LAN list on loopback and select each in turn.

The `info` reply (`SV_LanInfoText`, `server/sv_lan.c`) is `info\n` and a `\key\value` list: `hostname`, `mapname`,
`players`, `maxplayers`, `speed`, `slots`, `options` (the lobby's game options word, which only the game's browser
reads for the [observers tag](../games/warcraft-3/observers.md) and options summary, 0 for a running game), `host` (the host player's
name, the loopback client's, after whom the game's browser names the game; empty on a dedicated server), `open` (the
lobby's Open rows, from which the game's browser counts the taken slots; 0 for a running game), `version` and
`protocol` (the host's release and network protocol, [games of another version](lan-versions.md)), `session` (a unique
16-hex-digit 64-bit id generated per lobby in `SV_BeginLobby` and retained into `ss_game` so multi-homed hosts
deduplicate across interfaces and running-game replies on any interface evict the lobby row immediately, `#2780`),
and for a running game `game` and `away` ([rejoin](#lan-rejoin-protocol-29)). `CL_AddLANServer` reads each key by name
and a missing one reads as 0/empty, so keys are added without a protocol bump: an older client skips `session` and an
older host's games deduplicate by `address` (or `game` when running). When multiple interfaces answer with the same
`session` (or `game`), `CL_AddLANServer` keeps the primary address stable to avoid selection flapping, upgrades from
link-local `169.254.*` to a routable address, and fails over to a surviving interface if the previous one missed a
probe. Cached entries also clear on `game_port` change, on `CL_BeginLoadingMap`, and when unseen past
`CL_LAN_STALE_MSEC` (8 s) while the browser was closed.

Tests: `menu_fdf.lan_host_lobby_exits_end_the_game_and_keep_their_destinations`,
`menu_fdf.only_a_lan_lobby_ends_its_session_when_left`, `menu_fdf.lan_guest_whose_lobby_closed_lands_on_the_game_list`,
`menu_fdf.lan_browser_refreshes_periodically_keeps_selection_and_drops_cancelled_game` and `menu_lan_teardown.*`
(`make test-menu`) drive the real buttons, keys, timers and commands; `server_lan_session.*` (`make test-server-net`)
checks session IDs, socket teardown, `online_mode` filtering, map re-host guest disconnect and post-start admission
rejection; `client_session.lan_refresh_expires_silent_hosts_after_missed_probes`,
`client_session.lan_list_deduplicates_multi_interface_replies_by_session_and_game` and
`client_session.lan_list_clears_stale_entries_on_port_change_map_load_and_elapsed_time` (`make test-wc3-engine`)
check multi-interface deduplication, failover and stale-cache expiry;
`process_client_session.host_lobby_leave_unlists_the_game`,
`process_client_session.lan_expiry_drops_cancelled_host_from_open_list` and
`process_client_session.hosting_after_remote_session_uses_loopback_and_shuts_down_on_leave`
(`make test-wc3-map-launch`) host a UDP lobby, list it with a real `info` query, verify loopback switching after a
remote session, and check that leaving shuts down the server and closes the UDP port.

A slot is published as `lobby_slot <slot> <visible> <map_player> <type> <race> <team> <color> <difficulty>
<handicap> <name>`. `difficulty` is the game's AI level (Warcraft III's `aidifficulty`: 0 Easy, 1 Normal, 2
Insane) and `handicap` the percent of hit points the player's units get; `SV_LobbySetSlot` refuses a handicap outside
1..100. `svc_lobby_setup` carries both as one byte each after `color` (protocol 31), and `SV_ApplyLobbySettings`
copies them into the map player, where the game reads them at spawn (`G_InitMapPlayerSlot`); a player no slot names
keeps 0, which the game reads as its defaults (100%, Normal).

`race` is `playerRace_t`: 0 Random (the setup screen's default unless the W3I fixes the settings), 1 Human, 2 Orc,
3 Undead, 4 Night Elf. The map player keeps the slot's race, so the loading screen shows Random and
`IsPlayerRacePrefSet(RACE_PREF_RANDOM)` holds. A playing slot left at Random plays a race drawn at the start
(`G_StartRace` in `g_spawn.c` sets `player_t.race`, which `GetPlayerRace` answers). Before that, such a player
played no race, and melee maps gave it Blizzard.j's `MeleeStartingUnitsUnknownRace`: twelve sheep and no base.
`process_map_launch.random_race_becomes_a_race_at_start` (`make test-wc3-map-launch`) launches through the lobby
with a Random human slot and a fixed Orc computer slot.

The host's Advanced Options are one word, published as `lobby_options <bits>` after `lobby_config` (protocol 45).
`svc_lobby_setup` carries it as a long after the speed byte, `lobbyState_t.options`, and the engine never reads it:
`SV_ApplyLobbySettings` copies it into `mapInfo_t.lobbyOptions` and the game starts its map flags with it. For
Warcraft III the bits are 1.29.2's map flags, measured and explained in
[lobby options](../games/warcraft-3/lobby-options.md). `lobby_options` is refused during the start countdown, as the
other lobby commands are.

Single-player Start uses `lobby_start_local` before publishing slot settings and issuing `map`. This starts
a fresh loopback lobby even if the previous LAN lobby used the same map. It drops remote clients and closes
the server UDP socket. Ordinary LAN starts still reuse same-map lobbies and carry connected clients into the map.

LAN broadcast discovery (`NET_BroadcastTargets` in `common/net_interfaces.c`) enumerates active broadcast-capable IPv4
interfaces (`getifaddrs` on POSIX, `WSAIoctl(SIO_GET_INTERFACE_LIST)` on Windows) and sends `info` to every unique directed
subnet broadcast address plus `255.255.255.255`, so multi-homed hosts (docked Steam Decks with Ethernet + Wi-Fi, VPNs,
or Docker bridges) find each other even when the default route points elsewhere. It is covered by
`net_broadcast.deduplicates_subnets_and_skips_loopback_and_zero` (`make test-core`) and end to end by
`process_client_session.lan_broadcast_discovers_udp_lobby` (`make test-wc3-map-launch`, part of `make test` on Linux
CI): it hosts a UDP lobby, calls the real `CL_LANRefreshServers` (`NA_BROADCAST`), and verifies the discovered entry's
map, players, speed and slots. On a runner whose network refuses or drops `255.255.255.255` while unicast `127.0.0.1`
reaches the same lobby, the test logs an explicit `SKIP` reason rather than failing or passing silently. Windows CI
runs `make test-windows`, which does not build or run `test-wc3-map-launch`.

### Network changes while the game runs

Both UDP sockets bind `0.0.0.0`, so a network that appears later (a VPN switched on, Wi-Fi joined) needs no new socket:
the host answers on it at once. The search was the part that could miss it (issue #2902). It kept at most 16 targets,
so on a PC with more adapters (virtual machines, containers, several VPNs) the adapter added last was left out without
a word, and `255.255.255.255` with it. On Windows the 16-entry buffer makes the whole `WSAIoctl` call fail, which
leaves `255.255.255.255` alone, sent through one adapter. The list now holds `NET_MAX_INTERFACES` (128) networks, logs
when that overflows and always keeps a place for `255.255.255.255`.

`NET_WatchInterfaces` reads the networks once a second while a UDP socket is open. A change is logged ("NET: the
network changed, this computer is now at ...") and raises the serial of `NET_LocalAddresses`, the menu's
`LAN_Addresses`:

- An open LAN list searches at once instead of at its next 2 s refresh (`LANJoin_Refresh`).
- The host's lobby writes the addresses into its chat when it opens and again on each change, and says that a started
  game leaves the list (`screens/game_setup_network.c`). 1.29.2 names no address. The chat is where 1.29.2 reports what
  happens to a lobby, and the pane under the map is full once the Advanced Options are listed. Only the host sees the
  lines; nothing is sent.

Networks without broadcast (point-to-point tunnels such as WireGuard) are neither searched nor named, as no LAN search
crosses them. Neither is an idle Linux bridge, nor a `169.254` address beside a real one. Android and the browser do not
list their networks, so the lobby stays silent there. A connected guest whose own address changes still has to rejoin.

Measured on Linux with two game processes in two containers on separate networks, the host's lobby open and the
guest's LAN list open on a container with 20 dummy adapters. Connecting both to a third network (`docker network
connect`) listed the game after 0.9 s; the build before the fix had not listed it after 15 s. Windows is compiled
(MinGW) but not measured.

Tests: `net_broadcast.*` (`make test-core`) and `menu_lan_network.*` (`make test-menu`).

For a bounded two-terminal reproduction, write a host script and start the second terminal during its wait:

```sh
python3 - <<'PYLAN'
from pathlib import Path
Path('/tmp/lan-check.cfg').write_text(
    'wait\n' * 10 +
    'lobby_start "Maps/(2)PlunderIsle.w3m"\n'
    'lobby_config 2 2 PlunderIsle\n'
    'lobby_slot 0 1 0 1 1 0 0 1 100 Host\n'
    'lobby_slot 1 1 1 0 1 1 1 1 100 Open\n' +
    'wait\n' * 600 + 'map "Maps/(2)PlunderIsle.w3m"\n')
PYLAN
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc +set vid_hidden 1 +com_maxfps 30 +com_frame_limit 1500 +exec /tmp/lan-check.cfg
# Second terminal, after the host prints "Lobby initialized":
build/bin/openwarcraft3 -data 'data/Warcraft III' -roc -connect 127.0.0.1:27910 +set vid_hidden 1 +com_maxfps 30 +com_frame_limit 1500
```

Use an installed melee map path on both processes. `127.0.0.1` exercises UDP; `localhost` selects the in-process
loopback transport. Omit the final `map` command to verify an idle lobby. `+set vid_hidden 1` is required for a
hidden window; `+vid_hidden 1` alone can be parsed too late to hide it. Mac display access and local socket
permissions are required even for these hidden runs. Both peers must run the updated binary for `svc_nop` and
the final `precache` handshake.

Verification on September 10: a bounded idle lobby survived 800 frames at 30 fps (about 26 seconds); the
PlunderIsle UDP guest and host both sent `begin`, the server called `G_ClientBegin` for players 0 and 1 at distinct
start locations, and both processes exited normally. `make test` passed 2,927 tests / 61,017 assertions.

For hidden-window gameplay screenshots, set `cl_camera_edge_scroll` to `0`; otherwise the inactive window's
pointer can pan the camera into unexplored fog. For a command-line guest, also use
`+set cl_start_menu menu_ingame +screenshot 5`: `CL_Connect` defers the startup command tail until the first
active frame, so the default queued `menu_main` would otherwise reopen after loading. This CLI-only diagnostic
setting is unnecessary when joining through the LAN menu. Final engine screenshots confirmed the blue guest
and red host at their respective bases with terrain, units, fog, and HUD visible.

## Lobby start countdown (protocol 44)

The host's Start Game counts 5..1 in every player's chat before the map loads, as retail does. The retail
measurements, the wire bytes, the server's locks and the tests are in
[the lobby start countdown](lobby-start-countdown.md).

## Lobby picks (protocol 46)

Each player picks its own race, team, colour and handicap: a guest sends `lobby_pick`, which the server checks against
what the host's game allows for that slot (`lobby_picks`) and the colours in play. The retail measurements, the wire
bytes, what is refused and the tests are in [lobby picks](lobby-picks.md).

## Lobby observers (protocol 47)

Under Full Observers or Referees a slot's team byte may be `LOBBY_TEAM_OBSERVER` (255) and its picks
`LOBBY_PICK_OBSERVE`: the observer and referee rows. The load seats such a player on its map player in no team, and
the game makes it an observer. Retail's behaviour and the flow are in
[observers and referees](../games/warcraft-3/observers.md).

## Shared seats (protocol 67)

A lobby slot's team byte may be `LOBBY_TEAM_SHARED` (254): the row plays the map player of the row that plays it.
Every connection of one player is seated on the game's one client entity for it; `PF_Unicast`, owner sounds and
minimap pings go to each (`FOR_SEAT_CLIENTS`), and a connection's drop reaches the game (`ClientDisconnect`, rejoin
holds) only when it was the player's last (`SV_SeatShared`). Each connection of a shared seat is a view of the client
(`client_t.view`, the first to begin is 0): the server names it to the game around that connection's input, commands,
begin, snapshot and game datagram (`game_export.ClientView`, `SV_ClientView` in `server/sv_send.c`), and the game sends
what follows one machine's selection or camera to that machine alone (`game_import.UnicastView`); the wire is unchanged.
A running game's level change (`SV_Map` from `ss_game`) carries the remote connections on the local client's player
(`SV_SeatGuest`): each is asked to connect again on the player the local client gets in the next map, as a lobby's
clients are at its start; any other remote connection gets `svc_disconnect`.
A shared seat's remote connection gets the player's rejoin token when it begins, as a player of its own does (one
token per player: the first remote machine's). Its drop neither holds nor gives up the player, and the token stays
until the game ends, so a rejoin carrying it seats it on the player again whenever it comes back; the game is told
nothing, since its player never left (`SV_RejoinBegin`, `SV_RejoinDrop` in `server/sv_lan.c`).
The co-op campaign uses it: [co-op campaign](../games/warcraft-3/coop-campaign.md).

## Observers joining a running game

A running LAN game whose game takes a late observer (`ge->ObserverSeat`, the host's Join In Progress) appends
`\observe\1` to its `info` reply, and every client lists it. Joining sends the ordinary connect with
`\name\<name>\game\<id>\observe\1`; `SV_DirectConnect` hands it to `SV_ObserveConnect` (`server/sv_observe.c`), which
refuses with `client_reject` and a reason, or gives a new `client_t` the map player the game seated the observer on,
and the client goes through the rejoin's signon (map download if needed, `new`, loading screen, `begin`). The server
never offers a number a client holds or a rejoin token names. No message and no field changed, so no protocol bump:
an older client skips the key, and an older host never sends it. The game's side and the tests are in
[observers and referees](../games/warcraft-3/observers.md#joining-a-game-in-progress).

Under the host's Observer Delay such an observer is a delayed client (`server/sv_delay.c`): from its `begin` on, what
the game unicasts and multicasts it goes into a delay line (`SV_ClientMessage`) with the game datagram and a snapshot
a builder client makes of the world now, and the record comes out `delay` of real time later through
`SV_QueueFrameWithDatagram`, under the frame number and game time it was built for (`clientFrame_t.time`). Its
acknowledgements and delta bases are the ordinary ones over the released frames. Configstrings and its own camera stay
live. The wire did not change, so no protocol bump: the delay is two more bits of the lobby's options word
([broadcast delay](../games/warcraft-3/observers.md#broadcast-delay)).

## Chat targets (protocol 48)

The message box has two prompts, one per line editor: `UI_STAT_CLIENT_MESSAGE_TEXT` strings whose frame value names
the editor (0 for Enter's `messagemode`, 1 for Shift+Enter's `messagemode2`, which sends `say_all`). The game sends a
chat line only to its recipients' clients. Retail's targets and the flow are in [chat targets](../games/warcraft-3/chat.md).

## Minimap without fog (protocol 56)

`playerState_t.rdflags` may hold `RDF_NOMINIMAPFOG`: the minimap draws no fog while the world view keeps it. Warcraft
III sets it under `iseedeadpeople` ([chat cheats](../games/warcraft-3/chat-cheats.md#iseedeadpeople)). A v55 client
fogs its minimap there.

## Peers

Protocol 82. What other players let a client see of their screens while they play, for a game that has such a feature;
Warcraft III's is [Ally Plans](../games/warcraft-3/ally-plans.md). Two parts, neither of which goes out unless
somebody watches:

- **Client to server.** `clc_input` has the action `BZ_INPUT_POINTER`: a byte (on the world or not) and two shorts, the
  ground point in world units. The client sends it only while the game holds `CURSOR_INPUT_REPORT` in the player's
  `UI_PLAYERSTAT_CURSOR_FLAGS`, and never while the player's own `cl_share_plans` is 0, whatever the host asks. It goes in
  the unreliable part's packet like camera input: at most one each 100 ms, repeated once a second at rest because a lost
  one is not sent again.
- **Server to client.** The game datagram's header word has the flag `BZ_GAME_DATAGRAM_PEERS` (0x1000, so the weather
  count is down to its low 12 bits). The section stands after the tints and before the terrain mask: a `peersHeader_t`,
  then its `peerPointer_t`, `peerGhost_t` and `peerMark_t` records (`common/peers.h`). It is the whole of what this
  recipient is shown; a frame without the flag means that nobody shows it anything. A section that is not whole ends the
  frame's parsing with a log line.

The records hold what is drawn and where, never why: colours, alphas, configstring indices and world points. The client
moves a pointer on from where it is drawn to the newest sample in 150 ms, one and a half frames. Over the time since the
last frame, as it was at first, a frame that came early or late made the pointer rush and then stand still.

A v81 client would read the flag as 4096 weather effects, and a v81 server would refuse the input action.

## Tooltip placement (protocol 76)

A leading `UI_TOOLTIP_NEAR_SOURCE` byte (0x11) in a frame's tooltip string selects a compact box anchored to the
source frame's resolved rectangle. The client strips this byte before filtering detail and measuring text. Without a
source rectangle, such as on the gamepad radial, the client uses the presenter's box. The string and frame still
use their existing wire encoding. A v75 client would display the byte as part of the text and depend on its own
detail option for placement.

## Tooltip detail (protocol 55)

A frame's tooltip text may hold `UI_TOOLTIP_DETAIL_BEGIN` and `UI_TOOLTIP_DETAIL_END` (bytes 0x0e and 0x0f) around the
part the client hides while the player's `cl_enhanced_tooltips` is 0 ([Enhanced
Tooltips](../gameplay-and-sound-options.md#enhanced-tooltips)). The game writes both forms in one text, so each
player's client chooses for itself and the server needs no setting of the player's. A v54 client draws the bytes as
boxes and shows the detail.

## Window refresh (protocol 49)

A window's flags may hold `UI_WINDOW_REFRESH`: the client replaces the open window of that id (or unique class) and
drops the packet when none is open, so the server can update a dialog another player's action changed without
reopening one its player closed. A multiplayer pause uses it to turn every open game menu's Pause Game into Resume
Game ([multiplayer pause](../games/warcraft-3/pause-and-modal-ui.md#multiplayer-pause)). A v48 client would open the
window instead.

## Minimap ping kinds (protocol 53)

`svc_minimap_ping`'s flags byte may hold `MINIMAP_PING_ALERT` (an attack alert), and a signal ping now carries
`MINIMAP_PING_EXTRA_EFFECTS` as `PingMinimapEx(..., true)`'s does. The client hands both to `re.DrawMinimapPing`, whose
game renderer picks the ping model's sequences
([the ping's model](../games/warcraft-3/alerts-and-minimap-pings.md#the-pings-model)). A v52 client opens both as
plain pings.

## Save transfer (protocol 52)

The host sends a multiplayer save to another machine with `svc_save_offer` (`[byte gameStorageKind_t] [string name]
[long packed] [long size] [long crc]`) on that client's reliable stream; the client fetches the bytes with the
connectionless `getsave <protocol> <offset>`, answered with `savedata\n` pieces shaped as the map transfer's below
(`SV_XferSend`, one receiver in `client/cl_mapxfer.c`), and says `saveready <crc32>` when it has stored them whole.

Since protocol 83 the pieces hold the file packed with zlib at its fastest level (`SV_XferPack`, `server/sv_xfer.c`,
[why that level](host-migration.md#compressed-size)): a save of 42 MB crossed as 826 KB, and what took 38 s from one
program to another on the same machine takes under a second
([#3030](https://github.com/saschb2b/open-work-work/issues/3030)). The same save is 5 MB
[since version 356](../games/warcraft-3/automatic-saves.md#what-a-save-costs) and crosses as 446 KB. The offer states
the packed size, the file's own size and its CRC-32. The client unpacks each piece as it comes, so a save is never whole
in its memory, and stops with a log line at more bytes than the offer announced. Damaged bytes are asked for again from
the start.

The game decides who gets which save (`gi.SendStorage`); the flow, retail's rule and the tests are in
[multiplayer save and load](../games/warcraft-3/multiplayer-save-load.md#copies-on-the-other-machines). A v51 client
would stop at the message. The same offer carries the game's replay (`GAME_STORAGE_REPLAY` "LastReplay"), which a
guest stores as its `<home>/replays/LastReplay.owr` ([replays](replays.md#what-is-recorded)); a client that knows only
multiplayer saves logs the offer and refuses it, so the kind needed no protocol bump.

Protocol 65 adds the [guest's local replay chooser](replays.md#save-replay). A v64 client would forward its actions.
Only `LastReplay` is a valid replay offer. A matching receipt releases the offer and calls `ge->ClientStorageReady`
for that player. While leaving the score screen, `SV_TakeSessionTransition` keeps a transition queued until every
replay offer completes or the recipient disconnects, for 2 seconds at most (`REPLAY_EXIT_WAIT_MS`,
[why](replays.md#the-hosts-copy-on-the-guest)).
Ordinary save transfers never hold the transition. The shared download writer discards stale partial files and
creates a fresh `.part` file exclusively so a link cannot redirect the incoming bytes into an existing replay.

## User text (protocol 54)

A game may give the universal client a text of the player's own to send before `begin`: `CL_GameUserText` returns
it, and `CL_SendUserText` (`client/cl_user_text.c`) writes `clc_user_text` (`[long size] [size bytes]`) on the reliable
stream beside the camera preference; a text over `BZ_USER_TEXT_MAX` (128 KB) is logged and not sent. The server hands
it to the game for the client's player (`ge->ClientUserText`); a size past the message's end or the cap ends the
message, as a truncated input does, and a client with no player yet has the text skipped. Warcraft III sends the
player's `CustomKeys.txt`, which 1.29.2 read on each machine and the host's game needs for a guest's card
([custom keys](../games/warcraft-3/custom-keys.md#where-it-is-read)). A v53 server would stop at the message.

## LAN map transfer (protocol 27)

A LAN game works like the original: a player who joins a lobby without its map downloads it from the host, and the
host can start only when everyone has it. Both sides live outside the netchan, so a 25 MB map never competes with
lobby traffic. An Internet game uses the same messages over EOS P2P, with its own piece size, window and re-ask time
(`NET_MapXferPace`; [Epic Online Services, Maps](epic-online-services.md#maps)); the figures below are UDP's.

1. The client parses every lobby setup (`CL_ParseLobbySetup` → `CL_MapTransferLobby`). If `FS_OpenStream` finds
   the lobby map, the client takes its CRC-32 in 64 KiB pieces (`FS_CrcStream`) and confirms at once with the
   reliable command `mapready <crc32> "<path>"`. Otherwise it starts a download, but only for a safe path
   (`FS_UserMapPathValid`: below `Maps\`, a map extension, no `..` and no drive or reserved characters).
2. The client asks with the connectionless `getmap <protocol> <offset>`. The host (`SV_MapTransferRequest` in
   `server/sv_lan.c`) answers connected clients only, and only with the current lobby or game map. It sends up to
   `BZ_MAPXFER_BURST` (32) packets: `mapdata\n`, then u32 file size, u32 CRC-32, u32 offset and u16 length
   (little-endian), then up to `BZ_MAPXFER_CHUNK` (1200) bytes, which keeps each datagram under a 1400-byte MTU. A
   zero size means the host cannot send the map. The host keeps the map open as an `fsStream_t` (a loose file, or
   an archive member such as a Setup.mpq map) and reads each burst from it when it is asked for.
3. The client keeps only the packet that continues its contiguous `received` offset. It asks again when a burst
   ends, or after `BZ_MAPXFER_RETRY` (250 ms) without a new piece, so lost packets cost one round trip. Each piece is written at once to
   `<home>/<host path>.part` (`FS_CreateUserMap`) and added to a running CRC-32. Progress goes to the host as
   `mapprogress <percent>`, and the host announces it in the lobby chat in 25% steps.
4. With every byte in, the client compares its CRC-32 with the host's. A damaged copy is deleted and asked for again
   from offset 0. A good one is renamed into place (`FS_CloseUserMap`). For example, `Maps\Download\x.w3x` lands
   in `~/.local/share/warcraft-3/Maps/Download/`. The filesystem searches `<home>` after the data folders
   (`FS_AddUserMapsDirectory`), so the received map resolves under the host's path. The client then sends
   `mapready`.
5. The host records each client's confirmed path (`client_t.map_ready_path`), but only when it names the lobby map
   and the CRC matches its own copy. The server's stringcmd tokenizer splits at spaces and quotes, so
   `SV_MapReady_f` joins the arguments after the CRC with single spaces, as `lobby_say` does: map-browser paths such
   as `Maps\epicwar\Footmen Frenzy Forever\...` have spaces. A path that still differs is logged ("a player has X,
   not the lobby map Y"); a different CRC is announced ("has a different version of this map").
   `SV_LobbyUpdateWaiting` refreshes the `sv_lobby_waiting` cvar before every lobby broadcast. While it is above
   zero, the host's setup screen keeps Start disabled. `SV_Map` refuses a lobby start as a safety net.
6. The broadcast after `mapready` names the same path the guest's screen already shows. `GameSetup_UpdateLobbySetup`
   reads the map again while it has no map info, not only when the path changes. Before #1203 a guest kept the
   unknown map's empty preview, question marks, missing force headings and bare Open rows until Start.

**Map size.** Neither side holds the map in memory, and the wire fields are 32-bit, so the only bound is
`BZ_MAPXFER_MAX_SIZE` (2 GiB − 1). It is a sanity check, not a limit on real maps, which reach a few hundred MB: a
joiner refuses a larger stated size before it writes a byte and logs "the host states N bytes for PATH, more than
any map"; a host does not serve a larger file ("cannot serve PATH (N bytes, at most M)"). File offsets then stay
within the 32-bit `long` that Windows' `fseek` takes. The bound used to be 128 MiB, because both sides held the whole
map in memory (the joiner allocated the size the host stated); a 177 MB map could not be sent. The map browser uses
the same bound ([map browser](../map-browser.md)). This changed no wire field, so the protocol version stayed 29. A
0.1.0 host or joiner still refuses maps over 128 MiB ("The host cannot send this map"), and a 0.1.0 host never takes
`mapready` for a path with a space.

Measured on 2026-12-01: a 25.5 MB map moved between two processes on one laptop in about 25 s, and the copy was
byte-identical. A 245 KB map reached a Steam Deck over WiFi in well under a second. One request moves one burst
(about 38 KiB), so the time grows with the map's size and the round trip. `tools/lan_pair.py` runs the whole flow
with native, Wine and SSH instances (see [Checks by change](../checks.md#checks-by-change)).

Tests in `games/warcraft-3/tests/test_server_net.c` run host and joiner in one process, each with its own folder,
handing every datagram to the other side's real entry point: `server_net.lan_map_transfer_sends_a_map_larger_than_128_mib`
(134 MB, byte for byte, then `mapready` for a path with a space through `SV_ParseClientMessage`) and
`server_net.lan_map_transfer_refuses_a_size_no_map_has`. `user_maps.*` in `test-commands` cover the `.part` file and
`FS_OpenStream` on a loose file and on an archive member.

## Player numbers (protocol 32)

`MAX_PLAYERS` is 28, 1.29's layout: players 0-23, the neutrals 24-27 (`common/mapinfo.h`). `MAX_CLIENTS` equals it
(it was 24 beside 16 players), so every player number has a game client. What moved on the wire: `CS_PLAYERSKINS`
holds 28 entries, so `CS_GENERAL` and every configstring after it start four places later;
`svc_lobby_setup` can carry 24 slots and colours 0-23; the loading screen's per-player progress rows
(`UI_STAT_LOADING_PLAYER_PROGRESS`) are 223-246 for players 0-23 (`UI_LOADING_PLAYERS`), where they were 231-246. Map numbering and the classic 12-slot translation are in
[Reforged-era maps](../games/warcraft-3/reforged-maps.md#player-slots).

## Entity numbers and entity sounds (protocol 30)

`MAX_GAME_ENTITIES` is 32,768 (`common/shared.h`). Every doodad and destructable a map places is a static-scenery
entity (`SVF_STATIC_SCENERY`, `SP_SpawnDoodad`), and they spawn before the map script creates its units: Elder Siege
Defense places 16,149, so with the old 16,000 the script's units never spawned and the game showed only black (the
player owned nothing that sees). An entity number travels as a 16-bit short that `MSG_ReadEntityBits` reads signed,
so 32,768 is as far as the encoding goes (a static assert holds it). Unused slots cost no measurable memory: Lost
Temple's working set was 462 MB at 16,000 and 455 MB at 32,768 (Windows, release build).

`svc_sound` with `SND_ENT` carries the entity number as a whole short (read unsigned) and then the channel as a byte.
Until protocol 29 the two were packed into one short, `(number << 3) | channel`, which kept 13 bits of the number:
an entity above 8191 made its sounds at another entity's place. `entity_sound_carries_every_entity_number`
(`make test-server-net`) and `client_sound.entity_sound_reaches_mixer_for_every_entity_number` (engine tests) cover
both ends up to the last slot.

## Sound bus gain (protocol 74)

`svc_sound_bus_gain` carries a sound bus byte and a linear gain byte from 0 to 255. It is a reliable
per-recipient presentation message. The client multiplies that bus's user gain by the received value
divided by 255, starting at full gain for a fresh client state.

Since protocol 80 a target from `S_BUS_COUNT` through `S_GAIN_COUNT - 1` addresses the corresponding
zero-based `soundPolicy_t.group`. Its gain multiplies the user bus on every mixer block. A sound without
a policy stays independent. The replay parser restores these gains during seeks. Snapshot loops already
carry the recipient's combined gain in `sound_damp` and need no policy packet.

## LAN rejoin (protocol 29)

In the original game a LAN player whose game crashed, or whose PC died, was out for good. Here the game goes on
without them and holds their slot, and they come back from the LAN list into their own slot with their units, gold
and everything else the game kept running for them.

**Identity.** When a remote (`NA_IP`) player first begins (`SV_Begin_f` -> `SV_RejoinBegin`), the server gives its
map-player slot a random 64-bit token and sends `svc_rejoin` on the reliable stream: this game's id
(`svs.rejoin.game`, new at every `SV_Map`) and the token, each as 16 lowercase hex digits, and the player's name as
the host sanitized it (the name a rejoin must repeat). A rejoin gets the same again. The client keeps them in `<home>/rejoin.txt` (`client/cl_rejoin.c`): one tab-separated line per game with the
game id, token, host address, the name it joined with and the map path, newest first, the last `BZ_REJOIN_KEEP` (8)
games. Only the token's owner can take the slot: a connect needs this game's id, the token and the same player name.

**Lost players.** `SV_CheckTimeouts` now covers games too: a playing (`cs_spawned`) UDP client that sent nothing for
`BZ_GAME_TIMEOUT_MSEC` (20 s; it acknowledges ten snapshots a second) is dropped. A client still loading is never
timed out (a big map keeps it busy). The other way round, a guest on the loading plaque waits for its host up to
`CL_LOADING_TIMEOUT_MSEC` (2 minutes, as long as the plaque itself) instead of 10 s: the host loads the map, and a
saved game after it, on its main thread and sends nothing meanwhile, which on a busy machine passed 10 s and made
every guest leave the starting game (#883; `client_session.a_loading_guest_waits_for_a_host_still_loading`).
`SV_Map` sends every guest the loading screen and `CS_WORLD` (`SV_SendLoadingScreen`) before `ge->LoadMap`; the
guest's `CL_BeginLoadingMap` starts the plaque (its log: `UI_SetScreen: game-setup -> (null)`), which selects the
long limit. The host's `Com_PumpMapPresentation` during the load only draws its own plaque and services no guest, and
its `SV_CheckTimeouts` runs after `SV_ReadPackets`, so the guests' packets queued meanwhile count. A large map does
the same as a busy machine: (4)WarChasers' guest left this way before the fix (#695). `tools/lan_pair.py --guest
native --slow-host 15` freezes the host (SIGSTOP) for 15 s once every guest is on its plaque and checks that they
wait and spawn; with the 10 s limit on the plaque the guest logs `Connection to host timed out.`
A client never gives up a server of its own, on loopback, while that runs. When the whole process stood still for more
than 10 s, as on a computer that hangs, the client's next frame comes before the server's: unless a snapshot was waiting,
a host or a single player landed in the menu ("You were disconnected from the game.") and the game ran on without them,
in three of four tries with 12 s of SIGSTOP (`process_client_session.a_stall_does_not_end_ones_own_game`).
`SV_DropClient` calls `SV_RejoinDrop` before the lobby forgets the player, so a
timeout and a `disconnect` (the window closed, Quit) both leave the slot waiting (`rejoinSlot_t.away`) for
`sv_rejoin_minutes` (default 10, archived). The game hears `ge->PlayerConnection(player, PLAYER_CONNECTION_LOST,
minutes)` after its usual `ClientDisconnect`. A guest lost before it ever began has no token and can never come
back, so its slot is given up at once. The host's own loopback player and EOS players are never held.

**Discovery.** `SV_LanInfo` keeps answering `info` for a running game and appends `\game\<id>\away\<n>` (n slots
waiting). The client lists a running game only when `rejoin.txt` holds a token for that id; it then shows as "(in
progress - rejoin)". Other running games are left out, like the original's LAN list, and a lobby entry whose game
started without us drops off the list.

**Rejoining.** Joining that entry sends the usual connect with
`\name\<stored name>\game\<id>\rejoin\<token>` (`CL_RejoinUserinfo`). `SV_DirectConnect` hands every connect with a
`rejoin` key to `SV_RejoinConnect`, before the address lookup:

1. `SV_RejoinFind` checks the game id, the token and the name. A mismatch, or a slot already given up, is answered
   `client_reject <protocol> <attempt>\n<reason>`; the client disconnects and the main menu's box shows the reason
   (`cl_reject_reason`) instead of a 10-second timeout.
2. A repeat of the same attempt only repeats the reply. Otherwise the player's old connection gives way: a live one
   the host has not timed out yet is dropped (LOST), and any zombie at the same address is freed, so it cannot shadow
   the new slot in `SV_FindClientByAddr`. When the restarted game got the old connection's port again, the old
   connection is dropped without `svc_disconnect`, which the new game would take for its own.
3. A new `client_t` gets the map player and lobby slot, a fresh netchan and `lastframe = -1`, and the slot is claimed
   (`SV_RejoinClaim`). The hold starts again from the claim, so a rejoin that dies while loading gets the full time
   once more, but only the token's owner can keep the slot from being given up.
4. The client skips the lobby. On `client_connect` (`CL_RejoinSignon`) it sends `new` at once, or, when the map from
   `rejoin.txt` is not here (another PC, a cleared folder), first fetches it with the `getmap`/`mapdata` transfer
   above and sends `new` when the download is written (`CL_RejoinMapReady`).
5. The ordinary signon follows: loading screen, configstrings, baselines, `begin`. `ClientBegin` rebuilds the HUD,
   fog and dialogs for the player, `ge->PlayerConnection(..., RETURNED)` follows, and the first snapshot is full.

**Given up.** `SV_RejoinFrame` (called from `SV_CheckTimeouts`) gives up a slot that waited longer than
`sv_rejoin_minutes`; a rejoin still loading at that moment is dropped. `sv_rejoin_minutes 0` gives up at once, as the
original did. The game hears `PLAYER_CONNECTION_GONE` once, and later rejoins are refused.

**What the game does** (`G_PlayerConnection`, `games/warcraft-3/game/core/g_main.c`):

By default the match keeps running. Set `sv_rejoin_pause 1` in the host console before a disconnect to
wait for active players. The game pauses when the host detects the loss. Observers and players whose
game is already decided never start a wait. With `sv_rejoin_minutes 0` the server skips LOST entirely.
The map decides unit control when the slot expires.

`G_RejoinPause` in `g_pause.c` tracks missing player numbers in `level.pause.waiting`. The last RETURNED
or GONE ends this pause. Slot timeouts use real time, so they keep counting. **F10 → Resume Game**
clears the wait early without releasing any slots. Waiting uses no player timeouts and cannot end
a manual or scripted pause. The table describes the default setting.

| Report | What the players see | Game state |
|---|---|---|
| `LOST` | "X has lost the connection. Their slot is held for N minutes; they can rejoin from the game list." (a player already defeated or victorious: "X has left the game.") | The slot stays a playing slot. Units keep their orders and keep fighting; nothing is handed to allies; `GetPlayerSlotState` stays `PLAYER_SLOT_STATE_PLAYING`; no `EVENT_PLAYER_LEAVE` |
| `RETURNED` | "X has rejoined the game." | The returning player's camera goes to its start location |
| `GONE` | "X has left the game." | `playerScript_t.left`: `GetPlayerSlotState` says `PLAYER_SLOT_STATE_LEFT`, and `EVENT_PLAYER_LEAVE` runs the map's own leave rules (Blizzard.j melee shares units with allies or defeats the player; Footmen Frenzy and the like do their own thing) |

Retail fires the leave event as soon as the connection is gone. Here it fires only when the slot is given up: a leave
trigger usually removes the player's units or hands them out, which would leave nothing to come back to. A map that
counts players by slot state sees a player who is away as still playing. `playerScript_t.left` is saved (save
version 157).

**Not covered.** A saved multiplayer game does not keep tokens: once loaded it starts a new game id. When the host
itself is lost, another machine goes on with the game under the same id and tokens, and it is that machine a player
rejoins ([host transfer](host-migration.md)). A player cannot rejoin from a different player name, and a token file lost
with the user folder cannot be recovered. Internet (EOS) games hold slots the same way since December 2026; what differs
for them is in [Internet rejoin](internet-rejoin.md). A player whose connection was lost can also rejoin from the
disconnect notice ([Rejoin button](rejoin-button.md)).

Tests: `server_net.silent_playing_guest_times_out_and_its_slot_is_held`,
`server_net.rejoin_with_token_restores_slot_netchan_and_full_frame`,
`server_net.rejoin_with_wrong_token_name_or_game_is_refused`,
`server_net.rejoin_from_the_old_port_gets_no_disconnect_meant_for_the_old_game`,
`server_net.unclaimed_slot_is_given_up_after_sv_rejoin_minutes`, `server_net.guest_lost_before_it_began_leaves_at_once`,
`client_rejoin.*`, `client_session.lan_list_shows_running_games_only_as_rejoins`,
`client_session.rejoin_refusal_disconnects_with_the_hosts_reason`,
`client_session.rejoin_without_the_map_downloads_it_before_new` and
`wc3_jass_map.lan_player_leaves_only_when_its_slot_is_given_up`. End to end, `tools/lan_pair.py --rejoin` kills the
first guest with SIGKILL mid-game, checks that the host holds the slot, restarts the guest with the same user
folder, rejoins through the LAN menu and checks that the guest controls its own units again.
Run `tools/lan_pair.py --guest native --rejoin-pause` to check the same path with a frozen game clock
until the guest returns. The `wc3_rejoin_pause.*` engine tests cover early resume and overlapping losses.

## Player-stat deltas (protocol 14, 32-bit values since 33)

Player-state fields retain a 32-bit field mask. After those fields, a separate
32-bit stat mask identifies changed slots in `player_t.stats`; each set bit is
followed by its unsigned 32-bit value in ascending slot order, including zero
when clearing a stat. Protocol 33 widened the values from 16 to 32 bits so gold
and lumber reach Warcraft III's cap of 9999999
([resource cap](../games/warcraft-3/economy-and-unit-presentation.md#resource-cap));
only changed slots travel, so a frame with no stat change costs nothing more. This follows Quake 2's player-stat delta pattern. The
previous selected-pair field list omitted slots 25 and above; the cursor model,
mode and image regression exposed that omission. Tests cover all 32 slots,
unchanged values and clears. Protocol 14 rejects older peers at connection time.
Version 13 introduced this stat mask; version 14 separates pointer interaction
values from resolved game-renderer modes and adds pointer input-policy flags.

## Terrain-deformation events (protocol 16)

Protocol 16 adds Warcraft III's transient `TE_TERRAIN_DEFORM`,
`TE_TERRAIN_DEFORM_STOP`, and `TE_TERRAIN_DEFORM_STOP_ALL` event payloads. Older
clients cannot parse those event types, so protocol 15 and older peers are rejected during
the connection handshake before gameplay messages are exchanged. The event
payloads remain transient and are not part of entity snapshots or saves.

The generic cursor presentation stats carry a registered model, an opaque
game-owned interaction, a registered cursor image and generic input-policy flags. WC3 resolves race skins and
inventory/color art on the server; the shared client only looks up registered handles.
See [cursor integration](../games/warcraft-3/cursor-rendering.md#race-targeting-and-held-item-integration).

## Compressed loading-screen layout scratch space

`CL_ParseLoadingScreen` assembles the server's compressed loading-screen layout
into `cl.loading` and inflates it into an independently allocated `MAX_MSGLEN`
scratch buffer. This buffer must not be an automatic array: the browser's
WebAssembly engine pthread has a bounded stack, and a loading screen may
require the entire 256 KiB output capacity. The scratch allocation is released
after parsing and loading preparation, including rejected layouts. The network
message format and maximum decoded size are unchanged.
