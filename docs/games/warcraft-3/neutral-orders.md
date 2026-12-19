# Orders To A Unit That Is Not The Player's

What `IssueNeutralImmediateOrder`, `IssueNeutralPointOrder`, `IssueNeutralTargetOrder` and their `ById` forms do with a
unit that is no shop ([#3097](https://github.com/saschb2b/open-work-work/issues/3097)). Measured in 1.29.2 with
`tools/parity/probes/neutral-orders.j` (units of the player, an enemy, Neutral Passive and Neutral Hostile) and
`neutral-table.j` (a stranger gives every id from 851970 to 852700 to 23 unit types, as `order-table.j` does for the owner).

They order any unit, and the order is the unit's own: the answer, the issued event, the current order and what the unit
does are those of `IssueImmediateOrder`, `IssuePointOrder` and `IssueTargetOrder`. `GetTriggerPlayer` in the event is the
unit's owner. The player named in the call matters for two things.

**A shop.** An immediate order with the id of a ware [buys it](neutral-shops.md) for that player. `awaken` at a dead Hero
[brings it back](hero-revival.md) from a Tavern.

**What a unit refuses.** A unit of the player, or of one who gave them shared control, ally or not, takes everything. Any
other unit, a creep and a shop included, answers false without an event to these:

| Order | Forms refused |
| --- | --- |
| `attack`, `attackground`, `attackonce`, `move`, `patrol`, 851991 | without a target |
| `holdposition`, `build` (851994 to 851998, 852467), 851975 of a worker, `unroot` | without a target |
| 851976 (Cancel), 851978, training, research, upgrades | without a target |
| `setrally` (851980) | all |
| `smart` (851971) | at a point; at a target for a building |
| 851970 | at a point and at a target |
| `attack` of a unit without a weapon, which is a walk for its owner | at a point and at a target |

`stop` and every order of an ability are taken from anybody: `thunderbolt`, `flamestrike`, `heal` without a target,
`healoff`, `harvest`, `autoharvestlumber`, `repairon`, also `build` of a Farm at a point.

## A building as a point order

`IssueNeutralPointOrderById` and `IssuePointOrderById` with a building's rawcode answer **false**, though the Peasant walks
off and builds (`point-build-answer.j`). So do the string forms with its UnitUI name (`IssuePointOrder(u, "farm", x, y)`):

| Call | Free site | Blocked site | A building it does not have |
| --- | --- | --- | --- |
| `IssueBuildOrderById` | true, point event, goes | false, no event | false, no event |
| `IssuePointOrderById`, `IssueNeutralPointOrderById` | false, point event, goes | false, point event, stays | false, no event |

Ours answered true, and raised no event at a blocked site. A run that gave the same site by both natives ended 1.29.2 in
an access violation; each alone is fine.

## In the code

The natives are in `games/warcraft-3/game/api/api_neutral_order.h`. `G_NeutralMayOrder` (`units/neutral_order.c`) has the
table of what only the owner orders. The rest are the plain natives' entries (`units/script_order.h`). The two `ById`
natives whose parameter common.j calls `unitId` take order ids too, so `jass_rawcodes` (`api_rawcode.h`) lists them with
the order ids: as plain rawcodes the bytes of 851986 were swapped and every order was refused.

```sh
python3 tools/oww.py test wc3-engine 'wc3_neutral_orders.*'
python3 tools/oww.py parity neutral-orders
python3 tools/oww.py parity neutral-table
python3 tools/oww.py parity point-build-answer
```

Not measured: which of the two kinds of shared control each order needs (the probe gave both), and a building the player
can't pay for as a point order.
