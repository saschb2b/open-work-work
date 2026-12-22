# The hold after an instant cast

A cast that ends inside its order call, or a plain toggle, ends the order the unit was carrying out and leaves it
acquiring nothing by itself until its next ordinary order. The first hit in that time makes the unit attack-move to
a point 300 behind it, away from the attacker (issue #1521). A unit with no current order keeps acquiring.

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
`GetOrderTargetUnit` null, `GetUnitCurrentOrder` read `attack`, and the hero walked to the Mortar Team (the order
cleared the hold, so the next shells were answered as on any attack-move).

The order is an attack-move to the point 300 from the unit, directly away from its attacker.
`build/retail/tsc9.j` had held Demon Hunters each hit once by a Wisp:

| Attacker (from the unit) | `GetOrderPointX`, `GetOrderPointY` (from the unit) |
|---|---|
| 145 east, 8 south (the Wisp it had attacked) | 299 west, 16 north |
| 146 north, 13 west (the same) | 299 south, 27 east |
| 400 west (a second Wisp) | 300 east |
| 900 north (a second Wisp) | 300 south |

Each then attacked the Wisp beside it within 0.24 s, the one walking away included. tsc5 read 299 west, with the
attacker 145 east, for a Blademaster and a Footman.

Only an order the cast ends holds:

| Unit before `immolation` (tsc8.j, tsc9.j) | Afterwards |
|---|---|
| Seven idle Demon Hunters, a Wisp made 250 to 600 away 1 s later | each took the Wisp on 0.5 to 1.8 s after it appeared, one walking 460 to it |
| Demon Hunter attacking a Wisp it took on itself (`GetUnitCurrentOrder` 0) | went on attacking, 0.73 s after the cast |
| Demon Hunter walking (`move`), no enemy near; a Wisp made 250 away 2.5 s later | stood; no attack in the 6.5 s after |

An ordinary retaliation issues no order. A Footman never ordered (`ret.j`), or a hero after `stop`
(`imr2.j`), fought back with `GetUnitCurrentOrder` 0, and only `EVENT_UNIT_ACQUIRED_TARGET` fired.

## How the engine does it

- **The flag:** `unitOrders_t.acquire_held`, kept by the raw unitOrders_t record in saves (version 237).
- **Who holds:** `unit_order_holds_acquire`, read before the cast: the unit has a current order to end, or a hold
  already (which the order's publish would clear). An idle unit, or one in a fight it took on itself, keeps acquiring.
- **What sets it:** `unit_immediate_spell_order` sets it when the cast ended inside the order. A cast with a cast point
  ends in `spell_cast_end`, which acquires at once ([after the cast](spell-cast-phases.md#after-the-cast)).
  `unit_toggle_order` also sets it for a plain `AB_TOGGLE`, after stopping the unit and ending its order.
- **What clears it:** every published order (the three `G_Publish*` paths in `m_unit.c`). The instant and toggle paths
  set it again after they publish, which is why `unimmolation` keeps it.
- **An item without a target leaves no hold:** 1.29.2's Paladin, walking or attacking under an order, hit the Footman
  beside him 0.6 s after a potion (`tools/parity/probes/item-use-interrupt.j`, #3291).
- **No acquisition:** `S_AttackCanAutoAcquire` refuses every enemy while the flag is set.
- **The hit:** `attack_answer_hit` (`s_attack.c`) issues `attack` at the point `ATTACK_HELD_HIT_BACK` (300) away from
  the attacker in place of the retaliation. The flag is read before
  the hit's own reactions, so a Mana Shield an AI casts in answer to that hit holds only from the next hit.
- **Tests:** `games/warcraft-3/game/tests/t_instant_cast_acquire.c`.

## Not measured

- An orb's arrows (`coldarrows`). These keep attacking and get no hold. An autocast's on or off order (`healoff`) was
  measured and follows the toggle rule ([script orders](autocast.md#script-orders), #1856).
- Hide (`ambush`) ends inside its order, so it holds too when given during an order, by the rule. A hidden unit
  acquires nothing either way (`A_NO_ACQUIRE`), so only what happens after it shows again depends on the hold.
- A unit that casts after `stop` or `holdposition`. The engine reads `stop` (851972) as the current order after a stop,
  so such a unit holds; what 1.29.2's `GetUnitCurrentOrder` reads after a stop is not measured.
- An attacker on the unit's own spot leaves no direction; the engine attack-moves to where the unit stands.
- Defend given to an idle Footman 0 s or 1 s after it was made: in tsc6.j and tsc7.j `GetUnitAbilityLevel(u, 'Bdef')`
  read 0 and the Footmen took on Wisps beside them. Why the buff was missing there is not known.
