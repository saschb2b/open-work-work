# Neutral Creep Sleep

`skills/s_creep_sleep.c` owns Warcraft III's **natural neutral-creep sleep** through
`CAbilityCreepSleep`, registered as `ACsp` with `AB_PASSIVE | AB_INNATE`.
The TFT registry (`games/warcraft-3/tft-ability-classes.txt`) identifies its parent
as `Asla` / `CAbilitySleepAlways`. The concrete procedure delegates shared wake,
interruption, removal, and acquisition messages directly to that parent procedure.
Dreadlord Sleep (`AUsl` / `BUsl`) continues to use the independent timed-status system. Its target carries `BUsl`
for Dur and, for DataA (2 s), its BuffID's second buff `BUsp` ("SleepPause"), during which it takes no damage; both
it and a night-sleeping creep answer `IsUnitType(u, UNIT_TYPE_SLEEPING)` true (`tools/parity/probes/sleep-spell.j`,
#2156; the grace was `BUst` before). A hit after the grace wakes it.

## Ability ownership

`AB_INNATE` marks unit-data behaviors which receive lifecycle messages without
requiring an explicit ability-list or command-card slot. `InitAbilities` builds
concrete `abilityitem_t` entries once; `S_UnitAbilityEvent` sends each procedure
its rawcode and registry row through `abilityCall_t`.

| Entry point | Message | Ability-owned decision |
|---|---|---|
| `SP_SpawnUnit` (including type rebind) | `A_UNIT_INIT` | Seed mutable eligibility from `UnitData.canSleep` |
| `ai_stand`, before neutral-owner early return | `A_IDLE` | Enter sleep if eligible at night |
| `unit_setmove`, before replacing a distinct move | `A_MOVE_LEAVE` | Clear sleep state and remove overhead effects |
| Positive post-mitigation `T_Damage` | `A_DAMAGED` | Wake before combat response |
| `G_FreeEdict`, before clearing the edict | `A_UNIT_REMOVE` | Destroy owned effects before slot reuse |
| AI target filter | `A_NO_ACQUIRE` | Suppress automatic targeting while asleep |

Notifications visit every registered innate owner. Idle/acquisition queries stop
when an owner returns true. The private sleep move carries `CAbilityCreepSleep`
as its procedure and owns the dawn-check think callback. Natural-sleep rules now
live in the ability rather than AI, spawn, or damage dispatch. `UnitAddSleep` and `UnitWakeUp` resolve
`ACsp` through the registry and send `A_ENABLE`/`A_DISABLE` and `A_CANCEL` respectively.
The read-only JASS queries stay in the same ability module.

The original `g_creep_sleep.c` implementation (commit `98d73350`) bypassed the
registry. Its removal path left a live overhead effect after `G_FreeEdict`; the
refactor reproduces that failure in the effect lifecycle test and fixes it through
`A_UNIT_REMOVE`.

## Authoritative data

`UnitData.canSleep` (`usle`) is already parsed from Warcraft unit data and is the
authored default for whether a unit may use natural night sleep.  Runtime spawn
initialization copies that value into the unit's `sleep_t` component (`G_GetSleep(unit)->can_sleep`); `UnitAddSleep`
may then change the runtime value for neutral units without mutating the shared
SLK row.

Asset inspection of the retail data supplied for this work confirms that the
Ogre family (`noga`, `nogl`, `nogm`, `nogn`, `nomg`) has `canSleep = 1`, and the
corresponding Ogre MDX models contain a looping `Sleep` sequence.  The runtime
therefore requests the model's authored `Sleep` animation instead of treating
natural sleep as stun or freezing a `Stand` frame.

Warcraft also authors the yellow sleeping `Zzz` through the hidden `Creep Sleep`
ability (`ACsp`) TARGET presentation. Retail/modding references identify its
model as `Abilities\Spells\Other\CreepSleep\CreepSleepTarget.mdl`/`.mdx` and
attach it to the sleeping unit's `overhead` point. Open Work Work first resolves
`ACsp` through the existing ability-effect data path so map/test overrides remain
authoritative. Some retail data sets do not expose a `TargetArt` entry for this
hidden ability through the loaded `*AbilityFunc.txt` metadata; when that lookup
is empty, natural creep sleep falls back specifically to the canonical retail
`Abilities\Spells\Other\CreepSleep\CreepSleepTarget.mdx` model.

TODO: The current overlay animation renders blue, but the retail `Zzz` sleep
presentation should render yellow. Trace the authoritative material/team-colour
data before changing the effect asset or renderer path.

## Runtime contract

Natural automatic sleep currently applies only to `PLAYER_NEUTRAL_AGGRESSIVE`.
An eligible creep enters sleep when it is idle at night and all of these are
true:

- the unit is alive;
- its mutable `can_sleep` flag is true;
- it is not currently affecting combat;
- no enemy it could attack stands within its acquisition range;
- `PLAYER_STATE_NO_CREEP_SLEEP` (playerstate 25) is zero for Neutral Hostile.

### When a creep falls asleep

`tools/parity/probes/creep-sleep-enemy.j` makes a Forest Troll Berserker (`nftb`, acquisition 500) at (0, 0) on a
flat map at 0:00. A paused Peasant of Player 0 stands `dist` east of it, made just before the troll or `appear`
seconds after it. Run it with `tools/oww.py retail MAP --result creep-sleep.txt` ([#1328](https://github.com/saschb2b/open-work-work/issues/1328)):

| Scene | 1.29.2 | Open Work Work before |
| --- | --- | --- |
| No Peasant | asleep at once (`UnitIsSleeping` 1 right after `CreateUnit`) | asleep at 0.2 s |
| Peasant made first, 140 or 450 away | awake, first hit at 0.9 s; asleep 0.2 s after the kill at 15.3 s | asleep at 0.2 s, never attacks |
| Peasant made first, 600 away | asleep at once | asleep at 0.2 s |
| Peasant made after the troll, 140 away, at 0 s or 8 s | asleep, never attacks | asleep at 0.2 s, never attacks |
| No Peasant, clock set to 17.8 | asleep at 4.3 s, as the clock passes 18:00 | asleep at 4.2 s |

So the creep checks for an enemy only as it falls asleep. One that is already asleep does not wake for an enemy that
appears beside it later. `creep_sleep_enter()` now refuses sleep while `G_FindNearestEnemy()` finds an enemy within
the acquisition range, and the idle scan in `ai_stand` then takes it on: with the Peasant made first, 140 or 450
away, ours hits at 0.9 and 1.1 s and sleeps after the kill, and at 600 it sleeps. `wc3_creep_sleep_enemy` in
`t_creep_sleep_enemy.c` covers those rows.

### Asleep inside CreateUnit, awake inside the clock change

1.29.2's creep is asleep when `CreateUnit` returns. Ours fell asleep on its first idle think, 0.2 s later, so a
Peasant made in the same instant just after the troll was attacked here and left alone in 1.29.2
([#1406](https://github.com/saschb2b/open-work-work/issues/1406)). The obvious fix also puts a melee map's camps to
sleep as `main()` makes them, at 0:00, before the melee setup's `MeleeStartingVisibility` sets 8:00.
`tools/parity/probes/creep-sleep-init.j`, spliced into (4)LostTemple, counts Neutral Hostile's sleeping units at the
end of `main()`, right after the melee setup (`melee = 1`), and every 0.1 s after. With `melee = 0` it leaves the
clock at 0:00. Run it with `tools/oww.py retail MAP --result creep-sleep-init.txt`:

| Moment | 1.29.2 | Open Work Work before | Open Work Work now |
| --- | --- | --- | --- |
| End of `main()`, 0:00 | 91 of 101 asleep, and a troll made there by `CreateUnit` | none | 91 of 101, and the troll |
| Right after the melee setup | none asleep; the clock reads 8.000 | none; the clock reads 0.000 | none; the clock reads 8.000 |
| From 0.1 s, `melee = 0` | 91 asleep | 91 asleep from 0.2 s | 91 asleep |

So 1.29.2's camps do sleep inside `main()`, and the setup's `SetFloatGameState` wakes them inside the call.
`unit_create` now runs `G_UnitSleepIfNight()` once the new unit stands. It goes through `creep_sleep_enter()`, so
an enemy already in acquisition range still keeps the creep awake. `G_SetTimeOfDay()` reads the new value back at
once (`G_GetTimeOfDay()`), and `G_WakeCreepsIfDay()` wakes every sleeper when that value is day. The clock itself,
its time-of-day events and its published phase still move at the next `G_UpdateTimeOfDay()`, and a false clock still
takes the value on its next tick. Creation is the only new place a creep falls asleep: waking stands the creep, and a
sleep in the stand hook (`A_UNIT_STAND`) put it straight back to sleep. `wc3_creep_sleep_create` in
`t_creep_sleep_create.c` replays both through `unit_create`, `G_SetTimeOfDay` and `G_RunEntities`.

In Lost Temple's midnight camp (`shore-attack.j`), the golem's first swing and hit stay at 4.0 and 4.3 s. The
trolls' first swing moves from 2.3 to 2.4 s (1.29.2: 1.85 s). The trolls wake when the golem acquires the Peasant
and alerts its camp, on the golem's frame of the 0.5 s scan cycle, and that frame is hashed from its entity number
([acquisition timing](neutral-creep-guard.md#acquisition-timing)). The sleep overlays now made inside `main()` shift
the camp's entity numbers, and with them that frame.

Still different: right after the melee setup, 1.29.2 still lists the 8 units `MeleeClearExcessUnits` removed (101
units) and drops them by the 0 s timer. Ours drops them at once (93).

### Script orders while asleep

`tools/parity/probes/script-creep-sleep.j` checks Neutral Hostile Kobold Geomancers on TFT Lost Temple (#2255).
Both engines put the Geomancers to sleep inside `CreateUnit` at midnight. In retail the sleeping Geomancers refused
Slow at near and far Footmen, disabling Slow autocast, a point Move, and a targeted Attack. A scripted Stop
returned true and left its Geomancer asleep with no active order. Slow worked after `UnitWakeUp` and for a
Geomancer created at noon. Open Work Work applies this policy in the three ById dispatchers shared by the string
and numeric order natives. `t_creep_sleep_script_orders.c` exercises creation, delayed orders, Stop, and wake.

## JASS natives

The following natives now consume the natural-sleep state:

- `UnitAddSleep(unit, boolean)` changes neutral-unit night-sleep eligibility;
- `UnitCanSleep(unit)` reports that mutable neutral-unit eligibility;
- `UnitIsSleeping(unit)` reports **natural creep sleep only**;
- `UnitWakeUp(unit)` wakes **natural creep sleep only**;
- `UnitCanSleepPerm(unit)` reports whether the unit currently owns the authored
  `Sleep Always` ability (`Asla`).

`UnitIsSleeping` and `UnitWakeUp` intentionally do not inspect or remove the
Dreadlord Sleep buff (`BUsl`).  Spell sleep still wakes from damage through its
existing timed-status cleanup, and the camp notices (call for help, sale, construction) leave a creep under it
asleep and without an order.

In `tools/parity/probes/sleep-spell.j` (#2198), the hit at 4.00 s leaves the Footman at 411 life with both
`BUsl` and `UNIT_TYPE_SLEEPING` still set. Both clear by the 4.05 s sample in 1.29.2 and the engine.
Damage shortens the status deadline to the next simulation update. A timer can run before the expired slot
is swept, so the level query checks that deadline too.

The Footman damages the Dreadlord five times by 10 s in both games. Its first reply lands at
4.55 s in 1.29.2 and 4.30 s here. The Attack point event (851983) in retail goes to the Footman's
actual spawn point (-1552, -1744), 113 units north of where it wakes. The engine Footman moves
only 26 units before Sleep, so it fights without a return order. See #2336 for movement before a cast.

`sleep-return.j` controls that displacement. With no AI script, a computer's Footman 81 units
from its spawn fights in place. At 82 and 83 it issues Attack back to spawn. Removing the guard
before Sleep gives no order at 84 or 85. On `BUsl` expiry, `CAbilitySleep` asks `G_BotWakeGuard`
to resume that guard only if its last order is still 851974. The existing spawn-return list
handles arrival. The distance was measured on Footmen only. Retail fires the point event after
the tick 40 hit callback. Here the sweep follows the tick 41 timer, so tick 42 reads Attack
in both games. Tests in `t_spell_combat_orders.c`
check the point event, current order and damage to the attacker separately.

Nobody attacks a unit under spell sleep (`WC3_STATUS_STATE_SLEEPING`) unless ordered to (#1384). When Sleep lands,
`S_AttackDropTarget` ends every attack under way on its victim, ordered or acquired; afterwards
`S_AttackCanAutoAcquire` refuses the sleeper, so idle, patrolling and attack-moving units leave it alone. An Attack
ordered after the Sleep is carried out once the 2 s invulnerable grace (`DataA`) is over, and its blow wakes the
victim. Measured with `build/retail/sleep.j` and `sleep3.j`: a level 10 Dreadlord and Footmen of its own left a slept
Neutral Hostile Footman 250 away untouched for the 13 s logged, whether idle, ordered to attack it before the Sleep
or already fighting it. The engine kept those attacks through the grace and acquired the sleeper after it.
Regression: `t_sleep_not_acquired.c`.

`UnitAddSleepPerm` remains conservative.  Warcraft's editor metadata ties this
native to `Sleep Always` (`Asla`), whose `Sleep Once` and `Allow On Any Player
Slot` activation fields still need an authoritative behavioral contract. Aliasing
it to ordinary night sleep would make those semantics wrong, so the native stays
a placeholder. `CAbilitySleepAlways` currently supplies shared exit behavior to
`ACsp`; `Asla` remains unregistered until its activation rules are implemented.

## Player-wide creep sleep switch

Warcraft's `EnableCreepSleepBJ` writes
`PLAYER_STATE_NO_CREEP_SLEEP` on `PLAYER_NEUTRAL_AGGRESSIVE`. Natural sleep reads
that player's `jass.no_creep_sleep` before an idle hostile creep can enter sleep.
`G_PlayerStateSlot` maps state 25 there for every player. The HUD writes the
cursor model to `ps.stats[25]` each frame for connected players, which hid the
collision in tests that only exercised Neutral Hostile.

The Blizzard.j disable path also explicitly wakes Neutral Hostile units after
setting the state.  That wake-all behavior is supplied by the script's
`WakePlayerUnits` loop and `UnitWakeUp`; changing the playerstate alone only
prevents new natural sleep.

## Save/load

The mutable natural-sleep fields live in the `sleep_t` component, persisted in the
typed pool section with the unit's entity index (format 109; see
[pooled entity state](pooled-entity-state.md#optional-components)). Save format
version 15 originally added them to the raw edict.  `currentmove` already uses the existing `F_MMOVE`
relocation contract, so a unit saved while using the static creep-sleep move can
restore that move without serializing an address. This ownership refactor changes
neither the edict layout nor its field schema; saves use the existing same-build
move relocation contract. The round-trip test verifies that Stop after loading
clears sleep and destroys its restored overhead effect.

## Deliberately unresolved

The patch does **not** guess the following retail details:

- the exact guard/camp association and radius used for propagation. A hit on one creep wakes the sleeping creeps
  of its camp through the camp's call for help (`G_CreepGuardCallForHelp` → `creep_guard_provoke` in `g_ai.c`,
  within `CreepCallForHelp`), and a sale or a building started beside a camp wakes it the same way
  ([neutral creep guard](neutral-creep-guard.md)); the radius and the camp grouping are the engine's;
- wake behavior caused by using a guarded neutral building other than a sale (`NeutralUseNotifyRadius`, 900,
  has no consumer named in the data);
- `ACsp`-owned audio details such as the exact snore/loop sound lifecycle;
- `Sleep Always` (`Asla`) state transitions and `UnitAddSleepPerm`.

Those should be implemented only after the corresponding retail data or
behavioral contract is traced.  In particular, a guessed proximity radius would
make campaign/melee camp behavior less reliable than leaving propagation as a
known gap.

## Verification

Focused in-engine coverage is under `wc3_unit`, `wc3_combat`, `wc3_effects`,
and the `wc3_save` round trip.
After building the test binary, useful filters are:

```bash
make openwarcraft3-tests test-assets
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_unit.*'
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_effects.*'
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_combat.*'
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test 'wc3_save.*'
python3 tools/wc3_ability_class_audit.py --format=coverage
```

For a retail-data manual check, use a map with one of the Ogre rows above,
advance the authoritative clock across dusk/dawn, and verify that the model
enters/leaves its `Sleep` sequence, the `ACsp` `Zzz` TARGET effect appears over
the sleeper and disappears on wake, and direct damage wakes it.

## See also

- [Ability ownership](ability-implementation.md#ability-owned-orders-and-persistent-behavior)
- [Time of Day](time-of-day.md)
- [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md)
- [Attack and Damage](attack-damage.md)
- [Ability, Buff, And Item Presentation Effects](ability-and-item-effects.md)
- [Save / Load](save-load.md)
