# Tower targeting, sales and wave orders

Counter-Strike TD 4.0 Beta 34 builds its early towers from an unarmed building (`osld`). Level 6 sends
Fel Orc Grunts (`u008`) with 16,000 life. The similar rawcode `o008` is a Peon used to sell a tower.
The [map sweep](custom-map-compatibility.md#tower-defense) covers other tower defense maps.

## Tower benchmark

Start here for a damage, targeting or attack-effect report. The same generated TFT map runs in retail
1.29.2 and in the native game. It needs the player's game data and no downloaded tower defense map.

```sh
python3 tools/oww.py tower-bench --ensure
python3 tools/oww.py tower-bench
python3 tools/oww.py test wc3-engine 'wc3_tower_effects.*'
```

`--ensure` saves a reference only after two identical, complete retail runs. The second command replays
against that reference after a build. Use `--record` to measure again. To test custom gameplay constants,
add `--misc build/misc.txt` to both commands with a local `war3mapMisc.txt`. Changes to the generated map
or game archives need their own [reference](../../retail-measurement.md#repeatable-comparisons).

Look in `build/tower-bench/` (or `custom/` under it for `--misc`). Open `tower-bench.w3x` to inspect
the range. Filter `comparison.csv` for nonzero `delta` (native minus retail). Damage and life fields
ending in `_x100` are integer hundredths. `comparison.json` lists all differences and the reference key.
Exit 0 means every measured field matches, 1 means differences, and 2 means the run failed. A missing
or duplicate row, a missing unit or damage from another lane invalidates the run.

`tools/oww_tower_bench.py` builds the object data and passes the cases to `tools/parity/tower_bench.j`.
Extend the weapon or effect lists there to test a shared rule once across variants.

| Cases | Measurement |
|---|---|
| 49 `attack`, 14 `armor` | All seven attack types against seven defense types at zero armor, then each attack at −4 and +4 medium armor. |
| 8 `weapon`, 2 `point` | All weapon deliveries with a unit target, plus Attack Ground for artillery and artillery line. |
| 88 `effect` | Each weapon with Frost Attack, Frost Breath, Poison Sting, Slow Poison, Venom Spears, Feedback, Incinerate, or an innate Fire, Frost, Venom or Corruption orb. |
| 16 `target`, `dual`, `immune` and `rate` | Air, ground and building masks, both weapon slots, spell immunity and two cooldowns. |
| 1,078 `script` | `UnitDamageTarget` for all 7 attack types × 22 damage types × 7 defenses, with 100 damage and +4 armor. Includes fire, cold, lightning and poison. |

Each of the 177 physical lanes aims a tower at a stationary, non-regenerating 4,096 HP target 384 units
away. Its main attack rolls 99 + 1d1. Behind the target, extra units sample area damage at 64, 160, 256
and 384 units. At 1.5 seconds the script reads movement speed, armor, negative buff counts and four buff
IDs. At four seconds it reports attack starts, primary damage callbacks (including zero), first and total
event damage, life lost and mana. The separate script table measures life lost only.

### Results and open cases

Stock data and a second run with `DefenseArmor=0.10` and changed `DamageBonusNormal` and `DamageBonusPierce`
agreed with retail in 1,228 of 1,255 cases after the combat fixes. All attack, armor, script, target,
dual, immunity and point cases matched. Keep the remaining differences visible on replay.

- **20 line cases.** On unit orders, `mline` and `aline` hit the unit 160 behind the target here. Retail
  skipped it and dealt full damage at 256, where our `aline` applied quarter damage. Sampling every four
  units showed separate hits about 0.2 seconds apart. See [line weapons](attack-damage.md#line-weapons).
- **6 poison cases.** Normal and instant hits expose `Bpoi` or `Bspo` here. Retail reported the second
  token (`Bpsd` or `Bssd`) in a repeated-shot control. Damage, speed and counts agree. Check removal and
  refresh with both tokens before changing [poison status handling](poison-attacks.md).
- **1 fast attack.** A 0.3-second cooldown produced 13 starts in retail and 12 here, with 11 hits in both.

The range isolates engine behavior. It does not cover every combination of stacked abilities, moving
targets, custom trigger logic or visual effects. Use the wave controls below for movement and acquisition.

## What to measure

Work on a local copy. Inspect the map's triggers with
`python3 tools/oww.py data cat war3map.j --map build/td34.w3x -o build/td34.j`.
Use the [retail measurement workflow](../../retail-measurement.md) with the same object data in both runs.
Keep the map, extracted script and measurements under `build/`.

Run the shared controls before trying another tower. On a flat TFT map, create five Guard Tower copies
and one Footman copy in this order. The identifiers come from the order of the `-new` arguments.

```sh
D=$(python3 -c "import sys; sys.path.insert(0,'tools'); import oww; print(oww.data_dir())")
build/bin/maptool -newmap -data "$D/War3.mpq" -data "$D/War3x.mpq" -save build/td-flat.w3x
build/bin/maptool -objects build/td-flat.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" \
    -new hgtw -new hgtw -new hgtw -new hgtw -new hgtw -new hfoo \
    -obj hgtw.uhpm=3333 -obj hgtw.uacq=1600 -obj h000.ua1c=0.1 -obj h000.udp1=0.2 \
    -obj h001.ua1c=0.1 -obj h001.udp1=0.3 -obj h001.ubs1=0.8 -obj h002.ua1c=0.1 -obj h002.udp1=0.5 \
    -obj h003.ua1c=0.31 -obj h003.udp1=0.3 -obj h004.ua1c=0.4 -obj h004.udp1=0.3 -obj h004.ubs1=0.8 \
    -obj h005.ucol=0 -obj h005.umvs=400 -obj hfoo.uhpm=10000 -obj hfoo.umvs=180 -save build/td-units.w3x
build/bin/maptool -script build/td-units.w3x -data "$D/War3.mpq" -data "$D/War3x.mpq" \
    -j tools/parity/probes/td-wave.j -save build/td-wave.w3x
python3 tools/oww.py retail build/td-wave.w3x --result td-wave.txt
```

In 1.29.2 the first five pairs repeat every 220, 320, 520, 320 and 400 ms. Compare deadlines in
`wc3_attack_swing_rate.*`. Native attack events arrive on 100 ms frames, so a single gap can be longer
or shorter. The first swing can also differ with reaction delay. Over seven seconds these pairs gave
32, 22, 14, 22 and 18 starts in retail and 31, 22, 13, 21 and 18 here. Inspect release and impact separately.

Pair 6 starts hidden, becomes visible at 2.5 seconds and first attacks at 2.986 in retail. Pair 7 gets an
explicit order and keeps firing after being hidden at 0.5 seconds. Both engines recorded five and eight
starts respectively. Test `wc3_hidden_unit_acquire.*` uses the real `ShowUnit` native.
The [copy controls](../../wc3-data-model.md) distinguish the original's 3,333 HP and 1,600 acquisition
from each copy's 500 and 700. All four walkers start with 420 HP. Compare `TD walk` rows by sample number
every half second with `wc3_move_long_columns.*`. All four final positions were within 0.1 world units
of retail. The two middle turns matter. At 2.5 seconds walker 2 reaches y 1016, then at 5 seconds
it reaches y 20. A full step immediately after the turn put it at y 16 instead.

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

## Wave checks on other maps

These are controlled lanes on local copies with each map's object data. They exercise combat and
scripted orders independently of voting, countdowns and multiplayer setup. Count attack starts
with `EVENT_PLAYER_UNIT_ATTACKED` and damage events on each victim separately. One shot can hit
several units or land after the original target dies.

| First wave | Before | After | Retail 1.29.2 |
|---|---:|---:|---:|
| Wintermaul DV 4, attack starts by 35 s | 123 | 136 | 136 |
| Wintermaul, damage events by 35 s | 97 | 126 | 127 |
| Wintermaul, damage by 35 s | 960 | 625.875 | 630.719 |
| Wintermaul, kills by 35 s | 42 | 27 | 26 |
| Element TD Survivor 3.0, life lost to an 18 damage hit | 18 | 12.414 | 12.414 |
| Element TD, kills and gold by 35 s | 6 and 6 | 5 and 5 | 5 and 5 |
| Legion TD Mega 3.44, deaths in five isolated low-life hits | 1 | 3 | 3 |
| Legion TD, Crabs reaching mid by 30 s | 36 | 17 | 15 |
| Legion TD, Crabs killed by 35 s | 17 | 9 | 8 |
| GREEN TD MegaPro 11.6, Chaos Tower attack starts to clear | 3 | 12 | 12 in the issue, 15 with detailed logging |

The first column records the original reports. After the earlier splash and low-life fixes,
Wintermaul already had 25 kills from 132 starts and 596.906 total damage. Legion had 16 kills.
For unambiguous per-wave counts, filter both the attacker and victim by type.

- In [Wintermaul](https://www.epicwar.com/maps/1/), keep the west lane and its movement and sale triggers.
  Place five `hC02` towers at y = 1024, x = −4096 through −3584 every 128. Spawn two groups of 35
  `ushd` as in level one and sell the centre tower at 17 seconds. To isolate crowd movement, omit
  the towers. By 25 seconds 62 Scouts passed y = 700 here and 41 in retail. All 70 passed by 30 seconds.
  With the towers, 14 had died by 25 seconds here and 11 in retail. At 35 seconds the player
  held 134 and 133 gold respectively. Of the hits, 58 versus 50 did less than 4 damage and
  29 versus 18 did at least 8. The aggregate damage still hides a different splash distribution.
  See [walking with zero collision](unit-placement-cells.md) and [#2733](https://github.com/saschb2b/open-work-work/issues/2733).
- In [Element TD](https://www.epicwar.com/maps/7519/), start the red lane with 50 lives, difficulty
  three and three `h01T` at x = −3776, y = 4288, 4160 and 4032. All 24 creeps start at 56.25 HP.
  Check `A01R` in isolation with an 18 damage hit. Ranks one to five cost 15.652, 13.846, 12.414,
  11.250 and 10.286 life. Removing it restores 18. The wave still recorded 39 hits here and 53
  in retail. Without towers, both respawned all 24 creeps and reached 26 lives, by the 60 and
  65 second samples respectively.
- In [Legion TD](https://www.epicwar.com/maps/202849/), replace only the script in the archive.
  Repacking with `maptool -save` lost the imported unit SLKs. Use `Vg` to convert three `h00M`
  in lane three and start `Xb`. Both games spawned 36 Crabs in each lane. In undefended lane one
  the midpoint trigger counted 17 entries by 30 seconds here and 15 in retail. The turn trigger
  counted 37 and 50 entries for the same 36 distinct units. In the defended lane, the hidden
  towers used to acquire Crabs alongside their replacements. Only the Peewees now attack.
  All three died after 24 attack starts here and 21 in retail
  ([#2738](https://github.com/saschb2b/open-work-work/issues/2738)).
- In [GREEN TD](https://www.epicwar.com/maps/12211/), build `h000` at (384, 512), upgrade to
  `h002` and sell via `ncop`. The cost, upgrade and refund were 25, 1 and 25 gold in both games.
  Build `h00T` at (384, 1920) at 14 seconds. All 16 Footmen were moving by 44 seconds. The tower
  cleared them by 49 seconds here and 50 in retail. Both entered wave two with 1,249 gold
  ([#2737](https://github.com/saschb2b/open-work-work/issues/2737)).
  Keep the original issue counts separate from the detailed trace. The first spawn in the
  trace came at 43.1 seconds here and 43.614 in retail. By 47 seconds the trace had 10 dead
  from seven starts here and eight from six in retail. The original retail sample had seven
  dead from five starts. Count attack events independently of splash hits and wave rewards.

Run `python3 tools/oww.py test wc3-engine 'wc3_tower*'`, then use the patterns
`wc3_unit_armor_ability.*` and `wc3_damage_min_life.*` for the isolated damage checks.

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
  is `GetTriggerUnit()` and the Peon is `GetTrainedUnit()`. The map explodes both (the
  tower still [leaves its ruin](corpse-mechanics.md#explosions-and-shadows)) and credits the tower's
  point value to the Peon's owner. [Group queries](jass-groups.md#group-enumerations) skip queued units.
  A producer pending removal cannot complete another item on the way out.
- **Missed corners.** A separate stress test recycles the whole waypoint pool while two runners share a
  destination. `move_ensure_goal` recovers the issued point for individual Move and Smart orders without
  publishing another order. Formation slots and interaction targets cannot be reconstructed this way.

Run `python3 tools/oww.py test wc3-engine 'wc3_tower*'` for combat and training. The related tests are
`wc3_worker_acquire.*`, `wc3_production.*`, `wc3_group_enum.*` and `wc3_move_wave.*`. All use synthetic
fixtures and run without the map.
