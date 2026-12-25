# Start data

Before a client loads a map it needs every configstring (the names of models, images, sounds and players) and a baseline
for each piece of static scenery. Since protocol 83 a client on another machine fetches all of it as one packed block
([#3029](https://github.com/saschb2b/open-work-work/issues/3029)).

It used to come in pages of up to 1,400 bytes. The client asked for each page with a command and the answer waited for the
next frame and the round trip. Lost Temple has 197 pages, 180 of them baselines, so a guest spent about 4 s on them with
both programs on one machine, on every start of a game and every rejoin.

## How long a start takes

Lost Temple, one host and one guest, both programs hidden on the same machine
(`python3 tools/lan_pair.py --guest native --hidden --save`, then `--rejoin` and `--replay`), 2026-12-24:

| | Pages (protocol 82) | Block (protocol 83) |
| --- | --- | --- |
| Start data on the wire | 197 pages | 83 KB for 241 KB, in 3 requests |
| The guest has it, at the start | About 4 s | 0.53 s, most of it the art of the loading screen |
| The guest has it, at a rejoin | About 4 s | 0.16 s |
| Every player has loaded, counted from the host | 7.4 and 7.9 s | 1.0, 1.0, 1.1 and 1.7 s |

The last row is the host's log line `SV_HoldForLoadingPlayers: every player has loaded after N ms`, the others are the
guest's `CL_StartData: received N bytes (M packed) in T ms`.

Since a start names [all that the map can bring](named-media.md), the same map has 690 KB of start data, 164 KB packed, in
5 requests. The guest had it after 0.53 s and every player had loaded after 1.0 s, as before (2026-12-25).

## The exchange

| Step | Who | What |
| --- | --- | --- |
| `new` | client | Asks for the game, on the reliable stream. |
| Loading screen, then `svc_start_data` (`[long packed] [long size] [long crc]`) | host | `SV_New_f` packs the block (`SV_OfferStartData`, `server/sv_startdata.c`) and offers it behind the loading screen's last page. |
| `getstart <protocol> <offset>` | client | Connectionless. Asks for the window that starts at the offset. |
| `gamedata` pieces | host | `SV_StartDataRequest` answers a client it has offered a block, with the map transfer's pieces and pace: 32 pieces of 1,200 bytes a request on a LAN, 128 of 1,132 over EOS (`NET_MapXferPace`). |
| The block is whole | client | `CL_ReadStartData` (`client/cl_startdata.c`) reads its messages as if they had just been sent and sets `cl.precache_ready`, which lets the map load. |
| `begin` | client | The host forgets the block (`SV_StartDataDrop`). |

The block holds the same `svc_configstring` and `svc_spawnbaseline` messages as the pages did. It is packed with zlib at
its fastest level (`SV_XferPack`, `server/sv_xfer.c`), as a [save](network.md#save-transfer-protocol-52) is, and both
sides use the save's code to send and collect it.

- **The host's own client keeps the pages.** Loopback carries them in a few messages and loses none.
- **Each client has its own block**, made when its `new` comes, because strings change while others load. It goes when the
  client begins or leaves, when the map changes and when the server stops.
- **A string that changes meanwhile wins.** The change comes on the reliable stream while the block, which holds the old
  value, is still on its way. `cl_start.newer` marks it, and the block's value is skipped.
- **A new session drops the block.** The guest's next `new` is answered with the new game's.
- **A replay** holds the offer and ignores it: a recording starts with its own copy of the strings and baselines.

## Lost and damaged pieces

Only the next piece in order is taken. When none has come for 250 ms on a LAN, or 3 s over EOS, the client asks again
from where it is. That silence counts from the first frame after a request or a piece: the frame that reads the offer
also loads the loading screen's art, which takes about half a second, and counting from the request made the client ask
for everything twice.

| What arrives | What the client does |
| --- | --- |
| Bytes that do not unpack, or with another CRC-32 | Logs it and asks again from the start. |
| More bytes than the offer said, or an offer over 16 MB (`BZ_STARTXFER_MAX`) | Ends the connection with a message: no game sends that. |
| An empty piece (the host has no block for it) | Goes on asking. The host is between two games and will tell it of the next one. |

## Tests

`server_start_data.*` (`games/warcraft-3/tests/test_server_start_data.c`) runs the real entry points of both sides over a
link that can drop, delay and change each datagram (`test_xfer_link.h`): the whole block, any datagram lost, a long frame,
a damaged block, a string that changes on the way, a second offer, the wrong client asking, the host's own client, and an
offer no game makes. `process_map_launch.*` starts a whole game with each packet of the start lost in turn
([over a lossy link](lossy-start.md)).
