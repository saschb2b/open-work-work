# Transport script orders

What a script's `load` and `unload` orders do on a transport such as the Goblin Zeppelin (`nzep`: `Sch3`, `Achd`,
`Aloa`, `Adro`), measured in 1.29.2 with `tools/parity/probes/zeppelin-load.j`
(`python3 tools/oww.py parity tools/parity/probes/zeppelin-load.j --record`). Code: `games/warcraft-3/game/skills/s_cargo.c`
and, for the load order, `s_cargo_load.c`. Test: `games/warcraft-3/game/tests/t_zeppelin_load_order.c`. The spell events of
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

## Unload

`IssueTargetOrder(zeppelin, "unload", unit)` (852047) on a carried unit answers true and fires the transport's event;
a step later (0.01 s in retail) the unit fires `stop` and stands beside the transport, which does not move. The
transport's current order then reads none. `CAbilityCargoDrop` answers it (`drop_order_unit`) with a one-think move,
`cargo_move_unload_unit`, so the unit's event follows the transport's.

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
