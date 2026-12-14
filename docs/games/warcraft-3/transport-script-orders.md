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

## Not matched yet

- The Zeppelin sets off at once; retail's turns from its facing first and took the unit about 0.1 to 0.2 s later ([#2180](https://github.com/saschb2b/open-work-work/issues/2180)).
- Where an unloaded unit stands: retail put the Footman about 129 from the Zeppelin, the engine about 78
  (`cargo_place_unloaded_unit`, [#2179](https://github.com/saschb2b/open-work-work/issues/2179)).
- A script's `unloadall` at a point is not routed to the transport's Drop: point orders reach only spells
  (`unit_spell_code_for_order` in `units/m_unit.c`). Retail took it at the Zeppelin's own point
  (`unit-stealth-cargo.j`) and refused it 600 north of where that Zeppelin started (`zeppelin-load.j`) ([#2178](https://github.com/saschb2b/open-work-work/issues/2178)).
