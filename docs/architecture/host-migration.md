# Host migration

What it would take to keep a multiplayer game alive when its host leaves
([#2936](https://github.com/saschb2b/open-work-work/issues/2936)). This is research: nothing here is in the game.
Today the host's machine is the server, so everybody's game ends with it. A prototype on the branch
`proto/host-migration` hands a running game over, and every number here comes from it or from dev.

**Recommendation: build the planned exit first.** The leaving host pauses the game, saves it once, sends the
compressed save to one guest, and leaves only when that guest runs the game. The others come back through the existing
[rejoin](network.md#lan-rejoin-protocol-29). It costs nothing during play and loses no play. In the prototype
everybody played on 5.3 s after the host's command, with the same units, orders, resources and timers. About 4 s of that
was the way a guest loaded into a running game, page by page. Since protocol 83 it fetches one packed block
([start data](start-data.md)), which every game start and rejoin gains from too. A copy for crashes works too, loses the
play since the last copy, and can follow as an option.

## The hand-over, measured

Three hidden copies of the game on one machine: the host, two guests and one computer player. All times are
milliseconds after the host's command, the median of the runs (shortest to longest).

| Planned exit, Lost Temple after 60 s, 9 runs | Time |
| --- | --- |
| The host has saved the paused game | 105 (90 to 317) |
| The save is compressed | 175 (151 to 517) |
| The next host has the copy | 555 (530 to 1,016) |
| The next host runs the game | 1,356 (1,247 to 3,226) |
| The next host's player sees the game | 5,298 (4,853 to 8,272) |
| The other guest sees the game | 5,279 (4,838 to 8,118) |

| | Does the game go on? | Play lost | Pause for the others |
| --- | --- | --- | --- |
| Planned exit | Yes, 9 of 9 | None | 5.3 s. 1.25 s on Footman Frenzy, whose start has 14 pages instead of 197. |
| Host killed, a guest holds a copy | Yes, 8 of 8 | Everything since the copy (20.5 s here) | 14.5 s (14.3 to 15.8). Noticing the silence takes 10 s of it (`CL_TIMEOUT_MSEC`). |
| Planned exit, then the next host is killed while it loads | Yes, 4 of 4 | None | 17.1 to 18.9 s. The old host waits 15 s for the first, then hands over to the second guest. |

A tenth planned exit and two crash runs never began: a guest was stuck on the loading screen of the first game. That was
a fault of every LAN start, not of the hand-over ([#3020](https://github.com/saschb2b/open-work-work/issues/3020)).

**The state is the same.** The prototype lists every unit (type, owner, place, life, mana, order, target, queued orders,
experience, cooldowns, building and research progress), tree, player (gold, lumber, supply) and running timer when the
save is written and again when the next host has read it. The four runs that compared them (one of each kind on Lost
Temple, a planned exit on Footman Frenzy) showed no difference:

| Map | Compared | With an order, with queued orders, in construction |
| --- | --- | --- |
| Lost Temple, 60 s | 267 units, 4,349 trees, 28 players, 1 timer | 9, 3, 3 |
| Footman Frenzy v5.0 AI, 120 s | 280 units, 12 trees, 28 players, 25 timers | 13, 0, 0 |

Afterwards the game clock runs at normal speed and a unit that the other guest orders obeys.

**Where the pause came from.** A guest that loaded into a game asked for its start data page by page, one page of up to
1,400 bytes for every answer. Lost Temple had 197 pages, 180 of them baselines, at about 20 ms each on the loopback
address, where a page waits for the next frame. Loading the map itself takes the guest about 0.2 s. Over the Internet
each page also waited for the round trip, so the same 197 pages would take about 12 s at 40 ms (estimate). The
[packed block](start-data.md) that replaced them comes in three requests; the hand-over has not been timed with it.

**The old host must stay.** The first version of the prototype quit as soon as the copy had arrived, and the game was
lost when the next host then failed. Now it leaves when the next host reports a running game.

## How the original game does it

Two copies of 1.29.2 on 2026-12-24 (`oww retail --lan`), one host and one guest:

| The host | The guest |
| --- | --- |
| Ends its mission from the menu (Booty Bay) | Its game goes on without a break: "Anna has left the game.", and the melee rules offer the last player Continue Game or Quit Game. It ended the game 36 s later, and its score screen counts them |
| Vanishes (its process frozen) | Within 5 s it reads "Waiting for host..." with a Disconnect button, greyed at first and lit by 15 s. After 62 to 65 s its game is over: "You were disconnected." with End Mission as the only button, then the score screen without Save Replay |
| Comes back 99 s after it vanished | Is gone. The host plays on alone |

So 1.29.2 hands a game over when its host leaves on purpose, and gives it up when the host is lost.

## Saves

Linux: Intel Core Ultra X7 358H (16 threads), Intel Arc B390, 30 GB RAM, NVMe SSD with ext4, Ubuntu 26.04, branch
`proto/host-migration` at `84b4a774f`. Windows: AMD Ryzen 9 5900X (Windows shows 6 cores, 12 threads), 32 GB RAM, Radeon
RX 7900 XTX, NVMe SSD, Windows 11 Pro, dev `c8227537e` plus timing lines. Both: release build, The Frozen Throne data,
hidden window, `com_maxfps 60`, `net_ip 127.0.0.1`, `sv_cheats 1`. The Windows PC ran nothing else. The Linux machine
was shared, with a load average of 8 to 34, so its longest times are partly other programs'.

Medians (shortest to longest) of 10 saves and the median of 3 loads. The load runs from the command to the first
snapshot.

| Map | Game time | Save | Game stops, Linux | Without the flush to disk | Game stops, Windows | Load, Linux | Load, Windows |
| --- | --- | --- | --- | --- | --- | --- | --- |
| (4)LostTemple | 1 min | 41.3 MB | 136 ms (116 to 311) | 105 ms | 159 ms | 1.43 s | 1.30 s |
| (4)LostTemple | 20 min | 42.6 MB | 176 ms (82 to 727) | 72 ms | 158 ms | 0.89 s | 1.32 s |
| (12)DivideAndConquer | 1 min | 54.4 MB | 110 ms (103 to 410) | 75 ms | 203 ms | 1.23 s | 1.73 s |
| (12)DivideAndConquer | 20 min | 58.2 MB | 121 ms (117 to 1,108) | 87 ms | 221 ms | 1.36 s | 1.86 s |
| DotA 6.78c (8.3 MB map) | 1 min | 38.9 MB | 122 ms (82 to 1,656) | 64 ms | 172 ms | 1.43 s | 5.93 s |
| DotA 6.78c | 30 min | 39.6 MB | 89 ms (87 to 93) | 67 ms | 163 ms | 1.53 s | 5.85 s |

The saves come from the multiplayer writer (`SV_SaveNamed` with its multiplayer flag) in a local lobby: one human and
computer players on the melee maps, one human alone on DotA. A full human lobby was not measured.

- **The size hardly depends on game time.** On Lost Temple about 60 % is component pools (25.5 MB), 10.7 MB is
  level and fog state of fixed size and 5 MB is entities. Scripts take 0.1 to 1.2 MB.
- **The flush to disk is the unpredictable part.** It took 20 ms to 1.6 s on the shared Linux machine and 106 ms on
  Windows. A copy for another machine does not need it.
- **DotA loaded slowly on Windows because the map started slowly**: 5.0 s before the save was read, 1.0 s on Linux. The
  reason is not known. Its archive has 16 MB sectors and `Mpq_ReadSectors` allocates one for every read. Doing so only
  for compressed sectors made no difference on Linux (12 loads each) and was not tried on Windows.

### Compressed size

zlib is the only codec the engine links. One Lost Temple save after 20 minutes, 42.6 MB, 10 runs on one thread:

| Level | Size | Ratio | Pack | Unpack |
| --- | --- | --- | --- | --- |
| 1 | 944 KB | 45 to 1 | 89 ms | 67 ms |
| 3 | 851 KB | 50 to 1 | 105 ms | 66 ms |
| 6 | 659 KB | 65 to 1 | 203 ms | 83 ms |
| 9 | 583 KB | 73 to 1 | 633 ms | 73 ms |

Level 1 is enough: level 6 saves 285 KB and costs 114 ms more. Footman Frenzy's save after two minutes shrinks from
10.7 MB to 189 KB.

**Sending only what changed is not worth it.** Saves of the same game 10, 30 and 60 s apart differ in 1.9 to 2.0 MB
spread over 75 % of their 4 KB blocks. The compressed difference is 1.07 to 1.18 MB at level 1, more than the whole
save compressed.

### Transfer

The save transfer asks for 32 pieces of 1200 bytes per round trip over UDP (38 KB) and 128 pieces of 1132 bytes over EOS
(145 KB). Since protocol 83 it sends every save compressed at level 1
([save transfer](network.md#save-transfer-protocol-52)). Lost Temple after 60 s, 10 transfers each over the loopback
address:

| | Size | Loopback, measured | LAN, estimate | Internet, 40 ms round trip, estimate |
| --- | --- | --- | --- | --- |
| Raw | 41.3 MB | 21.6 s (19.2 to 21.9) | About the same | About 70 s over UDP, at least 33 s over EOS at 10 Mbit/s upload |
| Compressed | 844 KB | 0.49 s (0.47 to 0.54) | About the same | About 1.5 s over UDP, about 1 s over EOS at 10 Mbit/s upload |

Loopback reaches only 1.9 MB/s because one request goes out per frame, about 22 ms each. The network adds its round
trip to each request. The estimates assume no lost packets.

## Not measured

| What | Why, or what it would decide |
| --- | --- |
| What the other guests of 1.29.2 see when the host leaves on purpose, with three players or more | The run above had one guest, so nobody had to agree on the next host. |
| Transfers over a real LAN, VPN or EOS | Estimated above. |
| A full lobby of human players | Each guest loads at its own pace, so the slowest decides the pause. |
| A map whose save is larger than 59 MB; Green Circle TD | The map is not on the Linux machine. The Windows run was stopped before it finished. |
| A second machine simulating alongside: its cost, and whether two machines agree | Not started, see below. |

## Repeat it

The branch `proto/host-migration` is not meant to be merged. `net_ip` keeps its test games on the loopback address.
The scripts and the numbers above (`results`) are in its
[research folder](https://github.com/saschb2b/open-work-work/tree/proto/host-migration/tools/research).
They find the game data as `oww` does and write `build/research/runs/<name>.json`. Build with
`python tools/oww.py build release`, then run in the research folder:

```sh
python hand.py exit NAME       # planned exit, and the comparison of the state
python hand.py crash NAME      # the host is killed, a guest with a copy takes over
python hand.py double NAME     # the next host is killed while it loads
python meas.py melee NAME "Maps/(4)LostTemple.w3m" 60 1200     # saves and loads
python meas.py custom NAME "<path>/map.w3x" 60 1200
python send.py NAME            # the transfer, raw and compressed
python pack.py NAME SAVE [LATER_SAVE]   # compression, and the difference of two saves
```

`HM_STATE=0` leaves out the comparison, which takes longer than the save. Use it for timings.

## Getting the state to the next host

| | A save on leaving | A save every so often to a standby | A second machine simulating alongside |
| --- | --- | --- | --- |
| Covers | Leaving on purpose | Also a crash or a lost connection | Also a crash |
| Cost during play | None | A stop of about 0.1 s and less than 1 MB of upload for every copy | A full simulation on the standby, and every order sent to it |
| Play lost | None | Everything since the last complete copy | None, if both machines agree |
| Seen through the fog | The whole map, by the player who becomes host and would see it anyway | The whole map, by one guest, throughout the game | The whole map, by one guest, throughout the game |
| Missing | Compression, passing on the identity of the game | The same, and a save that does not stop the game | The same simulation on every machine and compiler, which is unproven |

The second simulation is not recommended. Guests send orders to the server and receive snapshots. There is no lockstep
to build on, and one difference between two machines would go unnoticed until the hand-over.

## Who takes over

The host chooses and tells everybody, so all machines agree without a vote.

1. Candidates are connected, playing guests that have the map. Observers never take over.
2. The lowest player number goes first. The others form an ordered list that every guest holds.
3. If the first candidate leaves or fails to load, the old host is still there. It takes the next one, or resumes its
   own game when the list is empty.
4. The old host leaves only after the new one reports a running game, not when its copy has arrived.

Connection quality is a possible later refinement. Speed matters less: the load took at most 1.5 s on Linux.

**A split network** cannot produce two games on a planned exit, because the old host decides. After a crash only the
one standby holding the copy may continue, and only when another guest reaches it. With two players left it continues
alone. Any other guest waits and then gives up. It never starts a game of its own.

## How guests find the new host

Rejoin already does most of it: guests keep their slot by a per-player token, and the game waits for them. Two things
are missing everywhere. Tokens are not in the save, and `SV_Map` gives a loaded game a new id, so a plain load
orphans every token. The old host must hand the game id and the tokens to the new one, and the new address to the rest.
The prototype does so on the loopback address.

| | Address to pass on | What is different |
| --- | --- | --- |
| LAN | The address the old host sees the new one at, with the port the new host reports | A guest that never hosted may meet a Windows Firewall question or a silent block. Test that it can be reached before choosing it. |
| VPN (Radmin) | The same, as seen inside the VPN | Same firewall risk. No broadcast is needed, since the address is sent. |
| Internet (EOS) | The new host's Product User ID, no port | The room closes with its owner and is private after Start, and EOS's own migration is off (`bDisableHostMigration`). The new host must admit the others by ID (`Online_HoldPeer`) and guests connect without a room (`Online_Rejoin`). A closing room must no longer end a guest's game, as `CL_FramePrepare` does today. EOS keeps choosing between a direct and a relayed path. |

See [LAN rejoin](network.md#lan-rejoin-protocol-29) and [Internet rejoin](internet-rejoin.md).

## What a guest may hold

A save contains everything behind the fog. With a planned exit it reaches only the player who becomes host, and only
at that moment. A copy for crashes would lie on a guest's disk during the game. Encrypting it does not help much: the
standby needs the key exactly when the host can no longer send it, so another guest would have to keep it.

A map with *Host Keeps Saves* (`WC3_MAP_HOST_SAVES`) says that guests must not get the save. It should block the
hand-over.

## What players see

A pause box as for a lost player: who left, who takes over, and the time left. Suggested texts: "*Name* is leaving.
*Name* takes over the game." and, on failure, "The game could not be handed over." A host that left on purpose gives up
its slot. After a crash its slot is held like any lost player's (`sv_rejoin_minutes`, 10 minutes), so it can return as
a guest.

## What breaks

- **Random numbers.** `G_Rand`'s state is not in the save, so results after a hand-over differ from what the old host
  would have rolled. Nobody sees the difference, but a replay cannot run across it.
- **Replays.** A loaded game starts a new replay, so the game is split in two.
- **Game caches and files.** Caches in memory travel with the script's state. Files a map wrote stay on the old host.
- **Cinematic filters** are not saved. A hand-over during a cut scene loses them.
- **Versions and editions.** The save header refuses a different build or edition. The host must check before choosing.
- **Co-op campaign.** Its save has no record of shared units, so the second player could not come back.
- **Pauses and saves.** Each player's one save and its used pauses start afresh, as after any
  [loaded multiplayer game](../games/warcraft-3/multiplayer-save-load.md).

## Steps

Each is useful without the next.

1. Done in protocol 83 ([#3029](https://github.com/saschb2b/open-work-work/issues/3029)): the start data comes as one
   packed block. It shortens every game start, rejoin and hand-over.
2. Done in protocol 83 ([#3030](https://github.com/saschb2b/open-work-work/issues/3030)): saves are sent compressed, at
   level 1. It also helps a saved LAN game that guests load together.
3. Planned exit on LAN and VPN. The old host stays until the next one runs the game.
4. Planned exit on the Internet.
5. The ordered list of next hosts, and a second player leaving at the same moment.
6. An optional copy for crashes, off by default, once such a save skips the flush to disk.

Steps 1, 3 and 4 change messages and step 2 changes how a save is sent. Each needs the owner's approval and a new
`BZ_PROTOCOL_VERSION`.

## Found on the way

- A game with computer players could crash in `ai_cast_short`, which read an item's ability without checking that it
  has code (seen with the Archer's `Aegr`). Fixed with [#2984](https://github.com/saschb2b/open-work-work/issues/2984).
- A LAN game started right after the last guest sat down could leave a guest on the loading screen, because one of its
  late lobby packets passed for one of the new game's
  ([#3020](https://github.com/saschb2b/open-work-work/issues/3020)). A start-up packet that is really lost still does
  ([#2997](https://github.com/saschb2b/open-work-work/issues/2997)).
- **Crashes on quitting, seen on Windows only.** DotA 6.78c crashed on quitting there. On Linux it quits cleanly in
  debug, release and AddressSanitizer builds, also after 20 saves and 6 loads. Random Farm TD damaged the heap within
  24 s of play, seen in a debugger as a write to a freed block. That map is not on the Linux machine.
