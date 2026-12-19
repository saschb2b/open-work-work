# What A Script May Order A Unit At

`IssueTargetOrder`, `GroupTargetOrder` and their `ById` forms with `smart`, `move`, `attack` and `patrol`
([#3037](https://github.com/saschb2b/open-work-work/issues/3037),
[#3041](https://github.com/saschb2b/open-work-work/issues/3041)). Measured in 1.29.2 with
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
| `attack` (851983) | a unit, building, item or tree its weapons can hit, own ones too | an invulnerable or dead unit, a Gold Mine, a flyer for a Footman, anything for a Sheep, the unit itself; [trees](attack-damage.md) and [items](item-life.md) it cannot hit |
| `patrol` (851990) | an own or friendly unit that is no building, invulnerable too | an enemy, any building, a mine, an item, a tree, a crate, a dead unit, the unit itself |

After a point patrol the current order reads 851991 ([order queue](order-queue.md)). One at the unit's own place, as a
target or as a point, is over at once and reads 0. An enemy the player cannot see (Permanent Invisibility) is a target
like any other. A Guard Tower attacks what it reaches, a flyer too, and is refused the rest.

Ours refused a `move` at an item, a tree or a crate and a `patrol` at an enemy, an item or a tree, followed own buildings
on `patrol`, and took an invulnerable unit as the target of an `attack`.

`stop` and `holdposition` with a target are refused.

## Units of a slot nobody plays

A script can give units to any player number. Those of an empty slot (3 on Lost Temple) and of slots the map does not
have (6, 11) behave like a played opponent's: `smart` attacks them, `patrol` is a point patrol, they are acquired, and
once allied they are followed, and healed by a Priest. Ours asked whether somebody plays the slot, and gave `smart` one
walk to the unit, refused `move` at an allied one and left it out of spells for friends.

## The player's clicks

They follow rules of their own (`input-order-owners.txt`, 1.29.2):

| Click | 1.29.2 |
| --- | --- |
| Right click on an invulnerable enemy | the target order, which a script's `smart` is refused; the unit walks to it |
| Right click of two Footmen on an own Farm or Footman | the target order for each, they walk to it |
| Attack on an invulnerable unit, a Gold Mine, or a flyer with a Footman | nothing: no order, no event |
| Right click on a unit of a slot the map does not have | attacks it, or follows it once allied; Patrol on it is a point patrol |

The other clicks: [Move and Patrol](issued-target-order-events.md#the-move-and-patrol-buttons-on-a-unit).

## In the code

`G_ScriptTargetOrder` (`units/g_script_order.c`) sends the order to the place when `order_goes_to_place` says so or when
the target order is refused. `G_ScriptGroupTargetOrder` marks a group's order, and `unit_issuetargetorder_now`
(`units/m_unit.c`) then stops before boarding, repairing and following. Who is an enemy or a friend is
`S_SpellIsEnemy` and `S_SpellIsFriend` (`skills/s_spell.c`), which ask the alliances only.

```sh
python3 tools/oww.py test wc3-engine 'wc3_group_smart_orders.*'
python3 tools/oww.py parity group-target-order
python3 tools/oww.py parity unlisted-owner
```

Not measured: a Peasant with gold or lumber in a group's `smart` at a Town Hall (here it returns the load), and a group
without weapons at an enemy (here it follows).
