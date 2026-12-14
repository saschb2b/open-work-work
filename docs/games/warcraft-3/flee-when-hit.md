# Fleeing a hit

A unit that has nothing to answer a hit with runs from the enemy that hit it. Units without a weapon do this: a
Footman whose `Aatk` a script removed, a wisp, a dummy. So does an armed unit whose weapon cannot reach the hitter,
such as a Footman hit by a Gryphon Rider. Issue #1580.

## In the engine

`T_Damage` (`skills/s_attack.c`) answers every hit that the target survives. The target runs when all of these hold:

- it is idle: not walking under an order (`unit_is_walking`), not a creep walking home;
- the attacker is an enemy (`S_SpellIsEnemy`);
- no weapon of the target can hit back (`attack_can_retaliate`);
- it is not attacking already.

When they hold, `T_Damage` calls `S_AttackFleeHit` (`skills/s_attack_flee.c`). That function refuses in these cases:

- UnitData `canFlee` is 0. Only `ospm` and `uobs` have that in 1.29.2's tables, in ROC and TFT alike.
- The unit cannot move (`AI_IMMOBILE`).
- It is on Hold Position.
- It is channelling or casting.
- Its owner cannot see the attacker (`S_UnitIsHiddenFromPlayer`, `G_FowPlayerCanHoverEntity`).

Otherwise `S_AttackHitBack` (`skills/s_attack.c`) gives the unit an Attack order (851983) to the point
`ATTACK_HELD_HIT_BACK` (300) straight away from the attacker. A unit an instant cast holds answers its hit with the
same order ([The hold after an instant cast](instant-cast-acquire-hold.md), #1594). That is the ordinary point
Attack, so it raises `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `GetUnitCurrentOrder` reads 851983 until the unit
stands. An armed unit that does hit back retaliates as before:
no event, and its current order reads 0. Both games agree on that.

## Measured

1.29.2 on Lost Temple's centre, creeps removed, at night (time of day 0). Each subject is a Player 0 unit. An unarmed
Player 1 unit hits it once for 10 (`UnitDamageTarget`, attack true).

| Probe | Case | 1.29.2 |
| --- | --- | --- |
| `flee-distance.j` | Footman without Aatk, hitter 100, 300, 500 or 700 away | Attack order at once; runs straight away at full speed; stands 291 on, order 0 |
| `flee-distance.j` | Knight without Aatk | the same, 293 on |
| `flee-distance.j` | Paladin without Aatk | the same |
| `flee-distance.j` | armed Footman hit by a Gryphon Rider it cannot target | the same |
| `flee-distance.j` | Footman and Knight ordered to move 300 north | 291 and 293 on: the shortfall is every move's (#1601) |
| `flee-sight.j` | hitter 750 away (night sight 800) | runs |
| `flee-sight.j` | hitter 850 away | stands |
| `flee-sight.j` | hitter 950 away, shown to Player 0 by a fog modifier | runs |
| `flee-cases.j` | walking under a move order | keeps the move |
| `flee-cases.j` | on Hold Position | stands |
| `flee-order.j` | the fleeing Footman | one point-order event, 851983; current order 851983 while running, then 0 |
| `unarmed-flee.j` | hit by its own player's unit | stands |

`flee-sight.j` also hit units 900 and 1500 away just after setting the time of day to 12. Neither ran. That may be
cliffs between them, or the day sight only applying later.

## Differences that remain

- The run ends 300 on, 1.29.2's 291 on: 1.29.2 ends every move a little short of its point
  ([Where a move ends](move-end-point.md), #1601).
- Our walks start about 0.1 s before 1.29.2's after the order, on the flee and on a plain move alike.
- In `flee-cases.j` a Footman without Aatk that took `holdposition` read order 0 in 1.29.2. The engine reads 851993.
  1.29.2's unit still held, so it did not run. Every unit on Hold Position reads 0 in 1.29.2 (#1624).

## Tests and probes

- `wc3_unarmed_flee.*` (`games/warcraft-3/game/tests/t_unarmed_flee.c`)
- `tools/oww.py parity tools/parity/probes/flee-distance.j` (also `flee-sight.j`, `flee-cases.j`, `flee-order.j`,
  `unarmed-flee.j`). A changed probe needs `--record`, which runs 1.29.2 again.
