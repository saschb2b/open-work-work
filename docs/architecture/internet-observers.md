# Internet observers

A player watches a running Internet (EOS) game from the Internet list, as a LAN player watches one from the LAN list
([joining a game in progress](../games/warcraft-3/observers.md#joining-a-game-in-progress)). The host's Join In
Progress (Advanced Options, Full Observers) decides it; the seat, the game's `ObserverSeat`, the signon, the rejoin
token and the [broadcast delay](../games/warcraft-3/observers.md#broadcast-delay) are the LAN machinery, unchanged.
This page is what differs over EOS ([Epic Online Services](epic-online-services.md)). Beyond 1.29.2, where observers
sit down in the lobby or not at all. Issue [#1260](https://github.com/saschb2b/open-work-work/issues/1260).

## Why it needs more than LAN

| LAN | Internet |
| --- | --- |
| The LAN list asks every host on the subnet (`info`); a running game that takes a late observer answers `observe`. | The Internet list lists rooms from the service only, and the room went private (`EOS_LPL_INVITEONLY`) at Start: no search finds it. |
| A connect is a UDP datagram to the host's address. | The host's P2P transport admits only room members (and the players it holds for a rejoin). |
| `SV_DirectConnect` takes a connect with `\observe\1` at any time. | `SV_DirectConnect` dropped every EOS connect after Start ("Internet games admit lobby members before match start"). |

## How it works

1. **Listing.** Each server frame of a running Internet game, `SV_ObserveAdvertise` (`server/sv_observe.c`) passes
   the game's id to `Online_Watch` while `SV_ObserverNumber` has a seat (the LAN reply's `observe` rule), and NULL
   otherwise. The adapter edits the room only on a change: `onlineGame_t.game` and `observe` become the room's
   `game` and `observe` attributes, and `Online_Admission` (`common/online_game.c`) lists the room again
   (`EOS_LPL_PUBLICADVERTISED`) while both are set, private otherwise. A started room's member limit is
   `ONLINE_MAX_MEMBERS` (32), so every watcher can join it and a private room's update never fails on a limit under
   the members it holds. An empty optional text (`game` in a lobby) is not published.
2. **The row.** A search reads both attributes (`Online_ReadAttribute`); `CL_OnlineCopy` makes the row's `observe`
   and `game`, and `OnlineList_Row` shows `<game name> (in progress - observe)`. Join takes it while its map is here
   or downloads, however many play (`OnlineList_Joinable`).
3. **Join.** Join on that row remembers its game (`CL_OnlineWatchSelect`) and joins the room (`Online_Join`): the
   watcher is a room member, so the host's transport admits it as a lobby member, with no new admission rule. When
   the host is reachable (`Online_TakeConnection`), `CL_OnlineConnect` connects with that game as a rejoin without a
   token: `CL_RejoinUserinfo` sends `\name\<name>\game\<id>\observe\1`. `CL_ConnectRejoin` calls `Online_Rejoin`
   only for a token; a watcher goes through its room.
4. **Host.** `SV_DirectConnect` lets an EOS connect that asks to observe past the Internet admission rule, and
   `SV_ObserveConnect` seats it or refuses it with the LAN reasons ("The host does not let observers join this
   game.", "This game has ended."), which an EOS client reads with attempt 0. Any other EOS connect after Start is
   still dropped. EOS resends the connect every second until answered; a repeat is answered as one client.
5. **After.** From its begin the watcher is a player of the running game: it gets a rejoin token, and the host holds
   its Product User ID (`SV_RejoinBegin`, `Online_HoldPeer`) as an [Internet rejoin](internet-rejoin.md) needs. A
   refused watcher forgets nothing (`CL_RejoinFailed` forgets only a game it held a token for) and leaves the room
   with its disconnect.

No wire message changed: the connect userinfo and `client_reject` are protocol 29's, the room's two attributes are
optional lobby attributes ([what each lobby publishes](../internet-game-list.md#what-each-lobby-publishes)).

## Not covered yet

- A copy of the same protocol from before this change lists a running room as a lobby (it ignores the new keys);
  joining it, its connect asks for nothing and the host drops it, so it waits for its connect timeout. Copies of
  another protocol search another bucket and never see it.
- The release workflow builds the adapter with the SDK when the EOS mirror is configured.
  Checking the observer request locally still leaves the room update and live admission untested
  ([#1235](https://github.com/saschb2b/open-work-work/issues/1235)). Live acceptance is a third player joining a
  running 1v1 from the Internet list ([live acceptance](epic-online-services.md#github-eos-checks)).

## Tests

| Command | What it covers |
| --- | --- |
| `tools/oww.py test server-net 'server_observer_eos.*'` | A running Internet 1v1 with Join In Progress lists its game id (`SV_ObserveGame`); a third player's EOS connect, as the Internet row writes it, takes observer seat 2 through `SV_ConnectionlessPacket` (a resend included) and its begin gives a token; without Join In Progress nothing is listed, the watcher is refused with the reason (attempt 0) and a plain connect is still dropped |
| `tools/oww.py test core 'online_game.*'` | `Online_Admission`: a lobby listed with its slots, a started room private, listed only with `observe` and an id, at `ONLINE_MAX_MEMBERS`; the `game` and `observe` rows optional, read into their fields, an id too long refused |
| `tools/oww.py test wc3-engine 'client_session.internet_observe*'` | Join retains the game ID, host address and map, then asks to watch once. A room without `observe` asks for nothing. |
| `tools/oww.py test menu 'online_list.an_observe*'` | The row's text, a full 1v1 not red and joinable, another map version not joinable |

The [0.17.0 build](https://github.com/saschb2b/open-work-work/actions/runs/50116372516) exposed a Linux and
Windows warning that ordinary builds missed. Without `BZ_EOS`, `Online_Game` always returns false and GCC
eliminates the room selection. With it, GCC counted the rest of the menu row as possible `%s` output.
`CL_OnlineWatchSelect` uses `strlcpy` for the row's terminated strings. To compile this path with GCC
without linking the SDK, run the following from the repository root.

```sh
gcc -O2 -Werror=format-truncation -D_FORTIFY_SOURCE=2 -DBZ_EOS -DBZ_CLIENT_WORLD \
    -I. -Ishared -Ishared/types -Igames/warcraft-3 -Igames/warcraft-3/common -c client/cl_main.c -o /dev/null
```

An end-to-end Internet game needs the EOS SDK and the deployment's credentials.
`tools/lan_pair.py --guest native --observe-late` runs the shared server path over UDP.
