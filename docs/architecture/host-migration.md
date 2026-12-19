# Host migration

What it would take to keep a multiplayer game alive when its host leaves
([#2936](https://github.com/saschb2b/open-work-work/issues/2936)). This is research: nothing here is in the game.
Today the host's machine is the server, so everybody's game ends with it.

**Recommendation: build the planned exit first.** The leaving host pauses the game, saves it once, sends the save to
one guest, waits until that guest runs the game, then leaves. The others come back through the existing
[rejoin](network.md#lan-rejoin-protocol-29). It costs nothing during play and loses no play. The save stops the game
for about 0.2 s and the next host needs 1.3 to 5.9 s to load it. The transfer is the open cost: a raw save is 39 to
59 MB, so it must be compressed. A copy for crashes is a later, optional step.

## Measurements

Release build of dev `c8227537e` plus the timing lines of the research branch. AMD Ryzen 9 5900X (Windows shows
6 cores, 12 threads), 32 GB RAM, Radeon RX 7900 XTX, NVMe SSD, Windows 11 Pro. The Frozen Throne data, hidden window,
`com_maxfps 60`, `net_ip 127.0.0.1`, `sv_cheats 1`. Each run fast-forwards to the mark and returns to normal speed
before it measures. Medians of 10 saves and 3 loads per mark, with nothing else running.

| Map | Game time | Save | Game stops for, median (longest) | Load: map start + reading the save | Load command to first snapshot |
| --- | --- | --- | --- | --- | --- |
| (4)LostTemple | 1 min | 41.3 MB | 159 ms (171) | 542 + 229 ms | 1.30 s |
| (4)LostTemple | 5 min | 42.1 MB | 157 ms (164) | 543 + 236 ms | 1.30 s |
| (4)LostTemple | 20 min | 42.4 MB | 158 ms (248) | 544 + 235 ms | 1.32 s |
| (12)DivideAndConquer | 1 min | 54.4 MB | 203 ms (227) | 683 + 452 ms | 1.73 s |
| (12)DivideAndConquer | 20 min | 58.7 MB | 221 ms (227) | 685 + 471 ms | 1.86 s |
| DotA 6.78c (8.3 MB map) | 1 min | 38.9 MB | 172 ms (222) | 5087 + 205 ms | 5.93 s |
| DotA 6.78c | 30 min | 39.6 MB | 163 ms (176) | 4961 + 199 ms | 5.85 s |

The saves come from the multiplayer writer (`SV_SaveNamed` with its multiplayer flag) in a local lobby: one human and
computer players on the melee maps, one human alone on DotA. A full human lobby was not measured.

- **The size hardly depends on game time.** On Lost Temple about 60 % is component pools (25.5 MB), 10.7 MB is
  level and fog state of fixed size and 5 MB is entities. Scripts take 0.1 to 1.2 MB.
- **About two thirds of the stop is the flush to disk.** On Lost Temple at 20 min: writing 38 ms, checksum 10 ms,
  flush 106 ms, rename 4 ms. A copy kept in memory would skip the flush.
- **DotA loads slowly because the map starts slowly** (object data and the script's `main`). Reading the save takes
  0.2 s. A next host that prepares the map before the old one leaves would save most of it.

### Transfer, estimated

Not measured. The save transfer sends 32 pieces of 1200 bytes per round trip over UDP (about 38 KB) and 128 pieces of
1132 bytes over EOS (about 145 KB), uncompressed. A 42 MB save needs about 1,100 round trips over UDP, so 18 to 36 s
at 16 to 33 ms each. An upload of 10 Mbit/s needs 34 s. Both are too long for a pause.

### Not measured

| What | Why, or what it would decide |
| --- | --- |
| What Warcraft III 1.29.2 does when a LAN host leaves | Could not be run on the PC used here. |
| Compressed size and time | Decides whether the transfer fits into a short pause. Measure this first. |
| Transfer time over loopback, LAN and EOS | Only estimated above. |
| Size of the difference between two saves | Decides whether a running copy is affordable. |
| A map whose save is larger than 59 MB; Green Circle TD | The run was stopped before it finished. |
| The hand-over itself | The prototype's hand-over code was written but never built or run. |
| A second machine simulating alongside: its cost, and whether two machines agree | Not started. |

### Repeat it

Everything is on the branch `proto/host-migration`, which is not meant to be merged. `net_ip` keeps its test games on
the loopback address. The scripts find the game data through `WC3DATA` or `.wc3data` and write
`build/research/runs/<name>.json`. The raw numbers of the table are in the branch's `tools/research/results/`.
The scripts ran on Windows before they were moved to the branch and have not been run from it or on Linux.

```sh
python tools/oww.py build release
python tools/research/meas.py melee temple "Maps/(4)LostTemple.w3m" 60 300 1200
python tools/research/meas.py custom greentd "<path>/Green Circle TD Mega 10.5.w3x" 60 1200
python tools/research/hand.py exit handexit       # planned exit
python tools/research/hand.py crash handcrash     # the host is killed, a standby takes over
python tools/research/hand.py double handdouble   # the next host leaves too
```

Compressed size of a save the runs left behind:

```sh
python -c "import sys,time,zlib; d=open(sys.argv[1],'rb').read()
for l in (1,6): t=time.time(); n=len(zlib.compress(d,l)); print(l, len(d), n, round(time.time()-t,2))" <save>
```

## Getting the state to the next host

| | A save on leaving | A save every so often to a standby | A second machine simulating alongside |
| --- | --- | --- | --- |
| Covers | Leaving on purpose | Also a crash or a lost connection | Also a crash |
| Cost during play | None | A stop of 0.16 to 0.22 s and 39 to 59 MB raw upload for every copy | A full simulation on the standby, and every order sent to it |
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

Connection quality is a possible later refinement. Speed matters less: the load is a few seconds at most here.

**A split network** cannot produce two games on a planned exit, because the old host decides. After a crash only the
one standby holding the copy may continue, and only when another guest reaches it. With two players left it continues
alone. Any other guest waits and then gives up. It never starts a game of its own.

## How guests find the new host

Rejoin already does most of it: guests keep their slot by a per-player token, and the game waits for them. Two things
are missing everywhere. Tokens are not in the save, and `SV_Map` gives a loaded game a new id, so a plain load
orphans every token. The old host must hand the game id and the tokens to the new one, and the new address to the rest.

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

1. Planned exit on LAN and VPN.
2. Compressed save transfer. Measure the ratio before step 1 is finished, since it decides how long players wait.
3. Planned exit on the Internet.
4. The ordered list, and a second player leaving at the same moment.
5. An optional copy for crashes, once saving no longer stops the game.

Steps 1 and 3 add messages and step 2 changes how a save is sent. Each needs the owner's approval and a new
`BZ_PROTOCOL_VERSION`.

## Found on the way

- A game with computer players can crash in `ai_cast_short` (`games/warcraft-3/game/skills/s_ai_cast.c`), which reads
  an item's ability without checking that it exists (seen with `Aegr`). The research branch has a guard, which the
  melee measurements needed. Dev does not.
- Random Farm TD damages the heap within 24 s of play and crashes on quitting. A debugger showed a write to a freed
  block. The writer is unknown.
- DotA 6.78c also crashes on quitting. Whether the cause is the same is unknown.
