# Orders To A Stunned Or Paused Unit

What a script's order does to a unit a stun holds or `PauseUnit` holds
([#3218](https://github.com/saschb2b/open-work-work/issues/3218)). Code: `units/held_orders.c`, called from the script's
order path (`units/g_script_order.c`), the unit's think (`monster_think`, `units/g_monster.c`), `PauseUnit` and
`GetUnitCurrentOrder` (`api/api_unit.h`). Tests: `tools/oww.py test wc3-engine 'wc3_held_orders.*'`.

## What 1.29.2 does

Measured with `tools/parity/probes/held-orders.j` on Lost Temple. A Paladin gets one order 0.2 s into a Mountain King's
3 s Storm Bolt. A Footman walking west gets one under `PauseUnit` and is let go 0.5 s later. Events are listed as
o (immediate), p (point) or t (target) with the order id.

| Order | Stunned Paladin | Paused Footman |
| --- | --- | --- |
| `stop` | true, no event. o851972 once the stun is over | true, no event. o851972 after the unpause, the walk over |
| `holdposition` | true. o851993 after the stun, then reads 0 | false, no event |
| `move` at a point | true. p851986 after the stun, and it walks there | false, no event |
| `attack` at a point or a unit | true. p851983 or t851983 after the stun | false, no event |
| `smart` at a point | false, as always at a point, but p851971 after the stun, and it walks there | false, no event |
| `move` without a target | true. o851986 after the stun | false, no event |
| `divineshield` / `defend` | true. o852090 after the stun, and it casts | false, no event |

- A stunned unit reads 851973 (`GetUnitCurrentOrder`) through the stun, whatever it was told. No event comes in the call.
- A paused unit that refused an order goes on with its own after the unpause. Its event comes again after the script,
  p851986 for the walk.
- Defend's `undefend` (852056) came after the unpause, before the walk's event, but not where a held `stop` came: the
  stop took its place. The off orders of a pause are in
  [order events](issued-target-order-events.md#off-orders-as-a-unit-goes)
  ([#3199](https://github.com/saschb2b/open-work-work/issues/3199)).

Before, ours refused the stunned unit's walks and spells and took the rest at once, with their events. The paused unit took
every order with its event, and its own order was lost. Units read their old order or 0.

## What a stun leaves of an order

Cyclone, Sleep, Aerial Shackles and Storm Bolt leave the order a unit had
(`tools/parity/probes/hold-keeps-order.j` and `net-on-errands.j`, a player's units):

- An event with order 851973 begins the stun, `t` for Cyclone and Storm Bolt, `p` for Sleep and Aerial Shackles. The unit
  reads 851973 as long as it lasts.
- It stands upright and does not turn, also one stopped in a swing, at a tree or at a repair (`input-held-poses.j`).
- Afterwards its order comes again with its event: `p move`, `t attack`, `t harvest`. A walk goes on. A fight, a chop or a
  repair begins with a new swing.
- A `move` it was told meanwhile comes instead.

Ours let a cycloned or sleeping unit go on with what was left of its swing and showed the pose it was caught in
(`S_WorkStartsOver`, `skills/s_bind.c`). It raises neither the events at the stun's start nor those at its end. A net,
Entangling Roots and Purge do not stun: [units held where they are](bound-units.md).

## In the code

- `G_HoldScriptOrder` answers for the three script order funnels (`G_ScriptImmediateOrder`, `G_ScriptPointOrder`,
  `G_ScriptTargetOrder`). A stunned unit keeps the order in its `heldOrder_t` component and answers true. A unit under
  `PauseUnit` refuses all but `stop`, which it keeps. The order the native was given is kept: its id, its point or its
  target by edict number and spawn time. A later order replaces it.
- `G_HoldCaptainOrder` does the same for the order of a [computer's captain](player-ai-captain-group.md) to its group, and
  keeps it for a paused unit as well. 1.29.2 gathered a paused Footman with the others, and his `AImove` came as the pause
  ended (`ai-gather-held.j`, scene 2).
- `G_RunHeldOrder` runs in every think of a unit that is neither paused nor stunned. It frees the record and issues the
  order again through its script funnel, so its event, its spell and its walk are the ordinary ones. Its triggers run at
  once (`G_RunEventsNow`).
- `G_UnpauseOrders` raises the point events of the order a unit goes on with after `PauseUnit(u, false)`, unless a `stop`
  waits. They run in the frame's event pass, after the script and the off orders. `PauseUnit` skips the off orders when
  a `stop` waits.
- `GetUnitCurrentOrder` reads 851973 for a stunned or sleeping unit, as for a paused one (also part of
  [#3179](https://github.com/saschb2b/open-work-work/issues/3179)).
- The record is saved with the other component pools (save version 312).

## Replay

`tools/oww.py parity held-orders` went from 81 differences to 58, all 127 rows present. Every order, answer, event and
current order now matches 1.29.2's, `undefend` included, except:

- Positions, by up to 80: where the Storm Bolt reaches the Paladin, and when the Footman walks after the unpause.
- Cases 1, 4 and 7 read 0 at 2.0 s where 1.29.2's Footman still reads 851986. Ours walks on about a frame sooner after
  the unpause and is at -1400 just before the look; 1.29.2's is 10 short.

## Not measured

- A second order during one stun. Ours keeps the later one.
- A player's click on a stunned unit, group orders (`GroupPointOrder`) and queued orders (`BlzQueue*`). They go the
  ordinary way.
- Bash, War Stomp and the other stuns. Every stun with the stunned state holds orders here.
- A target or immediate order that a paused unit goes on with. Only the walk's event comes again.
- An order the unit could not take at all. Ours holds it and refuses it once the stun is over.
