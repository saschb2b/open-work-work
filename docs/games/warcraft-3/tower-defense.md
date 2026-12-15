# Tower targeting, sales and wave orders

Counter-Strike TD 4.0 Beta 34 builds its early towers from an unarmed building (`osld`). Level 6 sends
Fel Orc Grunts (`u008`) with 16,000 life. The similar rawcode `o008` is a Peon used to sell a tower.
The [map sweep](custom-map-compatibility.md#tower-defense) covers other tower defense maps.

## What to measure

Work on a local copy. Inspect the map's triggers with
`python3 tools/oww.py data cat war3map.j --map build/td34.w3x -o build/td34.j`.
Use the [retail measurement workflow](../../retail-measurement.md) with the same object data in both runs.
Keep the map, extracted script and measurements under `build/`.

| Beta 34 probe | Before | After | Retail 1.29.2 |
|---|---:|---:|---:|
| `o016` acquisition range and type default | 450 and 0 | 900 and 900 | 900 and 900 |
| Hits on a paused `u008` by 6 seconds | 1 | 27 | 28 |
| Sales completed when one of two towers gets an Attack order during Sell | 1 | 2 | 2 |
| Queued Peons seen by an owner query during 30 sales | 30 | 0 | 0 |
| Kills among 40 simultaneous spawns before all towers sell | 0 | 8 | 8 |

- For the single tower, reveal the map as in its setup trigger. Make `o016` at (-5760, 3392) facing east and
  the target at (-5510, 3392). Placement puts their centres 510 apart. Count `EVENT_UNIT_DAMAGED` by source.
  `EVENT_UNIT_ATTACKED` alone counted 28 swings before the fix. For the two sales, issue the training orders
  at 2 seconds and retarget one tower 0.25 seconds later. The other tower should keep shooting too.
- For the stress test, run the map initialization, place two rows of 15 towers at y = 3648 and 3264 starting
  at x = -6080, 128 apart. Set `udg_pointer` to 6 and run `gg_trg_Spawn1` 40 times. Order every tower to
  train `o008` at 10 seconds, twice for every second tower. Both engines finished 30 sales for 750 gold and
  left no live Peons. At 24 seconds all 32 survivors still had Move orders and the player had 1,386 gold.
- To test the actual level, start at pointer 5, run `Trig_NextWaveTimer_Expired_Actions` and sell alternate
  towers at 10 seconds. At 45 seconds both engines had sold 15 towers and all survivors had Move orders.
  Kill counts still differed, 30 here and 28 in retail. Neither run reproduced a persistent visible Peon.
- To separate target changes from lane movement, give each tower 36 paused enemies at 10 life, with one
  tower facing its group at 209 and another at 693. In 12 seconds both engines recorded 36 shots and 36
  kills up close, 59 shots and 29 kills at distance. The longer flight allowed two shots at the same victim.

## Where to look

- **Missing repeat hits.** `o016` sets a 0.2 second cooldown and no damage point. In `skills/s_attack.c`,
  zero wait tells `unit_runwait` that a shot already fired. Keep a due hit pending with `FLT_MIN`, as
  `attack_backdate` does, while keeping its actual deadline. The [attack clock](attack-swing-rate.md)
  still owns cooldown. [Acquisition](neutral-creep-guard.md#acquisition-range) uses player vision.
- **Slow target changes.** An automatically firing tower that kills its target can take the next visible
  enemy after its backswing and any queued orders. Restarting the idle scan made it wait up to 0.5 seconds
  per kill. `S_IdleShotDeadline` uses the existing cooldown deadline for a zero-windup tower missile so
  switching targets does not add another server frame (`t_tower_retarget.c`).
- **Stalled sales.** The current move used to drive all production. Starting Train interrupted a shot,
  Attack interrupted Train, and returning to stand cleared the queue. An armed structure can now keep its
  combat move. `CAbilityTrain` advances the queue on `A_UPDATE` only when the work move is absent. A worker's
  build target, construction self-link and the next entry of a hidden trainee are separate uses of `build`.
- **Script identity.** At training start and cancellation only the type is available. At finish the tower
  is `GetTriggerUnit()` and the Peon is `GetTrainedUnit()`. The map explodes both and credits the tower's
  point value to the Peon's owner. [Group queries](jass-groups.md#group-enumerations) skip queued units.
  A producer pending removal cannot complete another item on the way out.
- **Missed corners.** A separate stress test recycles the whole waypoint pool while two runners share a
  destination. `move_ensure_goal` recovers the issued point for individual Move and Smart orders without
  publishing another order. Formation slots and interaction targets cannot be reconstructed this way.

Run `python3 tools/oww.py test wc3-engine 'wc3_tower*'` for combat and training. The related tests are
`wc3_worker_acquire.*`, `wc3_production.*`, `wc3_group_enum.*` and `wc3_move_wave.*`. All use synthetic
fixtures and run without the map.
