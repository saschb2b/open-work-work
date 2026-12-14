# Transport script orders

What a script's `load` and `unload` orders do on a transport such as the Goblin Zeppelin (`nzep`: `Sch3`, `Achd`,
`Aloa`, `Adro`), measured in 1.29.2 with `tools/parity/probes/zeppelin-load.j`
(`python3 tools/oww.py parity tools/parity/probes/zeppelin-load.j --record`). Code: `games/warcraft-3/game/skills/s_cargo.c`.
Test: `games/warcraft-3/game/tests/t_zeppelin_load_order.c`.

## Load

`IssueTargetOrder(zeppelin, "load", unit)` (order 852046):

- answers true for a unit of the transport's own player at any distance (60, 350 and 1200 away) and fires the
  transport's `EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER` at once; an enemy unit answers false with no event;
- the transport's current order reads `load` while it flies to the unit; the unit stands, its current order none;
- the unit is taken 152 to 156 between centres: Load's (`Aloa`) range 80 plus both collisions (Zeppelin 48, Footman
  31), not the hold's (`Sch3`) 160. The last step lands on that reach, as retail's finer movement updates stop there;
- at that moment the unit fires a `stop` and, if it has Defend, an `undefend` immediate-order event, then it is
  loaded and hidden, and the transport's current order reads none.

`CAbilityCargoLoad` answers `A_ISSUED_TARGET_ORDER` "load" (`cargo_order_load`): it checks the unit as boarding does
(`cargo_board_target_valid`) and starts the transport's `cargo_load_move_walk`, whose think takes the unit through
`S_CargoTryLoad` once it is in reach. A transport that cannot move takes only a unit already in reach, as its button
does; a Burrow's script load is not measured.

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

## Not matched yet

- The Zeppelin sets off at once; retail's turns from its facing first and took the unit about 0.1 to 0.2 s later ([#2180](https://github.com/saschb2b/open-work-work/issues/2180)).
- Where an unloaded unit stands: retail put the Footman about 129 from the Zeppelin, the engine about 78
  (`cargo_place_unloaded_unit`, [#2179](https://github.com/saschb2b/open-work-work/issues/2179)).
- At a point beyond Drop's range the Zeppelin flies onto the point; retail's stopped at the range, 77 short of a point
  400 away, and put the unit on the point ([#2179](https://github.com/saschb2b/open-work-work/issues/2179)).
- `zeppelin-load.j`'s `unloadall` 600 north of where its Zeppelin started answered false in retail, where a point 1500
  away answered true (`unloadall-point.j`); the ground at the first point is the likely reason, not measured.
