# Transport script orders

What a script's `load` and `unload` orders do on a transport such as the Goblin Zeppelin (`nzep`: `Sch3`, `Achd`,
`Aloa`, `Adro`), and a passenger's own `smart` and `board`, measured in 1.29.2 with `tools/parity/probes/zeppelin-load.j`
(`python3 tools/oww.py parity tools/parity/probes/zeppelin-load.j --record`) and the probes named below. Code:
`games/warcraft-3/game/skills/s_cargo.c`, for the load order `s_cargo_load.c`, for a unit that waits `s_cargo_fetch.c`.
Tests: `t_zeppelin_load_order.c` and `t_transport_fetch.c` in `games/warcraft-3/game/tests/`. The spell events of
Load and Drop are in [work spell events](work-spell-events.md#loading-and-unloading).

## Load

`IssueTargetOrder(zeppelin, "load", unit)` (order 852046):

- answers true for a unit of the transport's own player at any distance (60, 350 and 1200 away) and fires the
  transport's `EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER` at once; an enemy unit answers false with no event;
- the transport's current order reads `load` while it flies to the unit; the unit stands, its current order none;
- the unit is taken 152 to 156 between centres: Load's (`Aloa`) range 80 plus both collisions (Zeppelin 48, Footman
  31), not the hold's (`Sch3`) 160. The last step lands on that reach, as retail's finer movement updates stop there;
- at that moment the unit fires a `stop` and, if it has Defend, an `undefend` immediate-order event, then it is
  loaded and hidden, and the transport's current order reads none.

For a flying Load approach, `S_MoveToLoadRange` in `s_move.c` counts flight time after the turn, including
on the last step. The leg starts at the order frame. A passenger already in reach needs no flight.
At 1.00 s facing south, turnRate 0.5 and propWin 61 degrees, a Zeppelin ordered east turns at 1.02 and
1.05. The next movement update starts flight at 1.08, leaving 20 ms at speed 270 by 1.10. The regression
`wc3_zeppelin_turn.*` checks that step and a passenger just outside reach. The shared ground movement
step stays unchanged. The order frame only records whole ticks, so subframe timer orders remain approximate.

`CAbilityCargoLoad` answers `A_ISSUED_TARGET_ORDER` "load" (`S_CargoOrderLoad`): it checks the unit as boarding does
(`S_CargoBoardTargetValid`) and starts the transport's `cargo_load_move_walk`, whose think takes the unit through
`S_CargoTryLoad` once it is in reach. A transport that cannot move takes only a unit already in reach, as its button
does; a Burrow's script load is not measured.

## Smart

`IssueTargetOrder(zeppelin, "smart", unit)` and a group's `smart` with a Zeppelin in it load an own unit as `load` does:
the order event and the current order read `smart` (851971) until the unit is in, the unit gets its `stop` and
`undefend`, then the Zeppelin has no order (`group-target-order.j`, row 48). Ours flew there and hovered. 1.29.2 flew up
to 100 between centres and took the Footman 1.3 s after it got there; ours takes it at Load's reach at once.

## A unit that sends itself aboard

A unit's `smart` and `board` (852043) at a Zeppelin do the same. Measured with `tools/parity/probes/zeppelin-fetch.j`
([#3002](https://github.com/saschb2b/open-work-work/issues/3002),
[#3327](https://github.com/saschb2b/open-work-work/issues/3327)):

- the unit keeps its order and walks up as [a follower does](order-queue.md#where-a-follow-stops). It stops FollowRange,
  300, and both collisions away. One that is nearer stands;
- 0.01 s later the Zeppelin raises a `load` of its own at the nearest unit that waits, whichever was sent first. It takes
  the unit as above, the unit has no order inside, and its next `load` follows 0.01 s later;
- a Zeppelin that was moving raises its `move` again after the last unit, one that patrolled patrols on, one that held its
  position has no order then. A `load` a player gave it is finished first;
- when the unit it is after is sent elsewhere or paused, the Zeppelin raises a `stop` and stands. When that unit dies, its
  order just ends. `SetUnitX` on the unit changes nothing;
- an order for the Zeppelin, or a pause, ends the order of every unit that waits at once, without an event;
- a full Zeppelin and an ally's raise nothing, and the unit follows them.

A Burrow and an Entangled Gold Mine cannot come. The unit walks in without a further event.

**A ship cannot come ashore** (`tools/parity/probes/ship-fetch.j`). A Transport Ship raises `load` and gives the unit a
`board` target order with its event, after a script's `load` too. The unit stands until the ship lies as near as the
water lets it, walks the rest and is aboard within the hold's range, 200 and both collisions. It gets an `undefend` and no
`stop`. While the ship lies there the next unit walks in without an event.

`S_CargoAwait` makes the unit a follower and gives the transport one saved thinker, `cargo_fetch_think`. Whoever follows
it under `smart` or `board` waits, so there is no list to keep. The Load button gives the same `load` order as a script.
Before, the unit walked under the Zeppelin, went in with no `stop` and kept its order inside, `board` was refused, and a
ship crossed the shore.

## Unload

`IssueTargetOrder(holder, "unload", unit)` (852047) lets one unit out of a Zeppelin, an Orc Burrow, an Entangled Gold
Mine or, as a corpse, a Meat Wagon. Measured with `tools/parity/probes/hold-unload-order.j`
([#3286](https://github.com/saschb2b/open-work-work/issues/3286)):

- it answers true and raises the holder's target event, which reads `unload`. The order is over inside the call and the
  holder stops what it did. One that had an order attacks nobody by itself afterwards. A Burrow that fought on its own
  fights on;
- a step later (0.01 s) the unit has its `stop`, which reads `stop`, and is out. A corpse has no event;
- several units wait for each other, in the order they were named: the hold's `Dur` lies between two of them, 0.5 s for
  a Zeppelin and a Meat Wagon and nothing for a Burrow. An order given once nobody waits takes effect at once;
- an `attack` or a `move` given in between goes on while they leave, each at the holder's place of that moment. Only a
  `stop` keeps those who still wait aboard, `holdposition` does not;
- `PauseUnit` on a Zeppelin keeps them aboard as well, also after the unpause. A paused Burrow's Peons leave all the same
  (`tools/parity/probes/hold-unload-pause.j`). Only these two are measured. Ours lets the units out of every paused
  holder that cannot move;
- a second `unload` at a unit that waits is refused, without an event;
- Stand Down on top of it gives a waiting Peon one `stop` and the others two;
- at a unit that is not aboard it is [an event and nothing else](bare-orders.md#ids-without-a-name).

A click on a passenger's icon in the info panel (`tools/parity/probes/input-cargo-slot.j`) raises the same target event
and lets the unit out the same way, but the holder's own order stays: a Burrow went on attacking, a Zeppelin flying. The
event reads that order.

`G_NamelessTargetOrder` (`units/bare_order.c`) takes the order and `S_CargoLetOut` (`skills/s_cargo_leave.c`) puts the
unit on its way: one thinker for each waiting unit, `cargo_leave_think`, which holds when it is due and is saved. The
click goes through `S_CargoIconClicked`. Before, a Burrow refused the order, only the last unit named left, the next
order kept it aboard and a click raised no event. Test: `games/warcraft-3/game/tests/t_hold_unload_order.c`.

## Unload all

`IssuePointOrder(zeppelin, "unloadall", x, y)` (852048), measured with `tools/parity/probes/unloadall-point.j`:

- answers true on a transport carrying units, at its own point and 400 or 1500 away, and fires the transport's
  point-order event; an empty transport answers false with no event;
- within Drop's (`Adro`) range of the point, 80, the units come out at once: the first a step after the event
  (0.01 s), each next one Cargo Hold's `Dur` (0.5 s) later, each with a `stop` event; farther, the transport flies
  only until the point is within that range (it stopped 77 short of a point 400 east, and of one 300 east and 300
  north, `tools/parity/probes/unload-spot.j`);
- the units come out on the order's point, not under the transport: 50 west of a Zeppelin for a point there, 77 ahead
  of it after the flight. A single unit's `unload` puts it on the transport's own spot, whatever the facing;
- the transport's current order reads `unloadall` until `Dur` after the last unit, then none.

The Adro and Sdro registry rows name `unloadall`, so `unit_issue_point_order` (`units/m_unit.c`) sends it to
`CAbilityCargoDrop` as `A_POINT_ORDER`, which calls `S_CargoOrderUnloadAll`. That starts the hold's timed
unload (`cargo_begin_unload_all`, its first unit on the next think) or the move to the point pulled back by Drop's
range (`cargo_begin_unload_at`, the same as the Drop button's). `cargo_place_unloaded_unit` puts each unit at the
issued order's point while the transport's current order is `unloadall` (`G_GetIssuedOrderPoint`), else on the
transport's spot. The Drop button's own placement and flight are not measured; it still flies onto the point. On arrival `cargo_unload_move_arrive` starts the unload
without a Stop, whose stand would end the order. `cargo_unload_all` fires each unit's `stop` and stands the
transport only `Dur` after the last unit.

The original 129-unit offset in `zeppelin-load.j` did not recur with any of the four facings in
[`unload-spot.j`](https://github.com/saschb2b/open-work-work/pull/2290). At a point 400 east, the transport
now stops at 320 and unloads at 400. The corresponding 1.29.2 offsets were 323 and 399.

## Not matched yet

- In `zeppelin-load.j` (#2180), terrain displaces z0's passenger to (532, 200) relative to the Zeppelin.
  The first moving sample is now (5, 0) at 1.15 versus retail's (5, 0) at 1.10. Pickup is at 2.60 versus
  2.70 for z0 and 5.00 versus 4.92 for z3. An in-range `unloadall` still skips the turn.
- `zeppelin-load.j`'s `unloadall` 600 north of where its Zeppelin started answered false in retail, where a point 1500
  away answered true (`unloadall-point.j`); the ground at the first point is the likely reason, not measured.
- In `zeppelin-fetch.j` the Zeppelin's own `stop` comes after the event of the unit that leaves it, not before, and a
  patrol it takes up again raises its order event. In `ship-fetch.j` a ship 1000 away lies farther along the shore and
  has its unit 0.5 s later.
