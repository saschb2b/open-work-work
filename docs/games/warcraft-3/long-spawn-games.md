# Long spawn games

Spawn maps such as Footmen Frenzy, Line Tower Wars and tower or hero defense keep creating units for an hour. In the
original game they slowed down until they were unplayable, on any hardware. This page records why that happened,
what this engine does instead, what was measured, and what is still open.

## Why the original slowed down

These come from community measurements and engine notes. Blizzard never published internals.

- **Pathing throughput per player.** The path solver serves only a few moving units per player per frame. The rest
  stand and stutter, and spawning many units on one spot forces re-paths
  ([Blizzard forum](https://us.forums.blizzard.com/en/warcraft3/t/need-fix-mass-unit-movement-lag-issue/39305),
  [Hive](https://www.hiveworkshop.com/threads/exactly-what-causes-units-to-repeatedly-pause-when-over-100-food-limit-and-how-to-prevent-it.324019/)).
- **Script work per unit event.** Every spawn, death, order and damage event runs JASS, which is slow.
- **Leaks that accumulate.** Leaked groups, effects, timers and triggers pile up. Some engine events leak an
  internal object per dispatch ([jassdoc](https://github.com/lep/jassdoc)). A `local` handle that isn't set to null
  is never recycled.
- **Lockstep networking.** Everyone waits for the slowest computer
  ([GHost++](https://github.com/Shiox/ghostpp), [W3GS_START_LAG](https://bnetdocs.org/packet/519/w3gs-start-lag)).

This engine is server-authoritative, not lockstep: a slow guest drops frames without stopping the others. The host
runs the whole simulation, so its costs and its hard limits decide how long a game can go. A guest whose game crashes
mid-game can come back: the host holds the slot and the player rejoins from the LAN list
([LAN rejoin](../../architecture/network.md#lan-rejoin-protocol-29)).

## What changed

Measured with the stress map below on a Ryzen laptop, release build, host rendering a 1280×720 window.

| Problem | Before | Now |
|---|---|---|
| Per-unit record pools (food ledger, Shadowmeld, artillery, item, …) were fixed arrays of 2,048 | The game stopped with "WC3 pool food exhausted" after about 2,000 units, or "shadowmeld exhausted" with 2,000 archers | Every pool grows in chunks of 256 on demand, up to one record per edict (`g_pool.c`), so none runs out before edicts do and unused capacity costs nothing |
| The area index (`SV_AreaEdicts`) was a 64-leaf tree; everything crossing a split, including about 4,500 trees on Lost Temple, sat in inner nodes every query walked | 21% of all CPU at 1,700 units; 43 ms simulation frame at 2,000 units | Loose uniform grid, 128-unit cells (`server/sv_world.c`); 23 ms at 2,000 units |
| Snapshot merge sentinel `HIGH_NUMBER` was 9999 while edicts go to 16,000 | A snapshot with an entity numbered above 9999 hung or crashed the host | `INT_MAX`, with a static assert |
| Edicts stopped at 16,000, and a map's doodads each take one | Elder Siege Defense's 16,149 doodads filled them before its script made a unit: no units, a black screen | 32,768 edicts, the most a 16-bit entity number holds ([protocol 30](../../architecture/network.md#entity-numbers-and-entity-sounds-protocol-30)) |
| An entity sound packed its entity number with the channel into one short | Units numbered above 8191 sounded from another entity's place | The whole number, then a channel byte (protocol 30) |
| Point orders took one of 256 ring waypoints each | A wave wrapped the ring; attack-moving units walked to another order's destination | Orders to the identical spot share a waypoint (`Waypoint_addShared`); the ring holds 1,024 (saves made with 256 keep 256) |
| Every point order copied the whole pathing map and stamped every unit | One full copy per unit per group order | One stamp per group order (`CM_BeginPathingBatch`) |
| Timers were never reused; Blizzard.j `PolledWait` (GUI "Wait (game-time)") creates one per wait | After 4,096 waits `CreateTimer` failed and waits stopped | Destroyed timers are reused after 10 s, oldest first, with a new generation |
| Triggers were never reused | Damage-detection systems ran out after 4,096 units | Destroyed triggers are reused after 5 minutes, and their actions and conditions are freed then |
| A finished special effect that the script never destroyed (GUI maps leak one per death) kept its edict | About 10,000 deaths in, `G_Spawn` ran out of edicts and units silently stopped spawning | Near the limit (1,024 edicts left) finished effects are freed (`G_ReclaimFinishedEffects`), and their slots wait 60 s before reuse, so a late `DestroyEffect` on a kept handle finds a free slot and does nothing |
| Registrations on a specific unit stayed until `DestroyTrigger` | The 16,384-slot handler table filled up, then a NULL registration crashed `TriggerRegisterUnitEvent` | Freeing a unit's edict retires its registrations, and every register native checks for a full table |

| Snapshots held 1,024 entities, and your own units outranked everything wherever they stood | With 1,600 of your own footmen at home, the enemies on screen dropped out of your snapshots and vanished | 2,048 entities; on-screen entities rank first, then your own units elsewhere, then minimap contacts (`server/sv_ents.c`). The entity ring keeps its size; a delta base it has overwritten gets a full frame |
| A snapshot went out as one UDP datagram | Above about 64 KB (9 KB on macOS) `sendto` failed and the joined player froze | Packets over 1,400 bytes travel as fragments (protocol 28, [network architecture](../../architecture/network.md)) |
| Simulation, snapshots and rendering took turns on one core | 116 host FPS at 2,000 units (10th percentile 59); with a 120 FPS cap, 68 | The local server runs on its own thread while the client draws ([threads](../../architecture/threads.md)): 277 FPS (238), and a steady 120 with the cap |

### Rendering

Measured with the render bench below (standing units, 1280×720, release build, uncapped, the server on its own
thread) on an Intel Core Ultra laptop's integrated graphics (Mesa 26, desktop GL; the GLES 3.0 build gives the same
numbers and picture).
Draws are all renderer submissions per frame; renderer CPU is `r_profile`'s frame time, the GPU column its
`r_profile 2` sample at 2,000 units.

| Units on screen | FPS before → after | Draws | Renderer CPU (ms) |
|---|---|---|---|
| 500 | 153 → 328 | 2,379 → 184 | 6.5 → 3.0 |
| 1,000 | 83 → 250 | 4,531 → 205 | 12.1 → 4.0 |
| 2,000 | 36 → 158 | 8,811 → 237 | 27.4 → 6.3 (GPU 21 → 2.5) |
| 2,000 walking (`--bench-walk`) | 36 → 147 | 8,891 → 236 | 27.0 → 6.7 |

| Problem | Before | Now |
|---|---|---|
| One draw per unit per geoset layer, each uploading a bone palette of up to 128 matrices | ~4 draws per unit; at 2,000 units 8,800 draws, and the GL driver took a quarter of the CPU | Units of one model draw as one instanced draw per geoset layer and texture; bone palettes go to a float texture ([instanced models](../../architecture/model-shader.md#instanced-models)) |
| The alpha pass evaluated skeletons again beyond a 96-entry pose cache | 9 ms of alpha pass at 2,000 units | Blended layers draw from the pose the solid pass wrote: 0.5 ms |
| Every visible unit evaluated its skeleton, though waves spawned together play the same frames | 2,000 skeletons a frame; about 100-300 distinct samples | One evaluation per sample (model, frames, clock); units without billboarded bones share its palette, the others restore it and redo only those bones |
| An animation event (footstep, sound) evaluated the whole skeleton, on screen or not | One skeleton per key crossing | Only the event node's chain of parents (`MDLX_BindNodeChains`); the position is the same, so sounds and splats are unchanged |
| An event dispatch searched the sequence table twice per event key | Two searches per key per unit per frame | Two per unit per frame (`MDLX_EventSpan`) |
| An attached effect found its parent by scanning the scene, then bound the parent's whole skeleton | O(attachments × entities) per pass | A per-scene number index, and only the attachment's node chain |
| Shadows of a mixed crowd alternated textures in scene order | One shadow draw per unit | Grouped by texture (a shadow darkens by a constant, so order doesn't matter); the geometry cache holds 4,096 rectangles |
| Minimap contacts used each player's team-colour texture | One minimap draw per contact | Solid team colours draw as tinted white quads: one draw for all contacts |

## Measuring it

`wc3_frame_profile <seconds>` prints one line per interval: frames, average and worst simulation frame time, live
units and edicts, average/worst milliseconds the JASS VM ran (`jass`, wherever in the frame), for each part of
`G_RunFrame` (scripts, ai, clients, entities, path, ui, collide, frees, fow, select), and every record pool that is
at least a quarter full. For percentiles per tick use `tools/oww.py tick` ([server tick](server-tick.md)).

```text
WC3 frame profile: 10s frames=100 avg=23.48ms max=48.72ms units=2041 edicts=7729/16000 | jass 1.02/22.40 | scripts 1.16/22.66 ai 0.02/0.10 ... | pools destructable=4459/8191 unit_state=6520/15999
```

The simulation runs at 10 frames a second, so an average above 100 ms slows game time for everyone.

The stress map comes from your own install:

```bash
make tools
tools/make_stress_map.py --data "/path/to/Warcraft III"
mkdir -p ~/.local/share/warcraft-3/Maps && cp "build/stress/(4)FrenzyStress.w3m" ~/.local/share/warcraft-3/Maps/
build/bin/openwarcraft3 -data "/path/to/Warcraft III" -roc +set wc3_frame_profile 10 +set cl_camera_edge_scroll 0 \
  +map 'Maps/(4)FrenzyStress.w3m'
```

It is Lost Temple with a spawn loop. Every 2 seconds each of the four players spawns a wave that attack-moves to
the opposite base. Waves grow by one unit every 20 seconds. The script leaks a location and a group per wave and an
effect per death, the way GUI maps do.

For numbers at a fixed size, `--cap N` skips a wave while N units are alive and `--wave 20` starts every wave at 20
units, so the map reaches N within a minute and stays there:

```bash
tools/make_stress_map.py --cap 2000 --wave 20 --out "build/stress/(4)FrenzyStress2000.w3m"
build/bin/openwarcraft3 -data "/path/to/Warcraft III" -roc +set vid_hidden 1 +set com_maxfps 0 +set r_vsync 0 \
  +set cl_camera_edge_scroll 0 +set com_profile 1 +set wc3_frame_profile 10 +map 'Maps/(4)FrenzyStress2000.w3m'
```

`com_profile 1` adds one `SCR_FPS` line (host frames per second) and one `COM_FRAME` line (where the main thread's
time went, and `server_worker_ms`, the server thread's) per second. Add `+set com_server_worker 0` to compare with
the server on the main thread. SIGINT and SIGTERM do not end a game in progress; `timeout -k` does.

For rendering, `--bench N` builds a fixed scene instead of the spawn loop: N allied units of the four stress types
in one grid at the map centre, fog off and the camera pulled back until all of them are on screen. It writes
`build/stress/(4)FrenzyBenchN.w3m`; `--bench-walk` makes the units patrol, `--bench-look` keeps fog of war, uses
the normal camera over the grid's corner and selects a group there, for comparing pictures.

```bash
tools/make_stress_map.py --bench 2000
cp "build/stress/(4)FrenzyBench2000.w3m" "$XDG_DATA_HOME/warcraft-3/Maps/"
build/bin/openwarcraft3 -data "/path/to/Warcraft III" -roc +set vid_mode 4 +set com_maxfps 0 +set r_vsync 0 \
  +set r_stats 1 +set r_profile 1 +set cl_camera_edge_scroll 0 +map 'Maps/(4)FrenzyBench2000.w3m'
```

Give each run its own `XDG_DATA_HOME`: quitting writes `config.cfg`. `+set r_mdx_instancing 0` draws every unit
one layer at a time in the same build, which is how the pictures were compared.

`make test` covers the limits in `games/warcraft-3/game/tests/t_long_game.c`: timer and trigger reuse,
retired unit registrations, pool sizes, shared waypoints, and the grid against a full scan.

## Still open

Measured or read from the code, not fixed yet, roughly by how much they cost:

- **Rendering** of 2,000 units now takes about 6 ms of CPU. What remains: walking crowds whose units are out of step
  evaluate one skeleton each, shadows of moving units are clipped to the terrain every frame, and units with light
  nodes, ribbons or texture animation (heroes, missiles) still draw one layer at a time.
- **JASS VM copies.** Every filter, condition and thread copies an ~80 KB VM state. `GroupEnum*` runs the filter
  once per candidate. JASS arrays find `a[i]` in one step (`jarray.c`, #1268); they were linked lists that `a[i]`
  walked, which cost DotA 6.83c's terrain scan 50-230 ms a tick in its first second.
- **Event dispatch** scans every handler up to the high-water mark for every queued event.
- **Fog of war** reveals a disk per unit per viewer every frame (about 5% of host CPU at 2,000 units).
- **Line Tower Wars mazes.** Every tower that starts, finishes or dies rebakes the whole pathing map and drops every
  cached flow field.
- **Snapshots carry at most 2,048 entities per client.** A battle with more on screen than that drops the farthest.
  More needs a bigger `MAX_MSGLEN` (several client stack buffers have that size) or a compact minimap-contact stream.
- **Dense crowds.** Thousands of units jammed in one spot make each collision query return its 256-entity maximum
  (`SV_AreaEdicts: MAXCOUNT`), and the entity pass grows past the 100 ms tick at about 2,700 units.
- **The server frame is one thread.** Since the server got its own thread ([threads](../../architecture/threads.md)) a
  slow tick no longer holds up the host's picture, but the tick itself (unit thinks and movement, pathing, fog,
  scripts, snapshots) still runs on one core, so above 100 ms it slows game time. The entity pass is most of it and
  depends on order. Snapshots (about 2.5 ms per client per tick at 2,000 units) and fog (about 1 ms) could be
  split per client and per player; snapshots first need a per-client slice of the shared entity ring
  (`svs.next_client_entities`) and their own candidate scratch (`SV_BuildClientFrame`'s static `candidates`).
- **Saves of the stress map do not load.** `load` of a save made in `(4)FrenzyStress` reports
  `WC3 LoadGame: saved event registry dropped live non-region slot 0` and falls back to the map's start, with the
  server thread on or off.
- **Sound entity numbers** are packed into 13 bits, so sounds on entities numbered 8192 and above get the wrong
  origin.
