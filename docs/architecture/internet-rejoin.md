# Internet rejoin

An Internet (EOS) player whose game crashed, or whose connection closed, gets back into the running game and its
own slot, as a LAN player does ([LAN rejoin](network.md#lan-rejoin-protocol-29)). The slot, the token, `rejoin.txt`,
`sv_rejoin_minutes`, `sv_rejoin_pause` and the game's `PlayerConnection` events (LOST, RETURNED, GONE) are the LAN
machinery, unchanged; this page is what differs over EOS ([Epic Online Services](epic-online-services.md)).
Issue [#553](https://github.com/saschb2b/open-work-work/issues/553).

## Why it needs more than LAN

| LAN | Internet |
| --- | --- |
| A rejoin is a UDP connect to the host's address. | A crashed guest leaves the EOS room, and the room went private (`EOS_LPL_INVITEONLY`) at Start: no search finds it and the host's P2P transport admitted only room members. |
| The LAN list shows a running game when its host answers `info` with a game id this player has a token for. | The Internet list lists rooms from the service only; a running game is not among them. |
| The connect carries an attempt number; the host's `client_reject` names it. | An EOS connect carries no attempt (`CL_SendConnectRequest`), so the refusal names attempt 0, which the client used to ignore. |

## How it works

1. **Token.** `SV_RejoinBegin` gives a token to every remote player, `NA_IP` or `NA_EOS` (`SV_RejoinRemote` in
   `server/server.h`), and keeps the address it began from in `rejoinSlot_t.address`. The guest stores
   `eos:<host Product User ID>` as the host in `rejoin.txt`. A restarted game on the same install has the same
   Device ID and so the same Product User ID: the address the host held.
2. **Held peer.** `SV_RejoinBegin` calls `Online_HoldPeer(address, true)`: the host's adapter marks that peer
   `held`, and `Online_UpdateMembers` keeps a held peer when it leaves the room, so `Online_Request` still accepts its
   P2P connection and `Online_Receive` its packets. `SV_RejoinGiveUp` and `SV_RejoinReset` release it
   (`Online_HoldPeer(..., false)`), and a released peer outside the room is closed like any departed member.
3. **Loss.** The P2P close marks the peer closed; `SV_ReapZombieClients` sees `Online_ConnectionLost` and drops the
   client, and `SV_RejoinDrop` holds the slot (LOST) exactly as a LAN timeout does.
4. **The list.** `CL_OnlineRefresh` (each Internet search, every 15 s) reads the newest `rejoin.txt` entry whose
   host is an `eos:` address (`CL_RejoinOnline`) and asks that host: `Online_Probe(host)` opens a P2P path to its
   Product User ID outside any room (`online.probing`; Join, Host, Rejoin and Leave end it, a closed path ends only
   the probe), and the client sends the connectionless `info`. The host's server answers every `info`
   (`SV_LanInfo`), but its transport admits only a held player, so an answer means the game runs and waits for this
   player. `CL_ReadPacketMessage` lets that answer through while disconnected, and `CL_OnlineRejoinInfo` lists the
   row when its `game` key is the kept id, with the answer's `hostname`, `host`, `players` and `slots`; `OnlineList_Row`
   shows `<game name> (in progress - rejoin)` and `players/slots`, and Join takes it even when the game is full
   (`OnlineList_Joinable`). A search keeps a listed row while it asks again; a question unanswered by the next search
   drops it, so a game that ended leaves the list within one refresh. Its map state is Yes when the map is here,
   Downloads on join otherwise (the rejoin fetches it first, `CL_RejoinSignon`).
5. **Rejoin.** Join on that row runs `CL_ConnectRejoin` with the stored entry. Over EOS it calls
   `Online_Rejoin(host)` instead of requiring a room: the guest's adapter opens P2P to the host's Product User ID
   alone (`online.rejoining`; `Online_InLobby` is true for it, so `CL_FramePrepare` does not drop the connect). EOS
   P2P takes the direct path when it can and a relay when not; the guest's status line says which.
6. **Host.** `SV_DirectConnect` hands a connect with a `rejoin` key from `NA_IP` or `NA_EOS` to `SV_RejoinConnect`
   before its Internet admission rule ("Internet games admit lobby members before match start"), which still drops
   every other connect over EOS after Start but a watcher's ([Internet observers](internet-observers.md)). EOS resends the connect every second until answered; each copy is a new
   claim on the same map player, in order, before the guest's `new` (`server_rejoin_eos.*` checks one holder).
7. **Refusal.** The client takes `client_reject` with attempt 0 from an EOS host. A refused or unanswered Internet
   rejoin forgets its game (`CL_RejoinFailed`), so the next search asks about an older kept Internet game (the list
   asks only the newest one's host); a LAN rejoin keeps its token.

A guest whose Internet game was lost (a timeout, its room gone) can also rejoin from the disconnect notice
([Rejoin button](rejoin-button.md)).

No wire message changed: `svc_rejoin`, the connect userinfo and `client_reject` are protocol 29's. Lobby attributes
did not change either.

## Not covered yet

- Only the newest kept Internet game's host is asked: a newer game that ended without a failed rejoin hides an older
  one that still runs.
- A rejoin from another install (another Product User ID) is not admitted: the host holds the ID that began.
- The adapter half was not built against the SDK or run live: this fork's CI has no EOS job
  ([#1235](https://github.com/saschb2b/open-work-work/issues/1235)).

## Tests

| Command | What it covers |
| --- | --- |
| `tools/oww.py test server-net 'server_rejoin_eos.*'` | An `NA_EOS` guest gets a token, its loss holds the slot (LOST), its mid-game connect with the token takes map player 1 back through `SV_ConnectionlessPacket` (repeats included), `begin` gives RETURNED; a wrong token is refused with attempt 0, a connect without one is still dropped |
| `tools/oww.py test wc3-engine 'client_session.internet_*'` | The row only after its host's `info` names the kept game (not another host's answer, not another game, not a lobby), with the answer's name, host and players; kept while the next search asks, dropped when that goes unanswered; a refusal over EOS ending the connect with the host's reason and forgetting the game |
| `tools/oww.py test wc3-engine 'client_rejoin.a_failed*'` | `CL_RejoinOnline` picks the newest Internet game behind a newer LAN one; `CL_RejoinFailed` forgets an Internet game and keeps a LAN one |
| `tools/oww.py test menu 'online_list.a_rejoin*'` | The row's text (the map's file without an answer's name, the game name and players with one) and Join, a full game included |

`python3 tools/oww.py build test-eos-release` exercises the supervisor offline on Linux. A stand-in child receives
SIGKILL and its replacement checks the shared test home. Early exit, a missing hold confirmation and a failed
replacement must fail the run. `tools/lan_pair.py --guest native --rejoin` covers the shared server path over UDP.

## Live guest recovery

On Linux with Docker and the [prepared SDK and deployment](epic-online-services.md#github-eos-checks), run from
the checkout root with the generated fixture and an isolated test deployment. No retail data is needed.

```sh
python3 tools/oww.py build EOS=1 EOS_SDK_ROOT=data/eos/SDK openwarcraft3 test-eos-service
python3 dist-scripts/eos/run_acceptance.py --scenario game-rejoin-default
python3 dist-scripts/eos/run_acceptance.py --scenario game-rejoin-relay
```

The host stays in the match. After both players move and the guest has a saved token, the guest worker kills
only its engine child with SIGKILL. It waits for the host to report player 1 away before starting a new process
in the same container. This preserves the native Device ID store. Because `tests/test_home.c` normally gives
each process a fresh home, the worker also supplies one temporary `OWW_EOS_TEST_HOME` for both processes.
Only the hold signal crosses between containers. The host checks the returning Product User ID against the
original connection.

Record the guest's `EOS rejoin P2P established in … ms via …` line and the final scenario result for each policy.
The timer starts at the first Internet list refresh after login and stops on the pump that observes the SDK
connection callback. It excludes crash detection, login, sign-on and movement. Read the path before Join clears
the probe peer. Default permits direct or relay. Forced relay requires relay on both peers.

The guest joins the rejoin row matching its saved game and host, signs on as player 1 and moves its Footman
from (768, 512) back to (768, 0). After 100 fresh snapshots it acknowledges with a camera command. The host
checks the original unit's destination before shutdown. Both processes must succeed. Neither policy has a
measured live result here yet.
