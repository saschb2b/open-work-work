# Fleeing a hit

A unit that has nothing to answer a hit with runs from the enemy that hit it. Units without a weapon do this: a
Footman whose `Aatk` a script removed, a wisp, a dummy. So does an armed unit whose weapon cannot reach the hitter,
such as a Footman hit by a Gryphon Rider. Issue #1580. An idle [worker](#idle-workers) runs although it is armed.

**An invulnerable hitter (#2139).** An armed unit runs from it as well, whether a script or Divine Shield protects it,
and its friends stay where they are. Ours went for it and struck it for nothing. `hit-by-invulnerable.j`, 1.29.2: a
Footman and a Rifleman hit once from 300 away, by a Footman beside them that attacks on, and by a Paladin under Divine
Shield all got the Attack order to the point 300 away, again at each hit that found them idle. A Footman that was on an
attack-move, fought another enemy or stood on Hold Position stayed at it.

**A creep** steps back instead (`creep-flee.j`): Move (851986) straight away to the hitter's range plus 100, 190 from a
Footman, 500 from a Rifleman, 550 from a Gryphon Rider. There it stands for good, also once the hitter is gone, and steps
back again at the next hit: an invulnerable Footman drove a Gnoll 2000 away from its camp in 20 s. Its neighbour 200 away
never came. It needs no sight of the hitter: 1000 away at midnight, when a Gnoll sees 800, gave the same step. Ours sent
both at the invulnerable Footman, and a hitter the Gnoll could not reach had it run 300 as a player's unit does.

**Who owns the defender matters (#2188).** Run
`python3 tools/oww.py parity tools/parity/probes/unarmed-owner.j --record`. The probe reverses the owners
of a disarmed Crypt Lord and its attacking Footman at the same spot. Both retail runs agreed. From
y -2880, slot 0 received Attack (851983) toward -2580. Computer slot 1 received Move (851986) toward
-2690. Both point orders appeared **before** the first damage callback, which already read the new order.
Native used to report order 0 inside both callbacks, then Attack toward -2580 for both.
`T_DamageInternal` in `skills/s_attack.c` now dispatches the flight of an idle unarmed unit
before the damage callback on a positive, nonlethal primary hit. It checks both serials after
the order triggers run. `HIT_FLED` prevents a second flight if a trigger replaces the order.
All eight observations match. This is separate from the [scripted AI's step](ai-unit-flee.md)
when a fighting Footman walks home.

In `guard-flight.j`, substitute `Ucrl` and `Ekee` for the first two Shades. In two retail runs
both Heroes received Move at 1 s and no point order back through 7.5 s. In `paused-defences.j`,
log Player 1's point orders alongside the hits. The Giant moved at 0.580 s and attacked back
at 1.460 s. The Crypt Lord moved at 0.700, 2.380 and 4.120 s without an intervening return.
Keep the Hero's step tracked until `G_BotMoveEnded` so a blocked destination cannot start
the generic return. Only non-Hero guards advance to `BOT_HOMING_OUT` there.

Over 40 s the Giant, Keeper and Crypt Lord took 28, 29 and 19 hits on `7da812820`, then
27, 29 and 23 with the flight change and detector scans, against 26, 25 and 25 on retail.
All paused defenders took 30 in both engines. The Crypt Lord's second hit finds it at
(−3200, −3517) in both engines, but its pursuer stands at (−3200, −3655) here and
(−3190, −3668) in retail. The next steps diverge. Retail's last nine hits find it stationary
at (−4426, −1084), while ours keeps moving. The paused controls give no reason to change cooldown.

## Idle workers

An idle worker runs from the enemy that hit it, armed or not (#3001). Ours fought back. Measured in 1.29.2 with
`tools/parity/probes/idle-worker-hit.j`: an enemy appears behind the unit and hits it once for 5.

| Hit unit | Hit by | 1.29.2 |
| --- | --- | --- |
| Peasant | Footman 100, 150 or 370 away, Rifleman, Knight, Mortar Team, Gryphon Rider, Guard Tower, a Footman without `Aatk` | Move order (851986) at once, to the point 300 straight away; stands 284 on |
| Peon, Acolyte, Wisp, a Footman given `UNIT_TYPE_PEON` | Footman | the same |
| Peasant | another worker: a Peasant, a Wisp, a Footman given `UNIT_TYPE_PEON` | fights it |
| Wisp | Peasant | runs, as it has no weapon |
| Peasant | a Peasant without `UNIT_TYPE_PEON` | runs |
| Peasant without `UNIT_TYPE_PEON`, Militia, Ghoul | Footman | fights it |
| Peasant on Hold Position | Footman in its reach | fights it |
| Peasant | Footman 1300 away, out of its sight | stands |
| A computer's Peasant or Acolyte | Footman | Move order to the hitter's range and 100 (190), 851974 at the end, no way back |
| A computer's Peon | Rifleman | the same, 500 |
| Peasant hit again 0.5 or 1 s later | | runs on as before |
| Peasant hit again after it stood | | runs again |

The class decides, not Harvest: `S_WorkerYields` (`skills/s_attack_flee.c`) asks `G_UnitIsWorker` on both sides and
wants the hit unit under `ai_stand`. The order comes before the damage callback, like every flight. A computer's
worker takes `G_BotFleeGuard`'s step, and that of a computer with a running AI script [the same](ai-unit-flee.md): a
Peasant 190 from a Footman and a Wisp too (`ai-hit-step.j`). Ours sent it 300 on. A worker on a patrol or an attack-move is
not measured: it turns on its attacker, as a Footman does. Test: `wc3_idle_worker_hit.*`.

## A job comes first

A unit hit on its way to an ordered job, or at work on it, neither fights back nor runs (#2982). In 1.29.2 a Footman of
the enemy hit each unit once for 5 from 150 behind and stood there
(`python3 tools/oww.py parity hit-on-errand --ensure`). For 3 s after the hit:

| What the unit was doing | 1.29.2 |
| --- | --- |
| Walking to a building site, a repair, a tree, a Gold Mine, home with gold | walks on, same order |
| Walking to a transport or a Burrow, to an item, to drop, give or sell one, to a unit it follows | walks on |
| Walking into range of a spell, an attack or an attack-ground | walks on |
| Chopping (Peasant, Peon, Ghoul, Wisp), repairing, building | works on |
| Patrol, attack-move | turns and strikes the attacker, keeps its order |
| Standing beside the unit it follows | strikes the attacker, keeps its order |
| Idle Footman | strikes the attacker |

A computer's and a player's units did the same. Workers of every race and unarmed units (a Wisp on its way to a site, a
Zeppelin fetching a Footman) were among them.

`attack_at_job` (`skills/s_attack.c`) decides it by the unit's current move: any ordered walk, and the work states of
gathering, repair, building, unsummoning, manning a Burrow and attack-ground. The last three are not measured while the
unit stands. Only a plain Move counted before, so a Peasant hit once on its way gave up its Farm.

A follower also left its way for any enemy within its acquisition range. It now looks for one only beside its leader
(`ai_follow_walk`, `skills/s_move.c`). Whether 1.29.2's standing follower needs the hit to fight is not measured.
Test: `wc3_hit_on_errand.*`.

Still different in that probe: the item rows
([#3000](https://github.com/saschb2b/open-work-work/issues/3000)) and the Zeppelin
([#3002](https://github.com/saschb2b/open-work-work/issues/3002)).

## In the engine

`T_Damage` (`skills/s_attack.c`) answers every hit that the target survives. The target runs when all of these hold:

- it is idle: no [job](#a-job-comes-first), not a creep walking home;
- the attacker is an enemy (`S_SpellIsEnemy`);
- no weapon of the target can hit back or the attacker is invulnerable (`attack_can_retaliate`), or the target is an
  [idle worker](#idle-workers);
- it is not attacking already.

When they hold, `T_Damage` calls `S_AttackFleeHit` (`skills/s_attack_flee.c`). That function refuses in these cases:

- UnitData `canFlee` is 0. Only `ospm` and `uobs` have that in 1.29.2's tables, in ROC and TFT alike.
- The unit cannot move (`AI_IMMOBILE`), is paused, stunned or asleep.
- It is on Hold Position.
- It is channelling or casting.
- Its owner cannot see the attacker (`S_SpellCasterSees`). The neutral owners have no fog and see everybody.
- A net, roots or Purge's pause holds it ([units held where they are](bound-units.md)).

**The step (#2014, #2139, #3395).** Three kinds of unit take `S_FleeStep` instead of the 300: Move (851986) straight away
from the attacker by the range of its weapon for the unit plus 100. A Hero with less than 200 life or a third of his maximum
goes 1200, and from an attacker without a weapon it is 300 for all of them. A Neutral Hostile creep stays at its end
(`creep_flee`). A unit of a computer whose script runs [goes back to its captain](ai-unit-flee.md) (`scripted_flee`), unless
the script has released it. A computer's spawn guard without an AI script goes back (`G_BotFleeGuard`, `ai/g_bot_home.c`): at
the end of that move a non-Hero attack-moves to its original post. In ours only an unarmed guard did, though an armed one
hit by an invulnerable enemy does the same in 1.29.2 (`creep-flee.j`, scene 8).
`BOT_HOMING_STEP` records the flee destination so a replacement move cancels the return.
`G_BotMoveEnded` passes the finished step to the existing spawn return. Removing the guard
also removes that assignment.

Run `python3 tools/oww.py parity tools/parity/probes/guard-flight.j --record` on Lost Temple.
In 1.29.2 a Footman 100, 400 or 700 away sent a Shade 190 away (189 after integer truncation).
A Rifleman sent it 500 and a Witch Doctor 700. Removing Ghost or using a disarmed Footman
as defender kept the Move and return. Reversing owners or removing the guard gave only the
ordinary 300-unit Attack. The Guard Tower in [unit-detection.j](invisibility.md#why-the-detection-rows-cycle-on-lost-temple)
sent the Shade 800. These controls do not establish a rule for secondary weapons.

Otherwise `S_AttackHitBack` (`skills/s_attack_flee.c`) gives the unit an Attack order (851983; a worker a Move) to the point
`FLEE_RUN` (300) straight away from the attacker. Hit from its own spot it goes the way it looks. A unit an instant cast
holds answers its hit with the same order ([The hold after an instant cast](instant-cast-acquire-hold.md), #1594). That is
the ordinary point Attack, so it raises `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `GetUnitCurrentOrder` reads 851983 until
the unit stands. An armed unit that does hit back retaliates as before: no event, and its current order reads 0. Both games
agree on that.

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
- A creep's step ends with the immediate order 851974 in 1.29.2. Ours raises it for a computer's units only.

## Tests and probes

- `wc3_unarmed_flee.*` (`games/warcraft-3/game/tests/t_unarmed_flee.c`), `wc3_guard_flight.*` (`t_guard_flight.c`),
  `wc3_abun_unarmed.*` (`t_abun_unarmed.c`)
- `tools/oww.py parity tools/parity/probes/flee-distance.j` (also `flee-sight.j`, `flee-cases.j`, `flee-order.j`,
  `unarmed-flee.j`, `abun-disarm.j`, `hit-by-invulnerable.j`, `creep-flee.j`). A changed probe needs `--record`, which
  runs 1.29.2 again.
