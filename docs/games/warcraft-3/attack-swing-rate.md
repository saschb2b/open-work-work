# How often a unit swings

When 1.29.2 starts a unit's next swing, measured with a creep Blademaster whose attack animation outlasts his weapon
cooldown (December 2026, [#874](https://github.com/saschb2b/open-work-work/issues/874)), and how Open Work Work matches
it. The code is `ai_melee`, `attack_swing_again`, `attack_melee_cooldown` and `ai_melee_cooldown` in
`games/warcraft-3/game/skills/s_attack.c`; the damage, cooldown and range rules are in
[attack damage](attack-damage.md).

## The rule

- **A unit facing the same target in reach repeats at its weapon deadline.** Divide cooldown and damage point by
  attack speed. A positive damage point sets a lower bound of 20 ms after the hit. Zero-point weapons keep their
  instant release. A repeat can interrupt backswing. Chasing or ending the order still waits for backswing.
  The [tower probe](tower-defense.md#what-to-measure) measures the two cases separately.
- **The swing counts from its deadline, not from its tick** ([#1702](https://github.com/saschb2b/open-work-work/issues/1702)):
  the next deadline and the damage point carry the part of the tick that had passed, so swings come one cooldown
  apart on average. See [the carried deadline](#the-carried-deadline).
- A level 10 creep Blademaster (`cool1` 1.77, 39 agility at 0.02 a point: a divisor of 1.78) swings every 0.994 s.
  His `HeroBladeMaster.mdx` Attack sequences last 1.133 to 1.167 s.
- An animation shorter than the cooldown ends first: the unit stands in the "stand ready" move until the cooldown
  runs out, as before.
- A shot (missile, artillery) does the same: its sequence plays on after the release and the next shot cuts it
  ([the attack animation after the hit](#the-attack-animation-after-the-hit)).
- **The first swing of an arrow's order starts in the order call** when the unit is in range, faces its target and is
  off cooldown (#1437). A plain Attack or right-click first waits a random part of `ReactionDelay`
  ([attack reaction delay](attack-reaction-delay.md)); a zero draw swings in the call. 1.29.2's arrows fired CHANNEL, which comes with the swing, at 0.00 s after
  `IssueTargetOrder` for the Priestess of the Moon, the Dark Ranger and the Firelord
  (`tools/parity/probes/arrow-spell-events.j`). Open Work Work started it on the next frame, 0.10 s later, so every
  first hit came a frame late. `G_IssueUnitTargetOrder` (`m_unit.c`) calls `S_AttackSwingNow` once the order is the
  unit's current one, which an arrow's swing records; it runs the attack's think (`ai_attack_walk`) at once. A unit
  that must turn, walk or cool down starts on a later tick. Test: `games/warcraft-3/game/tests/t_attack_order_swing.c`.
- **An arrow fires in the order call only within 0.2 rad (11.46 degrees) of its target** (#1539), the gate of every
  swing ([turn before a swing](#turn-before-a-swing)). Before, the call used `AttackHalfAngle` (0.5 rad), so a Naga 12
  to 28 degrees off fired at once. Test: `games/warcraft-3/game/tests/t_arrow_order_turn.c`.

### Arrow orders off their target

`tools/parity/probes/arrow-turn.j`: a Naga Sea Witch (Frost Arrows) and a Priestess of the Moon (Searing Arrows),
facing east, ordered at a paused Footman 250 away. The time is from the order to CHANNEL (seconds; the engine's
corrected by one frame for the [event pass](trigger-events.md#the-event-pass)).

| Off the target | Before | After | 1.29.2 |
|---|---|---|---|
| 0 to 11.37 degrees | 0.00 | 0.00 | 0.00 |
| 11.49 to 28 degrees | 0.00 | 0.00 to 0.045 (the next tick) | 0.035 to 0.06 |
| 35 to 90 degrees | 0.06 to 0.085 | 0.06 to 0.095 | 0.045 to 0.14 |

- Past 11.46 degrees, 1.29.2 fired after about 2.9 degrees of drawn turn (`GetUnitFacing`), on the next movement
  updates; from 35 degrees the wait grows with the angle, the Priestess one update behind the Naga
  ([turn before a swing](#turn-before-a-swing) has the rule).
- A `war3mapMisc.txt` with `AttackHalfAngle=1.0` imported into the map changed none of 1.29.2's times, while the same
  file's `ReactionDelay=0` took effect: the gate does not read the key (#1560).
- `arrow-spell-events.j` first showed this (the Naga at 0.06 s, the other heroes at 0.00). It did not log her facing or
  the angle to her Footman.

### Turn before a swing

`tools/parity/probes/attack-turn-gate.j` (#1560): arrows, which wait no `ReactionDelay`, ordered 30 to 180 degrees off
at six moments through the 0.03 s update; other turn rates through the Naga's object data (`umvr`). Every CHANNEL fell
on a whole update, update N = 1 + ceil((angle - 0.2 rad) / turnRate) counted from the first update after the order,
on all 92 orders (a gate of 0.195 or of 0.205 misses some). The gameplay facing turns `turnRate` an update; the unit
checks before it turns and swings on the update after the one that faced it. `orientInterp` (`uori`) changed nothing.

| turnRate | 30 | 60 | 90 | 120 | 150 | 180 degrees |
|---|---|---|---|---|---|---|
| 0.3 | 3 | 4 | 6 | 8 | 10 | 11 |
| 0.4 | 2 | 4 | 5 | 6 | 8 | 9 |
| 0.6 | 2 | 3 | 4 | 5 | 6 | 6 |
| 0.8 | 2 | 3 | 3 | 4 | 5 | 5 |
| 1.0 | 2 | 2 | 3 | 3 | 4 | 4 |

The engine gates on `ATTACK_FACE_ANGLE` (0.2) and starts the swing on that update (`unit_turn_lag`), or at the end of
the turn's tick when the update falls in the next one (`t_attack_turn_gate.c`). Before, it gated on `AttackHalfAngle`
(0.5) and swung on the update that faced it, one or two updates early. Casts use the same tolerance
([spell cast phases](spell-cast-phases.md)).

The turn counts only the updates after the order's moment, or after its `ReactionDelay` draw ends: `react_end`, which
an arrow's order and a zero draw set to the order's moment (`level.timer_at` for a script timer's order), and which
`attack_turn` passes to `unit_facefrom` and `unit_turn_lag`. Before, a script timer's order inside a tick turned the
attacker on the tick's updates before the order too. The gameplay swing start, backdated inside the tick, matches
1.29.2's update in every case of `t_attack_turn_credit.c` (arrows, melee, melee after a draw, an order at 1040 ms
inside the 1100 ms tick).

Script-visible event times are quantized to the 0.1 s tick: a probe reads the swing at the end of the tick it started
in. Melee with `ReactionDelay=0` in a `war3mapMisc.txt`, so no draw (`attack-reaction-turn.j`, seconds from the order
to the swing, the engine's corrected by one frame; Before is the 0.5 rad gate, Gate the 0.2 rad gate alone):

| Unit, angle | Before | Gate | After | 1.29.2 |
|---|---|---|---|---|
| Footman 30 degrees | 0.053 | 0.053 | 0.053 | 0.050 |
| Footman 60 degrees | 0.048 | 0.048 | 0.115 | 0.075 |
| Footman 90 degrees | 0.043 | 0.043 | 0.110 | 0.110 |
| Footman 120 degrees | 0.038 | 0.138 | 0.172 | 0.135 |
| Footman 150 degrees | 0.133 | 0.133 | 0.167 | 0.170 |
| Footman 180 degrees | 0.162 | 0.162 | 0.162 | 0.165 |
| Footman -90 degrees | 0.057 | 0.057 | 0.123 | 0.110 |
| Forest Troll 45 degrees | 0.027 | 0.047 | 0.080 | 0.060 |
| Forest Troll 90 degrees | 0.042 | 0.042 | 0.142 | 0.095 |
| Forest Troll 135 degrees | 0.137 | 0.137 | 0.192 | 0.170 |
| Forest Troll 180 degrees | 0.165 | 0.165 | 0.188 | 0.195 |
| Forest Troll -90 degrees | 0.060 | 0.060 | 0.127 | 0.110 |

- Mean absolute error 0.045, 0.038, 0.028. Arrows (`attack-turn-gate.j`, Naga and Priestess, 30 to 180 degrees):
  0.039 with the gate alone, 0.028 after.
- The rows still off are the tick's quantization, not the swing: the Footman's 60 degrees (3 updates) and 90 degrees
  (4 updates) swing in the same tick and read 0.115 and 0.110, where 1.29.2 reads 0.075 and 0.110; Footman 120
  degrees reads 0.172 against 0.135, and the Naga's 180 degrees 0.200 against 0.168. Every event a script sees runs on
  the engine's 100 ms frame (#1338).
- A plain Attack with `ReactionDelay=0` swung on the next update in 1.29.2 (0.002 to 0.03 s), never in the call.

## Measured

`tools/parity/probes/ai-cast-wind-walk-after.j`, the life the Blademaster's Footman lost in each of the first six
seconds:

```bash
python3 tools/oww.py parity tools/parity/probes/ai-cast-wind-walk-after.j
```


| | 1 s | 2 s | 3 s | 4 s | 5 s | 6 s |
| --- | --- | --- | --- | --- | --- | --- |
| 1.29.2 | 46 | 54 | 48 | 44 | 37 | 46 |
| Open Work Work before | 48 | 49 | 51 | 0 | 52 | 45 |
| Open Work Work | 53 | 41 | 46 | 48 | 42 | 48 |

Before, a swing ended at its animation's end (the attack move's endfunc, on the tick after the animation's last frame),
so the Blademaster swung every 1.2 s and a second without a hit came every 6 s.

## Tests

`games/warcraft-3/game/tests/t_attack_swing_rate.c`, through the real thinkers: a 1.0 s cooldown under a 1.167 s
animation swings every 1.0 s and hits three times in 3 s. Agility brings it to 0.994 s. A melee swing with a
0.25 s damage point and 0.55 s backswing repeats at its 0.5 s cooldown. A shorter animation stands ready between
swings. `attack_run_windup` also handles a hit and the next deadline falling within one server frame.

The first swing can start on a different tick even when the time from swing to hit agrees.
In `tools/parity/probes/unit-idle-acquire.j` (#2269) the two Sorceresses face Footmen 200 east.
The times below are timer ticks of 0.1 s for acquisition, the attacked event and first positive damage.

| Scene | 1.29.2 | Engine |
| --- | --- | --- |
| Idle | 4, 6, 15 | 2, 3, 12 |
| Slow ordered at tick 10 | 3, 5, reacquire at 25, damage at 37 | 3, 5, reacquire at 25, damage at 36 |

Both idle shots take nine ticks from swing to damage. The probe's historical `first hit` and
`hits` rows count every damage event, including zero. Check the `damage` rows for the source,
positive amount and buff state. Slow interrupts the 0.75 s windup in both engines. In 1.29.2
the event at tick 14 is the Sorceress dealing **zero** with no `Bslo` yet. The Footman has
5000 life immediately before the first positive hit at tick 37. The engine now sends the
same zero before applying Slow, bringing event counts at 3, 6 and 10 s from 0/2/4 to 1/3/5.
The [reaction draw](attack-reaction-delay.md#standing-acquisition) moved the Slow scene's first
swing from tick 4 to 5 and first positive hit from 35 to 36. The idle acquisition phase still
differs. The Archer control now hits at tick 15 versus retail's 12, the Footman at 7 in both.

## The carried deadline

1.29.2 swings exactly one cooldown after the previous swing, off its 0.03 s update grid. The discovery sweep's
`combat-attacks.j` probe, attached to #1702 (21 attacker types, each on a paused 100000-life Footman for 40 s,
`EVENT_PLAYER_UNIT_ATTACKED`) gave:
- every first swing on an update (0.02, 0.05, 0.08 … s after the order);
- every later one a cooldown on, to the millisecond: a Footman 1.350, a Mountain King 1.657/1.656, a Paladin of 13
  Agility (2.0 / 1.26) 1.587/1.588, a Blademaster 1.093/1.092, a Sorceress 1.750.

Open Work Work started each swing on the first 100 ms tick after the deadline and counted the next deadline from
that tick, so every cooldown that is not a multiple of 0.1 s rounded up: a Footman every 1.400 s, a Paladin 1.600, a
Headhunter 2.400.

Now `attack_carry` (`skills/s_attack.c`) gives the swing a lag: the time since its cooldown ran out, when that was
within this tick. It applies to an attacker that faced its target before this tick's turn
(`attack_turn_carry`, from `ai_melee_cooldown`, `ai_ranged_cooldown` and `attack_swing_again`), and to the swing the
animation's end starts (`attack_melee_cooldown`, `attack_ranged_cooldown`). `attack_swing` then backdates the
cooldown deadline and the hit time by it. A shot's rest of cooldown counts from its release time (`attack_hit_time`,
carried) instead of the release tick.

What stays on the tick:
- the swing itself, its `EVENT_PLAYER_UNIT_ATTACKED`, its animation and its hit's `EVENT_UNIT_DAMAGED`;
- the lag never reaches a tick, and a swing held longer (a turn, an autocast) carries nothing;
- backswing after a hit still gates a chase or order completion when the target leaves reach or dies.

The same probe, native, mean gap over 40 s (`build`-local `cadence.py`; the native window ends on ticks, so 0.1 s over
about 25 swings, 0.004, is noise):

| Unit | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| Footman | 1.350 | 1.400 | 1.352 |
| Headhunter | 2.310 | 2.400 | 2.312 |
| Sorceress | 1.750 | 1.800 | 1.750 |
| Infernal | 1.350 | 1.400 | 1.352 |
| Arthas (`Hdgo`) | 1.746 | 1.800 | 1.750 |
| Mountain King | 1.657 | 1.700 | 1.661 |
| Archmage | 1.590 | 1.600 | 1.592 |
| Paladin | 1.587 | 1.600 | 1.592 |
| Pit Lord | 1.486 | 1.500 | 1.489 |
| Blademaster (level 5) | 1.093 | 1.100 | 1.094 |
| Grunt, Ghoul, Knight, Archer, Rifleman, Crypt Fiend | whole ticks | same | same |

The Pit Lord and the Blademaster swing from their animation's end (`attack_move_melee`'s endfunc), which started the
swing with no lag until this carry reached it too. Test: `games/warcraft-3/game/tests/t_attack_cooldown_carry.c`
(deadlines exactly a cooldown apart, swings on ticks, mean within 0.005 s, for a Footman, an Agility cooldown and a
missile). `t_attack_cooldown_order.c` and `t_attack_stop_cancel.c` now expect 1.29.2's 1350 ms between a swing and
the one after a re-order, where they read 1400.

### A swing that starts at the animation's end

`M_MoveFrame` calls the attack move's endfunc when the sequence ends, and a ready weapon starts the next swing there. The
same frame then runs the new move's think, which counts a whole tick off the windup. So the hit came 0.1 s early
([#3288](https://github.com/saschb2b/open-work-work/issues/3288)), and a windup of one tick hit on the swing's own frame,
where scripts heard `EVENT_UNIT_DAMAGED` before `EVENT_PLAYER_UNIT_ATTACKED`. `attack_end_animation` gives the tick back.
In the `agiup` case of `running-cooldown.j` the swing is at 0.947 s and its hit at 1.050 s in 1.29.2. Ours were both at
1.0 s, the hit first, and are now at 1.0 and 1.1 s. It takes a sequence that ends on the frame the weapon is ready, melee or
ranged. Test: `games/warcraft-3/game/tests/t_attack_end_swing.c`.

## A rate that changes during a swing

**What is left of a running cooldown, of a windup whose hit is still to come and of a backswing lasts
`old rate / new rate` times as long from the moment the rate changes.** The rate is the attack speed (agility, buffs, items, auras, research) or, for
an Orc Burrow, one more than the Peons aboard. Before
([#3280](https://github.com/saschb2b/open-work-work/issues/3280)), the rate was read only when a swing began, so the
first swing after a change came at the old time.

`tools/parity/probes/running-cooldown.j` (December 2026): a Mountain King (`cool1` 2.22, `dmgpt1` 0.35, 20 agility: 1.4
times the speed, 1.586 s and 0.25 s) swings at a paused Footman, or a Burrow (`cool1` 4.0) shoots at one. Times are in
seconds since the swing that the change falls into. Ours start on a 0.1 s tick.

| Change | At | Factor | Next swing, 1.29.2 | Before | Now |
| --- | --- | --- | --- | --- | --- |
| agility 20 to 120 | 0.5 | 1.4 / 3.4 | 0.947 | 1.6 | 1.0 |
| agility 120 to 20 | 0.3 | 3.4 / 1.4 | 1.157 | 0.7 | 1.1 |
| agility 20 to 120 before the hit | 0.1 | 1.4 / 3.4 | 0.712, the hit at 0.162 | 1.6, 0.3 | 0.8, 0.2 |
| Bloodlust, +0.4 | 1.1 | 1.4 / 1.8 | 1.478 | 1.6 | 1.5 |
| Gloves of Haste, +0.15 | 0.5 | 1.4 / 1.55 | 1.481 | 1.6 | 1.5 |
| second Peon boards | 0.744, ours 0.9 | 2 / 3 | 1.581 | 2.0 | 1.7 |
| second and third Peon board | 0.523 and 0.793, ours 0.6 and 0.9 | 2 / 3, 3 / 4 | 1.329 | 2.0 | 1.4 |
| one of two Peons is removed | 0.5 | 3 / 2 | 1.750 | not run | 1.7 |
| `BlzSetUnitAttackCooldown` to 1.0 or 4.0 | 0.5 | none | 1.586 | 1.6 | 1.6 |

The backswing is in `tools/parity/probes/running-backswing.j`: the Footman is put 500 away after the hit, and the hero's
first step shows when his backswing (`backSw1` 0.65) is over. Our walks start about 0.15 s later than 1.29.2's anyway,
as the hit and the walk fall on ticks.

| Agility | First step, 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| 20 | 0.73 | 0.91 | 0.91 |
| 120 | 0.32 | 0.41 | 0.41 |
| 20 to 120 at 0.3 s, after the hit | 0.49 | 0.61 | 0.61 |
| 120 to 20 at 0.15 s, after the hit | 0.53 | 0.41 | 0.61 |

In the third row our hit falls on the tick of the change itself, so its backswing already began at the new rate before.
The test puts the change after the hit.

- A new weapon cooldown from `BlzSetUnitAttackCooldown` counts from the next swing on. It is not a rate.
- `S_AttackRateChanged` (`skills/s_attack.c`) compares the rate with the one the running times were set for
  (`unitState_t.attack_rate`, saved) and rescales them, with the `wait` of the attack's move.
  `G_RecomputeHeroStats` (agility) and the timed-buff helpers call it at the moment of the change, inside a frame too
  (`level.timer_at`). `G_RunEntity` calls it once a frame for the rest: items, auras, research and buffs that end.
- `cargo_update_burrow_attacks` calls `S_AttackCooldownScaled` with the Burrow's factor. The probe's `unload` case is
  about another gap ([Orc Burrows](orc-burrows.md#cargo-and-attack-timing)).

Test: `games/warcraft-3/game/tests/t_running_cooldown.c`.

## Whole ticks

A swing's damage point and its recovery are `wait`s in float seconds, counted down once per 100 ms tick by
`unit_waittick` (`games/warcraft-3/game/units/g_ai.c`, through `unit_runwait` and `attack_cooldown_elapsed`). It compares
what is left in whole milliseconds, so a wait runs out on tick `ceil(wait / 0.1)`: a 0.3 s damage point on the third,
0.33 s on the fourth. Before ([#923](https://github.com/saschb2b/open-work-work/issues/923)) it compared floats, and
`0.3f - 0.1f - 0.1f` is still above `0.1f`: the hit landed on the fourth tick, a 0.6 s recovery took seven, and a
missile weapon of 1.0 s cooldown shot every 1.1 s. With a 0.4 s animation the hit due at 0.3 s came after the
animation's end and was lost.

`tools/parity/probes/attack-tick-wait.j` (December 2026) times swings (`EVENT_PLAYER_UNIT_ATTACKED`) and hits
(`EVENT_UNIT_DAMAGED`) of a Forest Troll (`nftr`: missile, Cool1 1.6, dmgpt1 0.3) and a Grunt (`ogru`: Cool1 1.6,
dmgpt1 0.33) on a paused Footman 128 away, in hundredths of a second:

| | 1.29.2 | Before | Now |
| --- | --- | --- | --- |
| Troll, swing to swing | 1.60 | 1.60 | 1.60 |
| Troll, swing to hit | 0.41 | 0.50 to 0.60 | 0.40 to 0.50 |
| Grunt, swing to swing | 1.60 | 1.60 | 1.60 |
| Grunt, swing to hit | 0.33 | 0.40 | 0.40 |

1.29.2 times both on a finer clock than our tick: its first swing came 0.08 and 0.15 s after the order. The Troll's
1.2 s recovery happened to count down exactly, so its cadence was right before; its release was a tick late.
`games/warcraft-3/game/tests/t_attack_tick_wait.c` asserts the hit on the third tick, a missile shot every tenth, and
a short swing waiting out its recovery in six ticks.

## After the last hit

**When the target dies or is removed during the backswing of a hit, the attacker keeps its attack order and stands
out that backswing; then the order ends.** The order's end is what moves the unit on: it goes to its next queued
order, resumes an attack-move or patrol, returns to a creep camp, walks back to a computer player's guard home, or
stands and acquires the next target at its scan phase ([acquisition timing](neutral-creep-guard.md#acquisition-timing)).
A fight the unit took on by itself goes on with the next enemy at once, or with [the way back](guard-position.md).
A new order given during the held backswing takes over at once. An [automatically firing tower](tower-defense.md)
can take a new target after the kill without waiting for another idle scan.

Measured with the homing kit's `fightkill` and `fightkill2` scenes (December 2026, `build/probe/run.py`, a Footman of
`backSw1` 0.5 ordered onto a paused Footman one hit from death):

| Scene | Killing hit | Order ended |
| --- | --- | --- |
| player 0's Footman | 3.297 | 3.703 to 3.805 (`attack` until then) |
| Neutral Hostile Footman | 3.344 | 3.844: 851974, then `attack` back to its camp |
| attack-move past the target | 3.227 | moving again at 3.805 |
| computer's Footman | 2.109 | 2.609: 851974 and the move home |
| Rifleman (`backSw1` 0.7), shot at 2.047 | 2.047 | 2.742 to 2.805 |
| hit at 3.344, target removed at 3.406 | 3.344 | 3.805 to 3.906 |
| next enemy 150 away | 3.203 | 3.703; that enemy attacked at 4.055 |
| `move` given 0.15 s after the kill | 3.352 | moving at once |

The engine sets `attack_backswing_end_time` at the hit (`damage_target`, `throw_missile`). On a kill,
`T_DamageInternal` leaves the order alone while `attack_holds_backswing` holds. `attack_stop_if_target_invalid`
returns true without ending the order until the backswing has run out, then calls `attack_finish_after_combat`. A
missile that lands after its backswing ended still ends the order on the frame of the kill. Before
([#1006](https://github.com/saschb2b/open-work-work/issues/1006)), the order ended on the killing frame. Every unit
moved on 0.5 s early, so a computer's unit walked home at 2.300 instead of 2.656. Tests:
`games/warcraft-3/game/tests/t_attack_kill_backswing.c`.

**A computer's direct attack on a dead unit issues 851974 at the attack completion.** In a seated 1.29.2 probe, a
computer Footman's target died at 0.890 s and its immediate order fired at 1.390 s. Both player-unit and unit order
triggers read 851974 as current. A target killed by script during the Footman's backswing also gave the event at
completion. A nearby unrelated death, human attacks, and a replacement move given by the victim's death trigger
gave no such order. `attack_stop_if_target_invalid` verifies the same direct order and target lifetime at its
existing completion check. The unit keeps any new order issued by the completion callback.

Outside backswing, the seated probe's scripted kill at 1.450 s delivered 851974 **before** the death callback.
Waiting for the next attack update delivered it at 1.500 s. When `G_RunJassUnitDeathEventsNow` finds the actual
death pair, `S_AttackScriptDeath` queues all matching direct attackers in reach and raises their events ahead of that pair.
Queue the whole group first because a listener can issue a move and drain the queue recursively. The unit-scoped
event retires an unchanged attack. A unit still in backswing waits for its own completion check.
`t_script_attack_loss.c` exercises both paths together. An attacker still out of reach walks on to the body
instead, and a computer's unit without an AI script then attacks back to where it was made
([a lost target](attack-target-lost.md), [#1737](https://github.com/saschb2b/open-work-work/issues/1737)).
[Captain target loss](player-ai-captain-measured.md#order-events) has a separate death-frame response. Do not copy it
to direct chasers.

## The attack animation after the hit

In the Devour scene of `tools/parity/probes/unit-dispel.j` (#2309), log
`EVENT_PLAYER_UNIT_ATTACKED` on `ud_s[4]` with `GetAttacker()`, and sample its life and
`ud_d[4]` mana every 0.5 s. The Destroyer starts four swings before 5.5 s in both engines.
Its 1.35 s cooldown expires inside its 1.667 s sequence. Reusing the frame on the second swing
ended the sequence at 2.0 s, before the 2.223 s release deadline. The fourth shot failed the
same way. `attack_start_swing` restarts the selected sequence for both ranged and melee attacks
before applying cooldown carry. Four 25-mana charges now leave 883.8 mana versus retail's 883.5.

Control on Lost Temple with a paused Water Elemental 350 east and 1000 starting mana, sampled
at 5.5 s. Both engines kept acquisition 500 after `SetUnitAcquireRange(u, 0)` and started four
attacks at 0.4, 1.8, 3.1 and 4.5 s. Setting 51 prevented all attacks. With that same 51 and an
explicit attack order both started four attacks, 1.3 to 1.4 s apart. First acquisition with
the untouched default varied between engines, so count releases separately from impacts.

The full scene still differs. Log `GetUnitCurrentOrder(ud_cast[32])` beside life and also
record the target of attacks by `ud_cast[38]`. Retail's Priest had order 852063 (Heal) at
2.5 s when the summon had 361 life, then 386 at 3.0 s. The [computer Priest](autocast.md)
now heals here too, bringing native life at 5.5 s from 166 to 196 versus 209 in 1.29.2.
With the idle reaction draw the Necromancer attacks the Footman at 0.6 s, then the summon at
2.4 and 4.2 s after Cripple. The summon has 205 life at 5.5 s. Retail's Necromancer attacked
a Footman at 0.5, 2.2 and 4.0 s. Only the Destroyer attacked the summon. Compare the probe's
`devour swing` rows as well as life and the Priest's and Necromancer's current orders every 0.5 s.

**An attacker plays its whole attack sequence after the hit or the shot, past `dmgpt` + `backSw`, until the
sequence's own end, then stands ready until the next swing.** In 1.29.2 the next swing at the weapon deadline,
a stop or any new order can interrupt it immediately. A chase of a target that left the weapon's range waits for
the backswing. The sequence plays at its own speed. The effect of an attack-speed bonus on the animation is unmeasured.

Measured with `tools/parity/probes/attack-animation-tail.j` (December 2026): the probe spliced into Lost Temple
(`oww_parity.prepare`), run with `tools/oww.py retail MAP --result attackanimtail.txt --fullscreen --size 800x600
--video F.mkv --video-fps 60`, and the recording stepped at 10 frames a second around the attacker
(`ffmpeg -ss T -i F.mkv -vf "fps=10,crop=240:160:200:130,tile=6x5"`). Each attacker shot or swung at a paused Footman:

| Attacker | Sequence | `dmgpt1` + `backSw1` | Swing period | What 1.29.2 drew |
| --- | --- | --- | --- | --- |
| Forest Troll (`nftr`, missile) | Attack - 1, 1.5 s | 0.3 + 0.3 | 1.60 s | the spear left 0.3 s in; the arm rose again and the Troll crouched until about 1.4 s, stood ready about 0.2 s |
| Firelord (`Nfir`, missile) | Attack, 1.167 s | 0.5 + 0.54 | 1.285 s (agility) | the arm came back after the lava ball; the sequence's last 0.13 s, past the backswing, looks like the ready pose at 10 pictures a second |
| Goblin Alchemist (`Nalc`, normal) | attack one, 1.333 s | 0.35 + 0.65 | 2.083 s (agility) | the same: the tail past the backswing (0.33 s) is a settling into the ready pose |
| Forest Troll, `stop` 0.15 s after the shot | | | | standing on the next picture (0.1 s) |
| Forest Troll, `move` 0.15 s after the shot | | | | turning on the next picture, walking 0.2 s later |

Open Work Work's melee swing already ran to its sequence's end (the attack move's endfunc,
`attack_melee_cooldown`). A shot entered its "stand ready" recovery at the release (`throw_missile`), so the Firelord's
throw was cut right after the lava ball left. Now a shot stays in the attack move ("attack range") like a swing:
`ai_ranged` gives the autocast turn and starts the next shot through `attack_swing_again` when the weapon is ready,
cutting a sequence longer than the cooldown. The sequence's end
(`attack_ranged_cooldown`) enters recovery. A model without a finite attack sequence still enters recovery at the
release. Test: `games/warcraft-3/game/tests/t_attack_animation_tail.c`.

## Not matched yet

- **Swings start on a tick.** Their deadlines carry the remainder ([the carried deadline](#the-carried-deadline)), so
  the cadence is 1.29.2's on average; each swing and its events still fall on a 100 ms tick.
- **Damage points round up to a tick**: a Grunt's 0.33 s hit lands at 0.4 s, 1.29.2's at 0.33 s
  ([whole ticks](#whole-ticks)).
- **Whether an attack-speed bonus speeds the attack sequence up** is not measured; Open Work Work plays it at its own
  speed, cut by the next swing.
