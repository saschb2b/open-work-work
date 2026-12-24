# Attack reaction delay

An Attack order on a unit does nothing for a random moment before it walks, turns or swings (#1511), and so does a unit
that takes an enemy on by itself ([below](#taking-an-enemy-on)).
`Units\MiscData.txt` sets `ReactionDelay=0.25`, commented "max random reaction delay (seconds)"; the game reads it
into `game.constants.reactionDelay` (`g_main.c`).

## In the engine

- `S_OrderAttack` and `attack_take_up` (`S_AttackTakeUp`, `S_AttackCalled`, `attack_answer_hit`) share `attack_react` in
  `skills/s_attack.c`. It draws `G_Rand() % (ReactionDelay ms + 1)` and stores
  `unitOrders_t.react_end` = the order's moment + the draw. The moment is `level.timer_at` when a script timer's
  callback gave the order or dealt the hit (`g_timer.c` sets it around each expiry), else `level.time`. An idle
  scan always uses `level.time`, including a new scan at the end of a spell.
- While `react_end` is ahead, the unit stands in `attack_move_react` (the stand pose, the Attack ability's proc).
  A chase, and an idle shooter's shot, also use this move for a zero draw until the first movement update.
- The tick in which the wait ends counts from the first movement update after it: the swing (`attack_walk_tick`), the
  turn (`unit_facefrom`, #1560) and the walk (`move_chase_start`). An ordered chase used to begin with a whole step.
- For explicit orders a zero draw, or one that ends within the order's tick, leaves the unit in `attack_move_walk`, and
  `S_AttackSwingNow` swings in the order call as before.
- No draw when `ReactionDelay` is 0 (the test fixture has no MiscData), so seeded tests keep their random stream.
  In a game every Attack order on a unit takes one `G_Rand` value.

| Order | Waits | Measured |
|---|---|---|
| `attack` on a unit (script, and the player's Attack command through the same order) | yes | `attack-reaction-turn.j`, `attack-reaction-repeat.j`, `attack-reaction-chase.j` |
| `smart` (right-click) on an enemy unit | yes | `attack-reaction-repeat.j` with `smart` |
| An arrow's one-shot order (`flamingarrowstarg`, `blackarrow`, ...) | no | `arrow-spell-events.j`: CHANNEL at 0.00 s |
| `attack` or `smart` on a destructable | no | not measured |
| An enemy a unit without a fight takes on: its own look, on Hold Position, patrol, follow and a player's attack-move too, a hit or a friend's call | yes | `idle-clock.j`, `chase-start.j` |
| The same on the attack-move of a computer's or a Neutral Hostile unit | no | `chase-start.j` (walk) |
| A unit in a fight that turns to another enemy | no | the program (`0xb1c9b0`) |

### Taking an enemy on

Every enemy a unit takes on by itself goes through `0xb1c9b0` in 1.29.2. Unless the unit's state (`+0x3a0`) is 1, it stands
first for a random part of `ReactionDelay` (sub-order `d0163`), then walks, turns or swings. State 1 is a fight it has
already taken up, and an attack-move of a unit with a computer's mind (`0xb222a7`; Neutral Hostile has one, `0x47e510`). A
player's attack-move, a patrol and a follow are state 7, a standing unit is 0, so these wait.

`chase-start.j` has an enemy out of reach in five ways and polls every 0.01 s. Times are seconds from the acquired event, or
the order, to the first step, seven units each:

| Taken on by | 1.29.2, player | 1.29.2, computer | Before | Now |
|---|---|---|---|---|
| its own look | 0.04 to 0.29, mean 0.17 | 0.04 to 0.28, mean 0.17 | the same wait | |
| its look on an attack-move | 0.09 to 0.26, mean 0.16 | 0.02 to 0.04 | the tick lost, then a walk | the wait; a computer's goes on in the same tick |
| an `Attack` order | 0.04 to 0.28, mean 0.12 | 0.01 to 0.16, mean 0.07 | the wait, then a whole step | the wait, then what the tick has left |
| a hit | 0.05 to 0.23, mean 0.16 | 0.05 to 0.23, mean 0.15 | none | the wait |

A script's timer runs before the units of its tick, so it reads our positions as of the tick before, up to 0.1 s (27 units
of a Footman) old. 0.5 s after they were hit 1.29.2's Footmen had walked 96 on average and ours read 84, which is 111 by
then. The same reading makes `taunt-reach-2.j` show a taunted Footman at 480 where 1.29.2 shows 461 after 0.1 s (#2319): no
order can have moved it by the tick the script reads.

```sh
python3 tools/oww.py parity chase-start --ensure --timeout 300 --stock "$PWD/build/duel.w3x" \
  --import Scripts/target-choice-computer.ai=tools/parity/probes/target-choice-computer.ai
```

The map is the one of [target choice](target-choice.md). Test: `t_attack_take_up.c`. A unit whose better target is
nearer (`G_LookForBetter`) still loses the tick in which it turns: going on at once made the two whole blocks of
`t_crowd_melee.c` step back and forth 99 times instead of 26 (1.29.2: 35).

### Standing acquisition

Run `python3 tools/oww.py parity tools/parity/probes/idle-clock.j --record` on Lost Temple.
Repeat with `--import war3mapMisc.txt=build/zero.txt` where the file has two lines, `[Misc]` and
`ReactionDelay=0`. Pairs 4 to 15 are Sorceresses with Slow off facing paused Footmen 200 east.
Measure from each unit's own acquired event to its first attacked event and first damage (#2269).

| Seconds after acquisition | Retail stock | Retail zero | Engine before #2698 | Engine stock | Engine zero |
|---|---|---|---|---|---|
| Swing range | .024–.307 | .002–.055 | .100–.100 | .020–.230 | .010–.100 |
| Mean swing | .135 | .020 | .100 | .134 | .041 |
| Mean damage | 1.134 | 1.019 | 1.058 | 1.100 | .983 |

The zero control preserves the scan times. After #2698 the mean wait for a swing was .150 s stock
and .100 s with zero delay. A ready idle missile attacker facing its target now starts on the first
30 ms movement update after the draw. The frame hit queue checks the move, target, pause, stun and
weapon deadlines again before starting the shot. An attacked trigger runs at that moment. In
`t_idle_shot_clock.c` the 19 ms timer sees no swing and the 21 ms timer sees one at 20 ms.
Keep the raw draw in `react_end`. Rounding it there also delayed a replacement attack-move.
The scan phase and missile flight still affect first damage. In `unit-idle-acquire.j`, Slow's 1.4 s
notification deals zero in both games. Positive damage follows at 3.6 s here and 3.7 s in retail.
In `t_idle_reaction.c` a spell replaces a pending attack and its completion gets a fresh reaction.
Stop cancels the pending shot. A melee swing counts from the first movement update after the wait as well.

Pairs 0 and 1 request acquisition zero. Pairs 2 and 3 keep the default. Each position row gives
x, y, facing and current order every 20 ms (#2336). Both engines already place pair 1's Footman
at (-2192, -1552) on creation instead of the requested (-2300, -1700). That displacement precedes
acquisition. On a standing chase the first leg now counts only turns after the reaction and travel
after the first update inside PropWindow. At 1.247 s a unit facing east at speed 270 can walk
10.8 units by 1.300 s. Two turns into the window leave no walk update (`t_idle_chase_start.c`).
With stock settings the first Mountain King travels 29 units by 0.5 s, down from 58. He still
turns 52 degrees here versus zero in retail, where he acquired at 0.450 s. The second moves
about 3 units here and stands still in retail. Both games look first within 0.5 s of a unit's creation and then
wait for the draw, so how far such a pair has come by a fixed moment is chance in either.
An order of zero throughout does not rule out an automatic chase.

## Measured

1.29.2 with `tools/oww.py retail`, each probe packed whole onto a flat map (`tools/parity/probes/`):

- **`attack-reaction-turn.j`**, 42 attackers, order moments stepped 0.005 s through the 0.03 s update. A Footman
  already facing its target swung 0.045 to 0.185 s after the order, never in the order call. The turn adds to the
  wait: a Footman's 180 degrees swung as late as 0.415 s (0.25 + 0.15). Every swing fell on the 0.03 s grid.
- **`attack-reaction-repeat.j`**, 6 Footmen ordered 13 times each: the wait spread evenly over 0 to 8 updates (0 to
  0.24 s), on no per-unit or global grid: a draw. The `smart` variant gave the same spread in 79 of 82 orders; the
  other 3 waited for a cooldown from an acquired swing.
- **`attack-reaction-chase.j`**, 12 Footmen ordered onto a target 400 away: they started walking 0.045 to 0.285 s
  after the order (mean 0.172). A move order starts at about 0.02 s (#1491),
  so the wait holds the whole order.

| Measure | Before | After | 1.29.2 |
|---|---|---|---|
| Chase start, 12 Footmen 400 away | first tick | 0.055 to 0.275 s (mean 0.161) | 0.055 to 0.285 s (mean 0.172) |
| Swing, 6 Footmen ordered 13 times each | in the order call | 19 of 76 in the order's tick, the rest 0.10 to 0.33 s (mean 0.17) | 0.016 to 0.274 s (mean 0.135) |
| Swing, Footman already facing, 3 orders | in the order call | 0.00 to 0.20 s (mean 0.14) | 0.04 to 0.18 s (mean 0.12) |
| Swing, Footman turning 30 to 180 degrees, 21 orders | mean 0.08 s | 0.00 to 0.33 s (mean 0.18) | 0.11 to 0.41 s (mean 0.25) |
| Swing, Forest Troll already facing, 3 orders | in the order call | mean 0.17 s | mean 0.08 s |
| Swing, Forest Troll turning 45 to 180 degrees, 15 orders | | mean 0.18 s | mean 0.27 s |

- A swing in the order's own tick: the draw ended inside the 0.1 s tick that ran the order's timer, so the unit
  swings in the order call; the engine has no finer moment, and the probe reads it as 0.00.
- Turning attackers swung early here: the engine's turn before a swing was short of 1.29.2's (mean 0.08 s against
  about 0.13 s). The 0.2 rad gate, the update after the turn and a turn counted from `react_end` closed it (#1560,
  [turn before a swing](attack-swing-rate.md#turn-before-a-swing)).
- 3 orders per row is 3 draws; the facing rows differ from 1.29.2 by draw noise (a uniform 0 to 0.25 s draw has a
  mean of 0.125 s).
- In the native repeat run some Footmen later fell into a 1.6 s cycle, swinging 0.5 to 0.8 s after each order. That
  is an older difference, an order given during the cooldown swinging about 0.4 s after the order (#1558), and those
  orders are left out of the row above. It is fixed ([an order during the cooldown](#an-order-during-the-cooldown)).

### An order during the cooldown

`tools/parity/probes/attack-cooldown-order.j` (#1558): 8 Footmen (cooldown 1.35 s, damage point 0.5) stopped at
each swing and ordered to attack again 0.15 to 1.55 s after it. Seconds from one swing to the next:

| Re-order after the swing | 1.29.2, `ReactionDelay=0` | 1.29.2, stock | Before | After |
|---|---|---|---|---|
| 0.15, 0.35 s | 0.18, 0.36 | 0.18 to 0.57 | 1.40 | 1.40; 0.20, 0.40 after #1589 |
| 0.55 to 0.95 s | 1.35 | 1.35 | 1.40 to 1.50 | 1.35 to 1.45 |
| 1.15 s | 1.35 | 1.35 (0.20 to 0.26 after the order) | 1.60 to 1.70 | 1.35 to 1.45 |
| 1.35 s | 1.38 | 1.38 to 1.59 | 1.35 or 1.85 | 1.35 to 1.55 |

- 1.29.2 swings at the cooldown's end, or the draw's, whichever is later: the draw runs alongside the cooldown.
- The engine swung up to 0.5 s after an order 0.2 s before the cooldown's end. A stop left the stopped swing's
  damage-point wait on the unit, and `order_attack_internal` kept any wait while the cooldown ran, so
  `ai_attack_walk` waited for `MAX(wait, cooldown left)`. The order now clears the wait; the walk waits for the
  cooldown deadline (`attack_cooldown_end_time`) itself. Test: `t_attack_cooldown_order.c`.
- The engine's swing still falls on the first tick at or after the cooldown's end (1.40 for 1.35), as every swing
  after a cooldown ([how often a unit swings](attack-swing-rate.md)).
- **A swing stopped before its damage point** (#1589). Re-ordered before that point, 1.29.2 swings at once with no
  cooldown (0.40 to 0.475 s: the next update; from 0.50 s: 1.35). With `hfoo.udp1=0.3` the edge moved to 0.30 s, and
  a Rifleman's (damage point 0.17, cooldown 1.5) fell between 0.15 and 0.20 s. A stopped swing deals no damage: the
  Peasant kept its 220 life on all 77 reads of `tools/parity/probes/attack-stop-cancel.j`, also for Footmen never
  ordered again. The engine sets the cooldown at the swing's start and records the damage point in
  `unitState_t.attack_hit_time` (`attack_melee`, `attack_ranged`, moved back with a backdated swing);
  `order_attack_internal` drops the cooldown when the order's moment is before it. Test: `t_attack_stop_cancel.c`.
- Without a stop (`tools/parity/probes/attack-reorder-windup.j`, orders 0.25 s into each swing): an attack order on
  the target already attacked changes nothing in 1.29.2, the swing hits and the next comes 1.35 s later like a
  Footman left alone. The engine drops that order before it reaches the attack (#1302, `G_IssueUnitTargetOrder`),
  so a player clicking the same target again keeps every hit. An attack on another target, a move and then an
  attack, or a right-click that follows undo the swing (no damage) and leave no cooldown: Peasant B was struck 0.36 s
  after the swing on A began, and move and attack swung again 0.39 s after it.

The probe's `EVENT_PLAYER_UNIT_ATTACKED` times are the engine's swing times: a swing in the entity pass reaches its
trigger in the same frame ([trigger events](trigger-events.md#events-from-the-entity-pass)). Logs from before #1848
read 0.1 s later.

## Misleading leads

- The first reading, "a melee attacker swings 0.23 s after the order whatever the turn", was three draws that
  happened to agree.
- Making the target in the same call, the attacker's pause and its acquisition range changed nothing; neutral
  aggressive targets 420 apart were acquired by neighbours before their own order, so the probes use Neutral
  Passive targets made at map start.

## Tests

`games/warcraft-3/game/tests/t_attack_reaction_delay.c`: the draw spans the stock 0.25 s and a non-stock 0.5 s; the
swing and the chase wait for `react_end` and come on its first tick; `smart` waits; an arrow does not; a save keeps
the wait (save 230). `t_attack_order_swing.c` covers the in-call swing with `ReactionDelay` 0, `t_attack_take_up.c`
who waits when a unit takes an enemy on by itself and from where the first tick counts.
