# Orders Without A Target, And Orders Without A Name

What a unit makes of `IssueImmediateOrder(u, "move")` and the other orders that need a target but get none
([#3096](https://github.com/saschb2b/open-work-work/issues/3096)), and of the order ids `OrderId2String` has no name
for ([#3132](https://github.com/saschb2b/open-work-work/issues/3132)). Measured in 1.29.2 with
`tools/parity/probes/order-table.j` (every id from 851970 to 852700 on 23 unit types, without a target, at a point, at an
enemy and at an own unit) and `order-bare.j` (what the unit does afterwards).

## Without a target

A unit takes an order it has. The native answers true, the issued event fires with the order's id and the unit stands,
with no current order: a walk, a fight, a hold and the harvest all end. An order the unit does not have is refused: false,
no event, and it goes on. Ours refused all of them, so a map's `IssueImmediateOrder(u, "move")` did not stop `u`.

| Who | Takes |
| --- | --- |
| every unit and building | 851973, the order a stunned or paused unit reads |
| what can move | `move` (851986), `patrol` (851990), 851991 |
| what has a weapon, a Guard Tower too | `attack` (851983), `attackground` (851984), `attackonce` (851985), 851987 |
| a flyer | 852290 |
| a Hero, with skill points or without | 851975, 852000 |
| a worker with structures to build | 851975, `build` (851994) and the four races' own (851995 to 851998), `nagabuild` (852467) |
| a worker, by its ability | `harvest` (852018), 852019 (no Acolyte), `repair` (852024), `renew` (852161), `restoration` (852202) |
| a building that trains, researches, upgrades or revives | 851976 (Cancel, which [cancels](building-construction/spawned-construction-cancellation.md) what it makes), 851978 |
| a building with a rally point | `setrally` (851980); no Lumber Mill |
| an Ancient | `smart` (851971), 851987; `eattree` only uprooted |
| a Zeppelin, full or empty | `load` (852046), `unloadall` (852048). Nobody gets out |
| a Meat Wagon | `unloadallcorpses` (852054); 852051 switches its corpse gathering on and 852052 off, each once |
| a Tree of Life | `entangle` (852147), `entangleinstant` (852148), beside a Gold Mine too. Nothing is entangled |
| an Archer | 852607 |

A unit that had an order attacks nobody by itself afterwards, as [after an instant cast](instant-cast-acquire-hold.md): a
Footman told to attack and then given `move`, without a target, stood beside its enemy. Ours took the fight up again.

A Farm refuses all but 851973. An upgrading Town Hall takes the orders of a building and upgrades on. A paused or dead unit
refuses them all. A target spell without a target is [the same](raise-dead.md#script-orders).

`autoharvestgold` (852021) and `autoharvestlumber` (852022) raise their event and then a second one, `harvest` at the mine
or tree the worker found, which is the order it reads while it works. With nothing to find they only stop the worker. Ours
raised one event and kept 852021.

They look **2000** around the worker, centre to centre, and take only what its player sees at that moment
(`harvest-reach.j`). A Peasant, Acolyte, Ghoul and Wisp each found a mine or tree 1960 away and none at 2088. In the fog,
explored ground or not, a Peasant found nothing. Nor did it find a mine `RemoveUnit` had just taken. Ours sent it to the nearest mine or tree of the whole map, and a Wisp to
a tree within 900. `S_HarvestAutoFinds` decides it, also for a Militia, a Town Hall's builders and a Burrow's Peon going
back to work, which take the same way; that they share the limit in 1.29.2 is not measured.

An autocast's on and off orders (`repairon`, `renewon`, `restorationon`, `innerfireon`) are refused when they change nothing
or their research is not done. They belong to one ability: a Wisp has `renewon` and refuses `repairon`, which ours took from
it. Ours also took `barkskinoff` from every unit, cast Replenish on a script's `replenishlifeoff`, and took
`battlestations` from a Burrow with no Peon near.

## Ids without a name

| Id | At a unit | At a point |
| --- | --- | --- |
| 851970 | attacks an enemy, follows any other unit. Target event, the current order stays 851970 | attack-moves there |
| 851988 (`AImove`) | follows it, as `move` does. Target event, stays 851988 | walks there |
| 851991 | refused | the event, and [nothing else](order-queue.md) |
| 852460 | target event, the unit stops, no current order | refused |
| 852047 (`unload`) at a unit that is not aboard | a Zeppelin, Burrow or Meat Wagon does the same | refused |

The three point orders answer **false**, also where the unit goes. They raise the point event and the unit reads the id
until it arrives. A building has none of them. Ours refused the lot, apart from the event of 851991, which a building
raised too.

## In the code

`G_TakeBareOrder` (`units/bare_order.c`) looks the id up in `bare_orders`, who takes which, after the abilities have had
their turn (`unit_issueimmediateorder`). `G_NamelessTargetOrder` and `G_NamelessPointOrder` beside it have the ids without
a name. The ById order entries of `units/m_unit.c` ask all three. `S_AutocastOrder` (`skills/s_skills.c`) refuses the
switch that changes nothing.

```sh
python3 tools/oww.py test wc3-engine 'wc3_bare_orders.*'
python3 tools/oww.py parity order-table
python3 tools/oww.py parity order-bare
```

## Still different

- A stunned unit takes an order for after the stun in 1.29.2, and a paused one refuses all but `stop`
  ([#3218](https://github.com/saschb2b/open-work-work/issues/3218), `held-orders.j`).
- A Mortar Team's and Meat Wagon's `smart`, `attack` and `attackonce` at an enemy that stands too close
  ([#3082](https://github.com/saschb2b/open-work-work/issues/3082)).
- A rooted Tree of Life takes 851970, `smart` and `attackground` at an enemy in 1.29.2 and does nothing with them. It
  refuses them here.
- An empty Meat Wagon reads 852054 on after `unloadallcorpses`, here 0
  ([#3215](https://github.com/saschb2b/open-work-work/issues/3215)).
- An Acolyte finds no Haunted Mine a script made on open ground
  ([#3214](https://github.com/saschb2b/open-work-work/issues/3214)).
