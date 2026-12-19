# Warcraft III Group Attack And Chase Gaps

This document tracks the remaining gaps against the group Attack, chase, and
combat-movement specification. It describes the implementation in
`skills/s_attack.c`, `skills/s_move.c`, and the order queue as it stands after
the propulsion-window, cooldown-deadline, and active-target identity fixes. It
does not claim that
unverified behavior is a retail mismatch; items marked as coverage gaps need a
representative simulation test before changing production code.

## Implemented Baseline

Direct Attack is fanned out to controllable selected units through
`attack_menu_selecttarget()`. Each unit owns an independent Attack order and
resolves the current compatible Attack 1/Attack 2 profile at use sites. The
explicit `goalentity` remains the target while legal; automatic target search
is a separate path. Attack-Move and Follow retain their parent destination
while opportunistic combat runs, and the order queue stores entity targets as
edict number plus `spawn_time`.

UnitData `propWin` is authored in degrees and converted once to radians when
spawning. `SetUnitPropWindow`/`GetUnitPropWindow` use the native radian value.
Movement applies the window in the shared steering step; zero prevents
translation while turning. Move, Follow, and Build leave the Walk/Stand
transition to that shared steering decision so blocked turns do not restart
the Stand animation each tick. The selected
weapon's `rangeBuffer` is used by a melee hit still pending; a cooling attacker
chases to true range once its backswing ends, and a swing starts only within
true range. See
[Attack Damage](attack-damage.md) for weapon timing, legality, and projectile
contracts, [Pathfinding](pathfinding.md) for shared route behavior, and
[Shift Order Queue](order-queue.md) for queued-target identity.
The active direct target also retains its edict spawn generation through
save/load, and zero `PropWindow` blocks translation while the unit turns in
place.

## Resolved Fixes And Remaining Gaps

### Attack facing gate and turn animation

The shared movement step switches to a stable Stand pose when propulsion is
blocked by the facing window. A swing has its own gate, separate from
`propWin`: 0.2 rad (`ATTACK_FACE_ANGLE`, measured, #1560; not MiscData
`AttackHalfAngle`, which 1.29.2's gate does not read). `attack_faces_target()`
in `s_attack.c` tests it wherever a swing starts:

- **In range, not facing.** `ai_attack_walk` turns the unit one step
  (`unit_facegoal`, the turning code movement uses, at UnitData `turnRate`) and
  parks it in the recovery move ("stand ready"), whose thinker keeps turning
  and starts the swing on the tick the facing comes inside the gate. A
  unit already inside it swings on the same think as before.
- **The swing starts at the update, not the tick.** The swing that waited for
  the turn begins on the 30 ms movement update after the one that brought the
  unit inside the gate, as 1.29.2 checks the facing before it turns
  (`attack_turn()`, `unit_turn_lag()`), never before its cooldown and backswing
  deadlines: its cooldown, damage point and animation count from there
  (`attack_swing()`, `attack_backdate()`). When that update falls in the next
  tick, the swing starts at the end of the turn's tick, at most 30 ms early. A
  Footman with its back to its target swings 180 ms after its turn began, on the
  tick ending at 200 ms, and a 0.33 s damage point lands at 510 ms
  (`t_turn_substep.c`). A swing that waited
  only for its cooldown still starts on the tick.
- **Between swings.** The recovery thinkers turn toward the target every tick,
  so a target circling its attacker is followed during the cooldown, and the
  next swing waits for the facing as the first did. The weapon cooldown is a
  simulation-time deadline and runs out during a turn.
- **A started swing is committed.** The windup keeps turning toward the target
  but is not gated: a target that steps behind the attacker is still hit at the
  damage point, if it is in range.
- **Units that do not turn attack in any direction.** A structure
  (`AI_IMMOBILE`; a rooted Ancient unless Root's turning flag is set,
  `unit_canface()`) and a type without base speed, which has no Move ability in
  1.29.2 ([turret heads](turret-heads.md)): every stock ward. Ours also lets a
  row without `turnRate` attack at once. A map's Rifleman with speed and no turn
  rate turned 3 degrees in 2 s in 1.29.2 and did not fire (#2939).
- **Attack Ground** turns to its point the same way before the first shot.

Spells turn the same way, to a tighter 11.7 degrees, before their cast point
([spell cast phases](spell-cast-phases.md)).

The gate uses whatever the shared turning code does; how fast that is follows.

### Turn speed

UnitData `turnRate` is **radians per 0.03 s update**: half a circle takes
`ceil(pi / turnRate)` updates, 6 (0.18 s) for a Footman's 0.6, 32 (0.96 s) for
the 0.1 of dragons and battleships. One global timer runs every mover's update,
so the updates fall at whole multiples of 30 ms of game time.
`unit_turn_toward()` in `s_move.c`, the one turning routine (movement steering,
`unit_facegoal`, the attack gate, the spell cast's turn), turns `turnRate` once
for each update that falls in the 100 ms tick ending at `level.time`
(`move_turn_updates()`: three or four), and `unit_turn_lag()` says how long
before the end of the tick the update fell that ended a turn. Until this was
read from the executable the engine turned `turnRate` radians per tick, 3.3
times slower (commit `4a56a6516` had assumed the time base), and then
`turnRate * 100 / 30` per tick, which ended every turn on a tick boundary.

Read from `Warcraft III.exe` 1.29.2 (image base 0x400000):

| Address | What it does |
|---|---|
| 0x497cf0, 0x7ff2d0 | `GetUnitTurnSpeed`: the unit's mover (handle at unit + 0x26c), field + 0xb8. The mover's debug dump (0x8af1b0, format `glr[%s] prw[%s] acc[%s] ang[%s]`) names + 0xb8 `ang` and + 0xbc `prw` (prop window). |
| 0xb89d93 | Unit creation passes the UnitData value (row + 0x1e0, what `GetUnitDefaultTurnSpeed` at 0x497570 returns; 0.5 when the type has no row) to the unit's turn speed setter unscaled. The next call sets the prop window from `propWin` times pi/180. |
| 0x8009d0, 0x803990 | The setter (unit vtable + 0xc0, also `SetUnitTurnSpeed`) stores the value modulo 2 pi, with a floor of 0.001. |
| 0x8b00c0, 0x8b0ad0, 0x8b0b90 | The three places a mover turns, all with the same rule: `facing += sign(diff) * min(abs(diff), ang)`. No time factor: one call, at most `ang` radians. 0x8b0b90 first compares `abs(diff)` with `prw`, the propulsion window. |
| 0x8aa740, 0x8ac250, 0x8ac110, 0x8b5220, 0x7f62e0 | The callers up to the movement manager's update: every mover, once per update. |
| 0x4ebb00, 0x4ee0c0 | The update is the handler of event 0x8026a, which a repeating timer posts; its period is the value at 0x115e9f8. |
| 0x40d030 | That value's only writer: a static initializer parsing the literal `"0.03"`. |

`Units\MiscData.txt` and `MiscGame.txt` have no key that bounds or scales the
turn. To repeat the reading: `objdump -d -M intel --start-address=0x8b00c0
--stop-address=0x8b01c0 "Warcraft III.exe"` (the file is a plain PE; the
arithmetic calls 0x9a01c0, 0x9a00b0 and 0x99ffe0 are the game's deterministic
float add, subtract and multiply).

What the engine does not match:

- Movement starts when the facing is inside `propWin` on the tick, not at the
  update: a unit that turned before walking sets off up to 0.1 s late. The
  attack swing starts at the update; the spell cast's point still counts from
  the tick.
- A row without `turnRate` (structures, wards) turns half a radian per tick as
  before; whether such a unit has a mover in retail was not read.

The speed a unit turns at is its own `unitinfo.TurnSpeed`: `SP_SpawnUnit` copies
the row's `turnRate` into it, as retail's creation does, and `SetUnitTurnSpeed`
replaces it with the setter's modulo and floor, so a script value equal to the
row turns exactly as an untouched unit. A change of unit type re-runs the spawn
and takes the new row's; Polymorph and upgrades leave it, as they leave every
field but the move speed. The attack gate's "does not turn" test stays on the
row (`turnRate` 0), a property of the type. The turn speed is in the saved edict
(save version 181).

`t_turn_rate.c` holds the times; `t_attack_facing.c` the swing ticks that
follow from them; `t_unit_turn_speed.c` the natives.

### Target distance uses collision geometry

`attack_target_distance()` is shared by maximum- and minimum-range checks. It
measures from the attacker's collision edge to a unit/destructable collision
edge, or to the target's authored pathing footprint when present. Regressions
cover unit collision radii for both maximum and minimum range; the existing
building-footprint test continues to cover structures. A destructable-specific
range regression is still useful.

### Active direct target incarnation is retained

Active direct Attack stores `attack_target_spawn_time` with its goal pointer,
checks the target incarnation before combat callbacks, and persists the field
through save/load. Regression coverage verifies slot reuse rejection and a live
Attack target round trip.

### Long-route moving-target refresh is bounded by relative displacement

Direct steering and the final approach read the target's current coordinates.
For a longer route, `M_RefreshHeatmapForMover()` reuses a cached target field
until the target moves more than 10% of the current mover-to-target distance
and the field is at least 400 ms old. When no mover is supplied, it retains the
64-unit bound. Tests for reversals, obstacle crossings, and small displacement
at short remaining distance are still needed.

## Acceptance Coverage Still Needed

These scenarios have partial implementation support, but the current automated
tests do not establish the full specification contract:

- **Group surrounds:** movement has per-unit collision and attack stops each
  unit based on its own range, with no global surround-slot allocator. Add
  4/12/24/50 melee attackers around a moving unit and a large building. Assert
  no overlap or target-center deadlock, legal pathing, individual range stops,
  and continued approach by blocked units. Two blobs of 24 melee units against
  each other are covered, measured against 1.29.2: blocked chasers stand, go
  round or turn to an open enemy instead of pacing ([crowd melee](crowd-melee.md)).
- **Moving target chase:** test live direct-target following through an obstacle,
  target reversal, target crossing behind the attacker, and target death. Check
  that the explicit order never switches to a nearer enemy.
- **Profile transform:** `attack_profile()` resolves compatibility from the
  current target when used, but add a ground-to-air transform test proving an
  incompatible swing is stopped and a compatible second profile is selected.
- **Save during actual chase:** current save coverage verifies direct target
  and cooldown fields, but should save after a real canceled windup while the
  target is moving, then verify target identity, cooldown expiry, and route
  regeneration after load.
- **Large battle cost:** run 100 attackers against 20 moving enemies and record
  bounded route requests and test duration. The current design has no central
  surround solver; that alone does not prove the full movement workload meets
  the spec's performance requirement.
- **Deterministic attack rolls:** `attack-damage.md` already records that rolls
  use process `rand()`. Replace it with an authoritative simulation RNG before
  claiming multiplayer/save-load deterministic combat.

Group-membership fan-out, direct-vs-Attack-Move target policy, Shift queue
identity, replacement orders, Stop, and cooldown deadline persistence already
have dedicated implementation paths or regressions. They should remain in the
regression suite while closing the gaps above.

## Verification Pointers

Relevant code and tests:

- `games/warcraft-3/game/skills/s_attack.c`
- `games/warcraft-3/game/skills/s_move.c`
- `games/warcraft-3/game/g_local.h` (`edict_s.movement`, active target pointers,
  and `unitOrder_t`)
- `games/warcraft-3/game/session/g_save.c` (`edict_fields` and order queue persistence)
- `games/warcraft-3/game/tests/t_combat.c`
- `games/warcraft-3/game/tests/t_attack_facing.c`
- `games/warcraft-3/game/tests/t_movement.c`
- `games/warcraft-3/game/tests/t_order_lifecycle.c`

Run focused Warcraft III tests in both data variants with:

```sh
make test-wc3-engine WC3_PATTERN='wc3_combat.*'
make test-wc3-engine WC3_PATTERN='wc3_attack_facing.*'
make test-wc3-engine WC3_PATTERN='wc3_movement.*'
make test-wc3-engine WC3_PATTERN='wc3_order_lifecycle.*'
```

For completed implementation work, run `make test` as required by
`CONTRIBUTING.md`.

## See Also

- [Attack Damage](attack-damage.md)
- [Pathfinding And Harvest Reachability](pathfinding.md)
- [Naval Movement And Water Pathing](naval-movement.md)
- [Shift Order Queue](order-queue.md)
