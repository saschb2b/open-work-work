# Attack reaction delay

An Attack order on a unit does nothing for a random moment before it walks, turns or swings (#1511).
`Units\MiscData.txt` sets `ReactionDelay=0.25`, commented "max random reaction delay (seconds)"; the game reads it
into `game.constants.reactionDelay` (`g_main.c`).

## In the engine

- `S_OrderAttack` (`skills/s_attack.c`) draws `G_Rand() % (ReactionDelay ms + 1)` and stores
  `unitOrders_t.react_end` = the order's moment + the draw. The moment is `level.timer_at` when a script timer's
  callback gave the order (`g_timer.c` sets it around each expiry), else `level.time`.
- While `react_end` is ahead, the unit stands in `attack_move_react` (the stand pose, the Attack ability's proc). Its
  think hands over to `attack_move_walk` on the first tick at or after `react_end`.
- `ai_attack_walk` keeps a swing from being backdated before `react_end`. The turn of the hand-over tick may start up
  to 100 ms before it.
- A zero draw, or one that ends within the order's tick, leaves the unit in `attack_move_walk`, and
  `S_AttackSwingNow` swings in the order call as before.
- No draw when `ReactionDelay` is 0 (the test fixture has no MiscData), so seeded tests keep their random stream.
  In a game every Attack order on a unit takes one `G_Rand` value.

| Order | Waits | Measured |
|---|---|---|
| `attack` on a unit (script, and the player's Attack command through the same order) | yes | `attack-reaction-turn.j`, `attack-reaction-repeat.j`, `attack-reaction-chase.j` |
| `smart` (right-click) on an enemy unit | yes | `attack-reaction-repeat.j` with `smart` |
| An arrow's one-shot order (`flamingarrowstarg`, `blackarrow`, ...) | no | `arrow-spell-events.j`: CHANNEL at 0.00 s |
| `attack` or `smart` on a destructable | no | not measured |
| Automatic attacks: acquisition, retaliation, call for help, attack-move children | no | not measured |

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
- Turning attackers still swing early: the engine's turn before a swing was short of 1.29.2's before this change
  (mean 0.08 s against about 0.13 s). The 0.2 rad gate and the update after the turn now close part of it
  ([turn before a swing](attack-swing-rate.md#turn-before-a-swing)); the turn of the hand-over tick still starts
  before `react_end` (#1560).
- 3 orders per row is 3 draws; the facing rows differ from 1.29.2 by draw noise (a uniform 0 to 0.25 s draw has a
  mean of 0.125 s).
- In the native repeat run some Footmen later fell into a 1.6 s cycle, swinging 0.5 to 0.8 s after each order. That
  is an older difference, an order given during the cooldown swinging about 0.4 s after the order (#1558), and those
  orders are left out of the row above.

The engine's swing times are the probe's `EVENT_PLAYER_UNIT_ATTACKED` times less one frame: a swing in the entity
pass reaches its trigger on the next frame's event pass ([trigger events](trigger-events.md#the-event-pass)).

## Misleading leads

- The first reading, "a melee attacker swings 0.23 s after the order whatever the turn", was three draws that
  happened to agree.
- Making the target in the same call, the attacker's pause and its acquisition range changed nothing; neutral
  aggressive targets 420 apart were acquired by neighbours before their own order, so the probes use Neutral
  Passive targets made at map start.

## Tests

`games/warcraft-3/game/tests/t_attack_reaction_delay.c`: the draw spans the stock 0.25 s and a non-stock 0.5 s; the
swing and the chase wait for `react_end` and come on its first tick; `smart` waits; an arrow does not; a save keeps
the wait (save 230). `t_attack_order_swing.c` covers the in-call swing with `ReactionDelay` 0.
