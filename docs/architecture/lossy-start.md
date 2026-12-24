# A LAN game over a lossy link

How a LAN guest gets from the host's list into the game when packets are lost on the way
([#2997](https://github.com/saschb2b/open-work-work/issues/2997)), plays it and leaves it. It builds on the
[sequenced netchan](network.md#sequenced-netchan-acknowledged-deltas-and-rate-protocol-20) and changes nothing on
the wire. Loopback and Internet (EOS) games lose nothing and keep sending everything in the ordinary message.

## What was sent once

A join and a game's start are a chain: each side waits for the other's last packet. Snapshots repeat, so a lost one
costs nothing, but the links of this chain were sent once and nobody asked twice. A lossless start on the test map is
31 UDP packets, 11 from the guest and 20 from the host. Losing each one in turn, before the fix:

| Lost packet | Result |
|---|---|
| the guest's `new` and `mapready` in the lobby | never ready, so the host can't start |
| the notice of the map change | on the loading screen for good |
| the first piece of the loading screen | the guest's game ends: "Incomplete loading presentation" |
| any request or page of the signon, or `begin` (11 packets) | on the loading screen for good, the host waiting too |
| either half of the HUD the host sends for `begin` | in the game without command card, minimap and resource bar |
| any other (15 packets) | in, by a later packet or a repeated connect |

So 14 of 31 single losses stranded the guest and 2 more cost it the HUD.

The issue named the loading pages. The same gap was in `mapready` and `new`, in the notice of the map change, and in
the HUD a begin authors, which the game sends once and then only when it changes.

## What carries it now

`Netchan_MessageToReliable` (`common/net.c`) moves the message built so far to the end of the reliable stream, which is
resent until the peer acknowledges it. On a transport that loses nothing it does nothing. A stream without room leaves
the message to go out once and logs it.

| Step | Sent by | Where |
|---|---|---|
| `new`, the next page's request | guest | `CL_RejoinSendNew`, `CL_MirrorMessage` |
| `mapready`, `saveready`, `mapprogress` | guest | `CL_MapXferCommand` |
| camera preference, `CustomKeys.txt`, options, HUD width and `begin`, as one message | guest | `CL_SendBegin` |
| lobby setup and chat | host | `SV_LobbyWriteSetup`, `SV_LobbySendChat` |
| loading screen, the offer of the start data | host | `SV_New_f`, `SV_SendSignonPage` |
| the [start data](start-data.md) itself | guest | not on the stream: it asks again after 250 ms without a new piece |
| the HUD of the begin, the rejoin token | host | `SV_StartBurst` |
| a save's or replay's offer | host | `SV_SendStorage` |
| an option the game follows, changed in a game | guest | `CL_SendUserinfo` |

`NETCHAN_RELIABLE_MAX` is 144 KiB because a begin holds the player's `CustomKeys.txt` (up to 128 KiB). It was 16 KiB.

## The loading screen

The host shows its guests the loading screen before it loads the map, for which it stops answering. That first copy is
still sent once: the host can't hear an acknowledgement while it loads. A guest that loses a piece of it logs that and
waits (`CL_ParseLoadingScreen`). It used to leave the game with "Invalid loading screen payload" or "Incomplete loading
presentation".

The copy that answers `new` arrives for certain, a page per request like the rest of the signon. Positions count the
loading strings and then the layout's bytes (`SV_WriteLoadingPage`). `svc_mirror` already echoes any text, so the next
request is `new <position>` and needs no new message.

## The notice of a map change

The host tells each client of a map change with an out-of-band `client_connect` that names no attempt
([sessions](network.md#sequenced-netchan-acknowledged-deltas-and-rate-protocol-20)). It can't be on the reliable
stream, because it is what starts that stream again. Repeating it blindly would restart a guest that is already loading.

So the host repeats it on proof. Its own packet numbers go on across the change, and a guest that missed the notice
takes them, but that guest's numbers go on too, while one that heard it counts from 1 again. `Netchan_Restart` keeps the
last number heard before the change. A higher one as the first of the new session sets `netchan.peer_behind`, the packet
is dropped, and `SV_AnnounceRestart` tells the guest again, at most every 500 ms. Two changes in a row keep the number of
the first. The guest ignores a copy within a second of its own restart (`CL_RESTART_GUARD_MSEC`) and any from another
address.

## Finding out about a loss

A sender learns of a loss from the answer to a later packet, so something must follow. In a lobby and on the loading
screen that is the keepalive. It went out once a second, which made a loss cost two. `BZ_KEEPALIVE_MSEC` is now 200.

## Messages after the begin

While the HUD of the begin is still on its way, all of the game's next messages to that client go behind it on the
reliable stream (`SV_GameMessage`). In the ordinary message they would arrive first, and the resend would put the older
HUD back over them. Once the stream has drained, only those that last take it (below). A late observer's HUD comes out of
its [delay line](../games/warcraft-3/observers.md) with the first record, which is sent the same way.

## In the game

A running game sent everything but its windows once, in both directions, and nobody asked twice:

| Lost packet | Result | What carries it now |
|---|---|---|
| the guest's order, selection, chat line or any other command | nothing happens, and nothing tells the player why ([#3308](https://github.com/saschb2b/open-work-work/issues/3308)) | `CL_SendCmd` (`client/cl_send.c`): a frame's commands go on the reliable stream |
| the host's answer to it: command card, info panel, chat and every other HUD layer, the selection, the targeting cursor, a floating text, a console line, music | the guest keeps what it had until the game writes the next one ([#3057](https://github.com/saschb2b/open-work-work/issues/3057)) | `SV_GameStream` (`server/sv_send.c`), for the kinds `SV_Lasting` names |
| the camera's new place, after a click on the minimap or a hero's key | the view stands there for the 250 ms of its prediction and springs back | `CL_SendCmd` tells the last place once more with the commands, in the first frame without a new one |

These still go out once:

- **The pointer's place and each step of a moving camera.** The next one replaces it, and scrolling sends one in every
  frame. On the reliable stream an order given while scrolling would wait behind them.
- **Sounds, effects and minimap signals.** A resend comes a quarter of a second later, when they are over.
- **Snapshots, the fog and the bars of the Hero buttons.** They are told again anyway.

### One message in flight

The netchan has one reliable message on its way, and what is said meanwhile waits until the other side has acknowledged
it. Three rules keep a player from feeling that:

- **A click is answered in one packet.** Selecting a unit makes the game write the command card, the info panel and more,
  each a message of its own. The server collects them while it reads (`SV_ReadPackets`) and sends them together
  (`SV_SendAnswers`). Sent one by one, all behind the first would have waited a round trip.
- **It is answered at once.** A packet with a reliable message is acknowledged in the frame that reads it, and so is what
  waited behind the message it acknowledges (`Netchan_ReliableDue`). With the next snapshot either came up to 100 ms late.
- **Inputs do not wait.** They ride in the same packet behind the commands, in its unreliable part. An input may so arrive
  before a command given earlier. No command depends on one: an order carries its own target.

A click without a loss takes the round trip it always took. A second one within that round trip waits for the rest of it.
A lost packet shows when a later one arrives without it, a snapshot's 100 ms on, so it costs about a quarter of a second.
The commands behind it arrive together then and are carried out in the order they were given.

A layer names its images and fonts by number, and the names are on the same stream in front of it. For a player in the
game `SV_QueueConfigString` therefore lets a batch grow past one datagram. Before, a name behind a large layer was left
for the next frame, and the layer that shows it went ahead.

## The end of a game

The end is a chain too: the host sends the score screen, a player's OK fades that machine to black and goes to the host,
and the host's answer takes it out of the game. Each link was sent once. Losing each packet of an end in turn left the
guest stuck on three of them ([#3240](https://github.com/saschb2b/open-work-work/issues/3240)):

| Lost packet | Result | What carries it now |
|---|---|---|
| the score screen | the guest stays in the finished game | `SV_GameStream`: every `svc_window` goes on the reliable stream |
| the guest's OK | its screen stays black | `CL_SendCmd`: every command is reliable |
| the host's goodbye | black until the 10 s timeout | three copies ([leaving](network.md#leaving-a-lan-lobby)) |

The same holds for script dialogs and their answers, which are windows as well.

## Tests

- `process_map_launch.lan_start_survives_the_loss_of_any_one_packet` runs the real server, game and client over two
  sockets on 127.0.0.1, counts the packets of a start and loses each one in turn, in both directions. Every guest must
  get in with the host's strings and every HUD layer.
- `process_map_launch.lan_start_survives_a_link_that_loses_a_tenth` does the same at 10 % loss, 20 times.
- `process_map_launch.lan_end_survives_the_loss_of_any_one_packet` ends a game the same way and loses each packet of its
  end. It plays without a replay, whose offer and receipt are reliable and would carry the other messages along.
- `process_map_launch.lan_order_*` and `lan_hud_*` play such a game: they lose each packet after a right click and after a
  click on a unit, and compare the unit's order on the host and the guest's layers. `lan_orders_keep_their_order_*` gives
  ten orders one behind the other while a fifth of all packets is lost.
- `server_lossy_start.*` covers the host's rules one by one and `client_send.*` the guest's.
  `client_session.connection_reply_restarts_sequenced_netchan` covers the guest's guard and
  `server_observer_delay.what_lasts_*` a late observer.

A server test that reads a guest's packets and answers nothing only ever gets the first reliable batch.
`games/warcraft-3/tests/test_server_guest.h` acknowledges for it.
