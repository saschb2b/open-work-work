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
runs the whole simulation, so its costs and its hard limits decide how long a game can go.

## What changed

Measured with the stress map below on a Ryzen laptop, release build, host rendering a 1280×720 window.

| Problem | Before | Now |
|---|---|---|
| Per-unit record pools (food ledger, artillery, item) held 2,048 each | The game stopped with "WC3 pool food exhausted" after about 2,000 units | One record per edict (`PER_ENTITY_POOL_CAP`), so they can't run out before edicts do |
| The area index (`SV_AreaEdicts`) was a 64-leaf tree; everything crossing a split, including about 4,500 trees on Lost Temple, sat in inner nodes every query walked | 21% of all CPU at 1,700 units; 43 ms simulation frame at 2,000 units | Loose uniform grid, 128-unit cells (`server/sv_world.c`); 23 ms at 2,000 units |
| Snapshot merge sentinel `HIGH_NUMBER` was 9999 while edicts go to 16,000 | A snapshot with an entity numbered above 9999 hung or crashed the host | `INT_MAX`, with a static assert |
| Point orders took one of 256 ring waypoints each | A wave wrapped the ring; attack-moving units walked to another order's destination | Orders to the identical spot share a waypoint (`Waypoint_addShared`); the ring holds 1,024 (saves made with 256 keep 256) |
| Every point order copied the whole pathing map and stamped every unit | One full copy per unit per group order | One stamp per group order (`CM_BeginPathingBatch`) |
| Timers were never reused; Blizzard.j `PolledWait` (GUI "Wait (game-time)") creates one per wait | After 4,096 waits `CreateTimer` failed and waits stopped | Destroyed timers are reused after 10 s, oldest first, with a new generation |
| Triggers were never reused | Damage-detection systems ran out after 4,096 units | Destroyed triggers are reused after 5 minutes, and their actions and conditions are freed then |
| A finished special effect that the script never destroyed (GUI maps leak one per death) kept its edict | About 10,000 deaths in, `G_Spawn` ran out of edicts and units silently stopped spawning | Near the limit (1,024 edicts left) finished effects are freed (`G_ReclaimFinishedEffects`); `DestroyEffect` ignores anything that is not an effect, so a stale handle can't remove a unit |
| Registrations on a specific unit stayed until `DestroyTrigger` | The 16,384-slot handler table filled up, then a NULL registration crashed `TriggerRegisterUnitEvent` | Freeing a unit's edict retires its registrations, and every register native checks for a full table |

Snapshots that don't fit one UDP datagram are split into packets of at most about 1,400 bytes; see
[the network architecture](../../architecture/network.md).

## Measuring it

`wc3_frame_profile <seconds>` prints one line per interval: frames, average and worst simulation frame time, live
units and edicts, average/worst milliseconds for each part of `G_RunFrame` (scripts, clients, entities, path, ui,
collide, frees, fow, select), and every record pool that is at least a quarter full.

```text
WC3 frame profile: 10s frames=100 avg=23.48ms max=48.72ms units=2041 edicts=7729/16000 | scripts 1.16/22.66 ... | pools destructable=4459/8191 unit_state=6520/15999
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

`make test` covers the limits in `games/warcraft-3/game/tests/t_long_game.c`: timer and trigger reuse,
retired unit registrations, pool sizes, shared waypoints, and the grid against a full scan.

## Still open

Measured or read from the code, not fixed yet, roughly by how much they cost:

- **Rendering is now the host's largest cost.** Each unit is one draw per geoset layer, with no instancing, and its
  skeleton is evaluated on the CPU. The frame rate fell from 64 to 42 at about 2,000 units on screen.
- **JASS VM copies.** Every filter, condition and thread copies an ~80 KB VM state. `GroupEnum*` runs the filter
  once per candidate. JASS arrays are linked lists, so `a[i]` walks the list.
- **Event dispatch** scans every handler up to the high-water mark for every queued event.
- **Fog of war** reveals a disk per unit per viewer every frame (about 5% of host CPU at 2,000 units).
- **Line Tower Wars mazes.** Every tower that starts, finishes or dies rebakes the whole pathing map and drops every
  cached flow field.
- **Snapshots carry at most 1,024 entities per client.** Beyond that, the farthest trees, doodads and effects drop
  out first.
- **Sound entity numbers** are packed into 13 bits, so sounds on entities numbered 8192 and above get the wrong
  origin.
