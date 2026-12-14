# The hold after an instant cast

A cast that ends inside its order call, or a plain toggle, leaves the unit acquiring nothing by itself until its next
ordinary order. The first hit in that time makes the unit issue itself `attack` (issue #1521).

## Measured in 1.29.2

The probes are `build/retail/tsc3.j` and `tsc4.j`, local and run with `tools/oww.py retail`. In each of 14 slots a
unit attacked a neutral hostile enemy 250 away (a paused Footman in tsc3, an unpaused Wisp holding position in tsc4).
2 s later it was given the cast. The two probes agreed.

| Unit, order | Afterwards |
|---|---|
| Demon Hunter `immolation`, Naga Sea Witch `manashieldon`, Paladin `divineshield` | no attack for the 25 s logged, `GetUnitCurrentOrder` 0 |
| Footman `defend`, Troll Berserker `berserk` (not heroes) | the same |
| Mountain King `thunderclap`, Tauren Chieftain `stomp` | attacked again 0.99 and 1.32 s after the order (cast point 0.41 and 0.48 s) |
| Paladin `holybolt` on a wounded own Footman (a target spell) | attacked again 2.49 s after the order |

10.5 s after Immolation, the held Demon Hunters were given one more order:

| Order | Attacked again |
|---|---|
| `stop` | 0.06 s later |
| `holdposition` | 0.09 s later |
| `attack` at a point 60 away (attack-move) | 0.24 s later, `GetUnitCurrentOrder` `attack` |
| `move` to a point 60 away | 0.75 s later, once it arrived |
| `unimmolation` | never, in 14.5 s |
| nothing | never, in 14.5 s |

`build/retail/tsc5.j` covered walking units and Wind Walk:

| Unit, order | Afterwards |
|---|---|
| Footman walking north, `defend`; another under Defend, `undefend` | each stopped where it was and stood for the 19 s logged |
| Demon Hunter walking north, `immolation` | the same |
| Blademaster attacking, `windwalk`; BOwk removed by script 5 s later | no attack in the 14 s after the buff |
| the same, hit by `UnitDamageTarget` 1 s after the buff | issued `attack` at once and attacked 0.19 s later |
| Footman attacking, `defend`, hit 6 s later | the same |

While the hold lasts, the first hit makes the unit issue `attack`. `build/retail/imr3.j` had a Mortar Team 900 away
shell the held Demon Hunter. Then `EVENT_PLAYER_UNIT_ISSUED_*_ORDER` fired with `attack` (851983) and
`GetOrderTargetUnit` null, `GetUnitCurrentOrder` read `attack`, and the hero walked to the Mortar Team.
`GetOrderPointX` read a point 299 west of the unit in tsc5 for both units hit, while the attacker stood 145 east.

An ordinary retaliation issues no order. A Footman never ordered (`ret.j`), or a hero after `stop`
(`imr2.j`), fought back with `GetUnitCurrentOrder` 0, and only `EVENT_UNIT_ACQUIRED_TARGET` fired.

## How the engine does it

- **The flag:** `unitOrders_t.acquire_held`, kept by the raw unitOrders_t record in saves (version 235).
- **What sets it:** `unit_immediate_spell_order` sets it when the cast ended inside the order. A cast with a cast point
  ends in `spell_cast_end`, which acquires at once ([after the cast](spell-cast-phases.md#after-the-cast)).
  `unit_toggle_order` also sets it for a plain `AB_TOGGLE`, after stopping the unit and ending its order.
- **What clears it:** every published order (the three `G_Publish*` paths in `m_unit.c`). The instant and toggle paths
  set it again after they publish, which is why `unimmolation` keeps it.
- **No acquisition:** `S_AttackCanAutoAcquire` refuses every enemy while the flag is set.
- **The hit:** `T_DamageInternal` issues `attack` on the attacker in place of the retaliation. The flag is read before
  the hit's own reactions, so a Mana Shield an AI casts in answer to that hit holds only from the next hit.
- **Tests:** `games/warcraft-3/game/tests/t_instant_cast_acquire.c`.

## Not measured

- An autocast toggle (`healon`) or an orb's arrows (`coldarrows`). These keep attacking and get no hold.
- Hide (`ambush`) ends inside its order, so it holds too, by the rule. A hidden unit acquires nothing either way
  (`A_NO_ACQUIRE`), so only what happens after it shows again depends on the hold.
- The order issued on a hit. 1.29.2's had no target unit and a point 299 behind the unit, so it looks like an
  attack-move. The engine issues a target order on the attacker, which takes the same unit on.
