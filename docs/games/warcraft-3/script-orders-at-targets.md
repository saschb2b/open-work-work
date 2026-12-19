# What A Script May Order A Unit At

`IssueTargetOrder`, `GroupTargetOrder` and their `ById` forms with `smart`, `move`, `attack`, `patrol`, `attackonce` and
`attackground` ([#3037](https://github.com/saschb2b/open-work-work/issues/3037),
[#3041](https://github.com/saschb2b/open-work-work/issues/3041),
[#3070](https://github.com/saschb2b/open-work-work/issues/3070)). Measured in 1.29.2 with
`tools/parity/probes/group-target-order.j` (answer, issued events, current order and who walked, for units and groups at
every kind of target), `unlisted-owner.j` (units of slots nobody plays) and `input-order-owners.j` (the player's clicks).
Spell orders: [What A Script May Aim A Spell At](script-spell-aims.md).

## Smart: a group is not a unit

| Target | One unit (`IssueTargetOrder`) | A group (`GroupTargetOrder`) |
| --- | --- | --- |
| an enemy unit or building | attacks | attacks |
| a Gold Mine or tree for a Peasant, a tree for a Wisp | gathers | gathers |
| an item for a Hero | picks it up | picks it up |
| an own unit for a Zeppelin | flies there and [loads it](transport-script-orders.md#smart) | the same |
| anything for a Barracks | sets the rally point | sets the rally point |
| an own or friendly unit or building, whole or damaged | walks to it, follows it, repairs it | **refused** |
| an own Zeppelin or Burrow | boards it | **refused** |
| a shop, a Way Gate, a Gold Mine for a Footman | walks to it | **refused** |
| an invulnerable enemy, a dead unit, a flyer for a Footman, the unit itself | refused | refused |

A group's units are asked one by one. Those with work at the target go, the others stay where they are and raise no
event, and the native answers true if any went: of a Footman, a Peasant and a Paladin ordered at a mine, only the Peasant
goes. Ours walked the whole group. `GroupPointOrder` with `smart` at the same place walks everyone in both.

## Move, Attack and Patrol: the place instead of the target

1.29.2 issues the target order where the unit can follow or hit the target. Where it cannot, the order becomes a point
order at the target's place, with the point event and no target in it. A group is no different.

| Order | Target order at | Point order at the place of |
| --- | --- | --- |
| `move` (851986) | any living unit or building, a tree, a crate (it walks there) | an item, a dead unit, a felled tree, the unit itself |
| `attack` (851983) | a unit, building, item or tree its weapons can hit, own ones too | an invulnerable or dead unit, a Gold Mine, a flyer for a Footman, anything for a Sheep, anything [too near](#an-attack-that-cannot-hit), the unit itself; [trees](attack-damage.md) and [items](item-life.md) it cannot hit |
| `patrol` (851990) | an own or friendly unit that is no building, invulnerable too | an enemy, any building, a mine, an item, a tree, a crate, a dead unit, the unit itself |

After a point patrol the current order reads 851991 ([order queue](order-queue.md)). One at the unit's own place, as a
target or as a point, is over at once and reads 0. An enemy the player cannot see (Permanent Invisibility) is a target
like any other. A Guard Tower attacks what it reaches, a flyer too, and is refused the rest.

Ours refused a `move` at an item, a tree or a crate and a `patrol` at an enemy, an item or a tree, followed own buildings
on `patrol`, and took an invulnerable unit as the target of an `attack`.

`stop` and `holdposition` with a target are refused.

## An attack that cannot hit

A target no weapon of the unit may hit, and one inside the weapon's minimum range, are the same to 1.29.2
([#3082](https://github.com/saschb2b/open-work-work/issues/3082),
[#3083](https://github.com/saschb2b/open-work-work/issues/3083); `attack-misfit.j`, `dead-zone.j`, `farm-near.j`,
`min-windup.j`, `ground-near.j`).

| Case | 1.29.2 |
| --- | --- |
| `attack` or `attackonce` by script at a Gryphon Rider with a Footman, at a Footman with a Siege Engine, at a Spell Breaker with a Sorceress, at a Footman, Farm or crate too near for a Mortar Team | an attack-move to its place: the point event, and order 0 once the unit stands against it or has arrived |
| the same with an enemy on the way that it can hit | it fights that one and then walks on |
| `smart` by script at any of them | refused |
| a Mortar Team without an order, on an attack-move, on patrol or on hold, with an enemy too near | leaves it alone and shoots one farther away |
| the target of its attack comes too near | a shot that has begun is fired, then the order is over and it stands; an attack-move or a patrol goes on |
| an enemy too near hits it | it [flees](flee-when-hit.md), as an unarmed unit does |
| `attackground` up to 275 away | refused, by the button with the line `UnderRange` |
| `attackground` at 290 and more | fires; from 1300 it walks 150 nearer |

The Mortar Team's minimum range of 250 counts from its collision edge (32) to the target's edge or to the point: the
ground is too near at 275 and not at 290. A Farm built 300 away is too near, one that stands 384 away is in reach.

Ours refused the order at a unit no weapon can hit. A Mortar Team stepped back from a target that was too near until it
could fire, and gave up a shot when the target came near during the windup.

## Attackonce: one blow and the order is over

A script's `attackonce` (851985) has no button. 1.29.2 (`attack-once.j`) raises the target order, reads 851985 as the
current order, deals one blow and goes back to 0. Ordered twice in a row it raises two events and still deals one blow.
A group is no different. Afterwards the unit is free, so it may attack the same enemy again by itself.

| Target | 1.29.2 |
| --- | --- |
| an enemy, own or passive unit, a building | the target order, one blow |
| an [item](item-life.md), a tree for a Mortar Team | the target order, one shot |
| an invulnerable or dead unit, a flyer or a tree for a Footman | the point order `attackonce` at its place |
| anything for a unit without a weapon (a Sheep), where `attack` is a point order; a point too (`order-table.j`) | refused |
| anything for a Guard Tower, in range too | refused |

`IssuePointOrder` with it is an attack-move.

The order ends with the blow's backswing, not with the blow, and a miss ends it the same way. An Archer's is over before
her arrow lands. Twelve units of each kind, in 0.01 s from the start of the swing (`attack-once-times.j`):

| Attacker | Blow | Order over |
| --- | --- | --- |
| Footman at a Footman or a Farm | 50 | 101 |
| Peasant | 43 | 101 |
| Rifleman | 17 | 87 |
| Archer | 120 | 100 |
| Mortar Team | 164 to 169 | 211 |
| Footman, the blow evaded | none | 100 |

## Attackground: always the place

`attackground` (851984) by script never takes the widget it is ordered at: 1.29.2 raises the point order at its place,
whatever it is. Artillery fires there until it gets another order. A Footman takes the order too, walks until the place is
within his range and stands there without a blow, with 851984 as his current order. Only artillery has the button.

A shot at the ground uses the weapon's cooldown as a shot at a unit does
([#3107](https://github.com/saschb2b/open-work-work/issues/3107), `attack-once-times.j`):

| Orders | 1.29.2 |
| --- | --- |
| a Mortar Team (cooldown 3.5 s) on `attackground` | a hit every 3.50 s |
| its `attack`, then `attackground` after the hit | the next hit 3.50 s after that one |
| its `attackground`, then `attack` after the hit | the next swing 3.5 s after the shot began |
| the same from a Meat Wagon (cooldown 4 s), a Demolisher (4.5 s) and a Glaive Thrower (3.5 s) | 4.00, 4.50 and 3.50 s |
| either order, then `attackground` before the shot is out | the shot starts anew with the new order |

Ours kept a wait of its own for the ground, which a new order cleared: the Mortar Team hit every 4.50 s, and 2.50 s after
a hit on a unit.

## Units of a slot nobody plays

A script can give units to any player number. Those of an empty slot (3 on Lost Temple) and of slots the map does not
have (6, 11) behave like a played opponent's: `smart` attacks them, `patrol` is a point patrol, they are acquired, and
once allied they are followed, and healed by a Priest. Ours asked whether somebody plays the slot, and gave `smart` one
walk to the unit, refused `move` at an allied one and left it out of spells for friends.

## The player's clicks

They follow rules of their own (`input-order-owners.txt` and `input-misfit.txt`, 1.29.2):

| Click | 1.29.2 |
| --- | --- |
| Right click on an invulnerable enemy | the target order, which a script's `smart` is refused; the unit walks to it |
| Right click of two Footmen on an own Farm or Footman | the target order for each, they walk to it |
| Right click on an enemy no weapon can hit, or one too near | the same, with the error line; the unit fires once it can, and the order stays |
| Attack on an invulnerable unit, a Gold Mine, a flyer with a Footman, or a target too near | the error line, no order, no event; the cursor still waits for a target |
| Attack on it with a group in which one unit can hit it | the target order for all, no line; the others walk up and fire once they can |
| Attack Ground too near with one Mortar Team of two | the order for the other one, no line |
| Right click on a unit of a slot the map does not have | attacks it, or follows it once allied; Patrol on it is a point patrol |

The line comes from `Units\CommandStrings.txt`:

| Unit and target | Key | Line |
| --- | --- | --- |
| Mortar Team at anything too near | `UnderRange` | Target is inside minimum range. |
| Siege Engine at a Footman or a Gryphon Rider | `Nounits` | Unable to target units. |
| Footman at a Gryphon Rider | `Noair` | Unable to target air units. |
| Flying Machine at a Footman, a Farm or a Healing Ward | `Targetair` | Must target an air unit. |
| Sorceress at a Spell Breaker | `Immunetomagic` | That unit is immune to magic. |
| any unit at an invulnerable one | `Notinvulnerable` | That target is invulnerable. |

The other clicks: [Move and Patrol](issued-target-order-events.md#the-move-and-patrol-buttons-on-a-unit).

## In the code

`G_ScriptTargetOrder` (`units/g_script_order.c`) sends the order to the place when `order_goes_to_place` says so or when
the target order is refused. `attack_once_done` (`skills/s_attack.c`) ends an `attackonce`.
`S_AttackOrderUsesPoint` (`skills/s_attack.c`) turns an attack that cannot hit into an attack-move, and
`S_AttackMisfitKey` (`skills/s_attack_misfit.c`) says why it cannot. `G_ScriptGroupTargetOrder` marks a group's order,
and `unit_issuetargetorder_now` (`units/m_unit.c`) then stops before boarding, repairing and following. Who is an enemy or a friend is
`S_SpellIsEnemy` and `S_SpellIsFriend` (`skills/s_spell.c`), which ask the alliances only.

```sh
python3 tools/oww.py test wc3-engine 'wc3_group_smart_orders.*'
python3 tools/oww.py parity group-target-order
python3 tools/oww.py parity unlisted-owner
python3 tools/oww.py test wc3-engine 'wc3_attack_once.*'
python3 tools/oww.py test wc3-engine 'wc3_attack_ground_cooldown.*'
python3 tools/oww.py parity attack-once
python3 tools/oww.py parity attack-once-times
python3 tools/oww.py test wc3-engine 'wc3_attack_misfit.*'
python3 tools/oww.py parity attack-misfit
python3 tools/oww.py parity dead-zone
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-misfit.j tools/parity/probes/input-misfit.txt --side native
```

Not measured: a Peasant with gold or lumber in a group's `smart` at a Town Hall (here it returns the load), and a group
without weapons at an enemy (here it follows), and `attackground` by a tower without artillery (here refused).

Not explained: after a right click on a Farm 320 away 1.29.2's Mortar Team walked 190, ended with no order and had hit
the Farm once. Ours does not hit it. An attack-move against a body it cannot hit stops up to 40 units later here.
