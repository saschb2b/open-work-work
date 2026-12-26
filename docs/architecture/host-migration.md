# Host transfer

The machine that hosts a multiplayer game is its server. A LAN or VPN game goes on without it: when the host leaves or
is lost, one of its guests hosts the game from a copy of it, and the others follow by themselves
([#2936](https://github.com/saschb2b/open-work-work/issues/2936), the owner's
[decision](../project-decisions.md#beyond-retail): automatic, "like in Warframe"). A game over the Internet still ends
with its host ([#3032](https://github.com/saschb2b/open-work-work/issues/3032)).

| Who | File |
| --- | --- |
| The host: makes the copies, chooses who is next, closes only when the next host has the game | `server/sv_handover.c` |
| The next host: loads its copy, calls the others, goes on when they have come | `server/sv_takeover.c` |
| Every guest: keeps its copy, notices that the host is lost, takes the game over or follows | `client/cl_handover.c` |
| The game: who may hold a copy, the host's own quit, what everybody reads | `games/warcraft-3/game/session/g_host_transfer.c` |
| Both sides: the copy's header, the times, the messages | `common/host_transfer.h` |

## What players see

| | The host leaves | The host is lost (crash, power, network) |
| --- | --- | --- |
| Begins with | Quit Mission in the game menu, or OK on its score screen | 10 s without a sign of the host (`CL_TIMEOUT_MSEC`) |
| Everybody reads | "*Name* is leaving. *Name* takes over the game." The picture dims and the game stands still. Then "*Name* now hosts the game." | "*Name* now hosts the game. It goes on from *N* seconds before the host was lost." |
| Play lost | None | Everything since the last copy, a minute at most by default |
| The old host's slot | Given up: "*Name* has left the game." | Held for 10 minutes, like any lost player's (`sv_rejoin_minutes`). It comes back from the LAN list or with Rejoin |
| Nobody can take over | The host reads "The game could not be handed over. It goes on here until *Name* leaves." and can quit once more, which ends the game for all | The disconnect notice, as before |

Each guest sees a loading screen. Control groups stay, because the game's units keep their numbers.

A script's `EndGame` still ends the game for everybody. So does a host that quits when the game is already decided for
all (`G_ScoreTransitionOwnsExit`).

## The copy

`hostCopy_t` followed by an ordinary save (`ge->CopyGame`, which skips the flush to disk and the previous save's
backup). The header holds what a save does not: the game's id, the old host's player number, the game speed and, for
each player, the token of its slot with its name and address. Behind the same tokens a player
[rejoins](network.md#lan-rejoin-protocol-29), so the next host takes the others in as the old one would have.

- The save is written between two frames, and only that stops the game. A thread packs it at zlib's fastest level
  ([why](#compressed-size)). It goes out as a [save transfer](network.md#save-transfer-protocol-52) of the kind
  `GAME_STORAGE_HOST_COPY`.
- Two guests hold one at a time (`BZ_HOST_KEEPERS`): the one who would go on, and one more in case that one is lost as
  well. The first copy is made after 30 s of play, then one every `sv_host_copy_seconds` (60). A game whose saves take
  longer gets fewer: it stands still for them for at most 1/600 of the time. When somebody joins or leaves, a new copy
  follows within 5 s, because it names who is in the game.
- A guest keeps it in memory, packed. It shows the whole map, so it is no save that the player could open, and it is
  gone with the game. A modified program could read it, as it can the snapshot's hidden parts
  ([fog leaks](fog-leaks.md)).

## Who goes on

The host decides and tells everybody (`HOST_TRANSFER_HOLDERS`), so no vote is needed. The lowest player number comes
first. A guest that already holds a copy keeps its place.

These get no copy, and the game never passes to them:

- an observer, a player who is out of the game or on its score screen (`ge->CanHost`)
- a guest that turned the option off, or whose program is another release or for another system: a save loads only in
  the program that wrote it
- a guest over the Internet

And these games have no copies at all: *Host Keeps Saves* (its guests must not hold a save), a
[co-op campaign](../games/warcraft-3/coop-campaign.md) (its guest plays the host's own player), one whose host
turned the option off, an Internet game, one driven by the SC2API.

The option is *Keep a LAN game going when its host leaves* on the Multiplayer page (`sv_host_transfer`, on from the
start). The host's own decides for the game, a guest's for its own machine. `sv_host_copy_seconds 0` leaves only the
planned exit.

### The host leaves

1. The client asks the server before it ends (`SESSION_LEAVE_GAME`, `SV_HandoverLeave`). The game stands still. The
   guest whose turn it is gets a copy of this moment and `HOST_TRANSFER_TAKE`.
2. It loads the game. Its new server calls the old host twice a second, already while the map loads.
3. "Ready" in such a call: the old host tells the others where the game went (`HOST_TRANSFER_MOVED`). They follow, and
   it closes.
4. A guest that refuses, leaves or is silent for 8 s is passed over (`BZ_HOST_TURN_MSEC`). The next one gets a new copy
   of the same moment, which no longer waits for the one that failed. When nobody is left the game goes on at the old
   host.

The old host leaves only when the next one has the game. The first version of the research prototype quit as soon as the
copy had arrived, and the game was lost when the next host then failed.

### The host is lost

1. Each guest notices it for itself after 10 s of silence. The first holder goes on at once, the second only when it has
   heard nothing of the first for 8 s.
2. The next host's server calls each player of the copy at the address the old host knew it by. A call names that
   player's own token, which only a copy holds. A guest follows a call only when its host is lost or has said that the
   game moved.
3. The game stands still until everybody has come who was in it at the copy, 30 s at most (`TAKEOVER_COME_MSEC`). The
   slots of the others are held like those of any lost player.
4. A guest that nobody calls gets the disconnect notice once every holder's turn has passed.

### One game never becomes two

- A machine that took the game over although others were in it, and to which none of them comes in 30 s, leaves its own
  game (`SV_TakeOverFailed`). It had lost the network, not the host, or it loaded for so long that the leaving host gave
  the game to the next one. It goes to a new host whose call it heard, or shows the notice, whose Rejoin asks the old
  host.
- When two machines take the game over at the same time and hear each other, the one with the lower player number keeps
  it as long as nobody has come to either (`CL_HandoverYields`).
- After `HOST_TRANSFER_MOVED` no guest goes on from an older copy, and a host that is heard again before its game went on
  elsewhere keeps it.
- With two players there is nobody to ask. The guest goes on alone, and the old host does as well when only the cable was
  out.

## Messages

Both are new in [protocol 83](network.md#entity-snapshot-flags). A copy itself goes out as a
[save transfer](network.md#save-transfer-protocol-52).

| Message | From, to | Content |
| --- | --- | --- |
| `svc_host_transfer`, on the reliable stream | the host to each LAN guest | `[byte kind] [byte a] [byte b]`. `HOLDERS`: a guests hold a copy, this one's place is b (b ≥ a: it holds none). `TAKE`: go on with the game once the copy offered last is there. `MOVED`: player a's machine has the game |
| `hosting <protocol> <player>`, then `<token> <ready>`, connectionless, twice a second | the next host's server to every other player and to an old host that is leaving | the caller's player, the token of the player who is called, and whether the game stands there |

A replay records `svc_host_transfer` and ignores it when it is watched.

## What does not come along

- **Replays.** The new host starts a recording of its own, so the game is split in two. A guest's own LastReplay holds
  its last part.
- **Random numbers.** Their state is not in a save, so results differ from what the old host would have rolled.
- **Files a map wrote** stay on the old host. Game caches in memory travel with the script's state.
- **Cinematic filters** are not saved. A cut scene goes on without them.
- **Each player's one save and its used pauses** start afresh, as after a
  [loaded multiplayer game](../games/warcraft-3/multiplayer-save-load.md). The map's scripts get no "game loaded" event.
- **`sv_cheats`** and the host's other settings: the new host has its own. The game speed does come along.

## Known limits

- A new host that is lost before its own first copy (30 s) ends the game.
- The new host needs a port that the others can reach. Windows may ask about its firewall the first time a player hosts,
  and until that is answered the others wait. When `game_port` is taken on that machine, the server listens on another
  one: those who are called find it, the LAN list does not.
- A guest on the old host's own computer was known as 127.0.0.1. The new host calls it at the old host's address, so
  that one must have been joined by its address in the LAN.
- A copy stops the host's picture as well as the game, once a minute. It is written like an
  [automatic save](../games/warcraft-3/automatic-saves.md#what-a-save-costs), which takes 34 ms on Lost Temple.
- A guest that waits for a new host sees the still game without a text.

## Tested

- `tools/lan_pair.py --host-transfer` plays all of it with four programs on one machine: a host that leaves, one that is
  killed, one that comes back, and a next host that is killed while it loads. After each move it compares every unit,
  the control groups and who can give orders.
- The server: `server_handover.*` and `server_takeover.*`, the client: `client_handover.*`, the game:
  `wc3_host_transfer.*` and `wc3_dialog_quit.*`.
- No real LAN with several machines yet, and no Windows.

## Measured

`tools/lan_pair.py --host-transfer` on 2026-12-25: four hidden copies of the game on one machine, Lost Temple, four
players, 125 units. Seconds from the host's Quit Mission or from its last sign:

| | The host leaves | The host is killed |
| --- | --- | --- |
| Noticed | 0 | 10.0 |
| The next host has loaded the game | 1.8 | 11.1 |
| Everybody plays on | 2.7 | 12.0 |
| Play lost, the copy's age | 0 | 6.6 |

A copy was 42.3 MB in that run, 0.84 MB packed. Since save version 356 leaves out the zeros it is 5.1 MB, 0.45 MB packed.

The prototype (`proto/host-migration`, 2026-12-24) gave the numbers for the design. Three hidden copies of the game on
one machine: the host, two guests and one computer player. All times are milliseconds after the host's command, the
median of the runs (shortest to longest).

| Planned exit, Lost Temple after 60 s, 9 runs | Time |
| --- | --- |
| The host has saved the paused game | 105 (90 to 317) |
| The save is compressed | 175 (151 to 517) |
| The next host has the copy | 555 (530 to 1,016) |
| The next host runs the game | 1,356 (1,247 to 3,226) |
| The next host's player sees the game | 5,298 (4,853 to 8,272) |
| The other guest sees the game | 5,279 (4,838 to 8,118) |

About 4 s of that was the way a guest loaded into a running game, page by page. Since protocol 83 it fetches one packed
block ([start data](start-data.md)).

**The state is the same.** The prototype listed every unit (type, owner, place, life, mana, order, target, queued
orders, experience, cooldowns, building and research progress), tree, player (gold, lumber, supply) and running timer
when the save was written and again when the next host had read it. The four runs that compared them (one of each kind on
Lost Temple, a planned exit on Footman Frenzy) showed no difference:

| Map | Compared | With an order, with queued orders, in construction |
| --- | --- | --- |
| Lost Temple, 60 s | 267 units, 4,349 trees, 28 players, 1 timer | 9, 3, 3 |
| Footman Frenzy v5.0 AI, 120 s | 280 units, 12 trees, 28 players, 25 timers | 13, 0, 0 |

## How the original game does it

Two copies of 1.29.2 on 2026-12-24 (`oww retail --lan`), one host and one guest:

| The host | The guest |
| --- | --- |
| Ends its mission from the menu (Booty Bay) | Its game goes on without a break: "Anna has left the game.", and the melee rules offer the last player Continue Game or Quit Game. It ended the game 36 s later, and its score screen counts them |
| Vanishes (its process frozen) | Within 5 s it reads "Waiting for host..." with a Disconnect button, greyed at first and lit by 15 s. After 62 to 65 s its game is over: "You were disconnected." with End Mission as the only button, then the score screen without Save Replay |
| Comes back 99 s after it vanished | Is gone. The host plays on alone |

So 1.29.2 hands a game over when its host leaves on purpose, and gives it up when the host is lost. What three players
or more see there was not measured.

## Saves

These are saves of the format before version 356, which wrote every zero of an unused field. The same maps in the
smaller one: [what a save costs](../games/warcraft-3/automatic-saves.md#what-a-save-costs).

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
  Windows. The copy for another machine does without it.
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

### Repeat the prototype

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

## Ways that were not taken

| | A second machine simulating alongside | An Internet game |
| --- | --- | --- |
| Would give | No play lost after a crash | The same as on a LAN |
| Why not | A full simulation on the standby and every order sent to it. Guests send orders and receive snapshots: there is no lockstep to build on, and one difference between two machines would go unnoticed until the hand-over | [#3032](https://github.com/saschb2b/open-work-work/issues/3032): the room closes with its owner and is private after the start, and EOS's own migration is off (`bDisableHostMigration`). The new host would admit the others by Product User ID (`Online_HoldPeer`), guests connect without a room (`Online_Rejoin`), and a closing room must no longer end a guest's game as `CL_FramePrepare` does ([Internet rejoin](internet-rejoin.md)) |

## Found on the way

- **A loaded LAN game stayed dark** for everybody until the next pause ended, and a unit that the map's start had
  removed took the loaded game's unit in its place along, a Gold Mine on Lost Temple. Both were so in every multiplayer
  save up to v0.23.0 ([details](../games/warcraft-3/multiplayer-save-load.md#what-a-load-must-not-keep)).
- A game with computer players could crash in `ai_cast_short`, which read an item's ability without checking that it
  has code (seen with the Archer's `Aegr`). Fixed with [#2984](https://github.com/saschb2b/open-work-work/issues/2984).
- A LAN game started right after the last guest sat down could leave a guest on the loading screen, because one of its
  late lobby packets passed for one of the new game's
  ([#3020](https://github.com/saschb2b/open-work-work/issues/3020)). A start-up packet that is really lost still does
  ([#2997](https://github.com/saschb2b/open-work-work/issues/2997)).
- **Crashes on quitting, seen on Windows only.** DotA 6.78c crashed on quitting there. On Linux it quits cleanly in
  debug, release and AddressSanitizer builds, also after 20 saves and 6 loads. Random Farm TD damaged the heap within
  24 s of play, seen in a debugger as a write to a freed block. That map is not on the Linux machine.
