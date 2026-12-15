# Fleeing a hit

A unit that has nothing to answer a hit with runs from the enemy that hit it. Units without a weapon do this: a
Footman whose `Aatk` a script removed, a wisp, a dummy. So does an armed unit whose weapon cannot reach the hitter,
such as a Footman hit by a Gryphon Rider. Issue #1580.

**Who owns the defender matters (#2188).** Run
`python3 tools/oww.py parity tools/parity/probes/unarmed-owner.j --record`. The probe reverses the owners
of a disarmed Crypt Lord and its attacking Footman at the same spot. Both retail runs agreed. From
y -2880, slot 0 received Attack (851983) toward -2580. Computer slot 1 received Move (851986) toward
-2690. Both point orders appeared **before** the first damage callback, which already read the new order.
Native reported order 0 inside both callbacks, then Attack toward -2580 for both. In `skills/s_attack.c`,
`attack_hit_reacts` runs after the damage event. The computer's move resembles the
[AI flee step](ai-unit-flee.md), but this defender is a disarmed Hero. The probe does not establish
which AI policy issued it.

This distinction also affects `paused-defences.j`. Over 40 s on `a35b3c0fc`, unpaused computer-owned
Mountain Giant, Keeper and Crypt Lord took 19, 29 and 18 hits, against 26, 25 and 25 on retail.
All paused defenders took 30 in both engines. Changing the Footman's cooldown would affect those
controls and leave the different orders unexplained.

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

**Unarmed computer guards (#2014).** Before the ordinary response, `G_BotFleeGuard`
in `ai/g_bot_home.c` checks for a non-Hero spawn guard without an AI script or enabled weapons.
When the attacker has a matching primary weapon, the guard takes Move (851986) straight away
by the weapon range plus 100. At the end of that move it attack-moves to its original post.
`BOT_HOMING_STEP` records the flee destination so a replacement move cancels the return.
`G_BotMoveEnded` passes the finished step to the existing spawn return. Removing the guard
also removes that assignment.

Run `python3 tools/oww.py parity tools/parity/probes/guard-flight.j --record` on Lost Temple.
In 1.29.2 a Footman 100, 400 or 700 away sent a Shade 190 away (189 after integer truncation).
A Rifleman sent it 500 and a Witch Doctor 700. Removing Ghost or using a disarmed Footman
as defender kept the Move and return. Reversing owners or removing the guard gave only the
ordinary 300-unit Attack. The Guard Tower in [unit-detection.j](invisibility.md#why-the-detection-rows-cycle-on-lost-temple)
sent the Shade 800. These controls do not establish a rule for secondary weapons or Heroes.

Otherwise `S_AttackHitBack` (`skills/s_attack.c`) gives the unit an Attack order (851983) to the point
`ATTACK_HELD_HIT_BACK` (300) straight away from the attacker. A unit an instant cast holds answers its hit with the
same order ([The hold after an instant cast](instant-cast-acquire-hold.md), #1594). That is the ordinary point
Attack, so it raises `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `GetUnitCurrentOrder` reads 851983 until the unit
stands. An armed unit that does hit back retaliates as before:
no event, and its current order reads 0. Both games agree on that.

### A Cargo Hold disarms

A unit with Cargo Hold (Orc Burrow), `Abun`, has no weapon while it carries nobody, as an empty Burrow: maps give a
unit `Abun` to disarm it (#1719). `S_UnitAttackSlotEnabled` (`skills/s_attack.c`) answers false for every slot while
`S_CargoAttacksEnabled` does, so such a unit neither acquires, retaliates nor strikes on Hold Position, and a hit
makes it flee; an attack order on a unit becomes the unarmed walk to it (`G_IssueUnitTargetOrder` in
`units/m_unit.c`). 1.29.2, `abun-disarm.j`: a Footman with `Abun` hit once ran 291 under an Attack order; one on
Hold Position beside an enemy never hit it; one ordered to attack an enemy 200 away answered true, walked 113 and
stood. Before the fix only acquisition was gated, so the unit hit back and never fled. The unarmed attack-move
ends [on contact with the occupant](move-crowd-arrival.md) (#1625).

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

The 300-unit Attack order uses the same [point arrival](move-end-point.md) as Move (#1601).

## Differences that remain

- Our walks start about 0.1 s before 1.29.2's after the order, on the flee and on a plain move alike.

## Tests and probes

- `wc3_unarmed_flee.*` (`games/warcraft-3/game/tests/t_unarmed_flee.c`), `wc3_abun_unarmed.*` (`t_abun_unarmed.c`)
- `tools/oww.py parity tools/parity/probes/flee-distance.j` (also `flee-sight.j`, `flee-cases.j`, `flee-order.j`,
  `unarmed-flee.j`, `abun-disarm.j`). A changed probe needs `--record`, which runs 1.29.2 again.
