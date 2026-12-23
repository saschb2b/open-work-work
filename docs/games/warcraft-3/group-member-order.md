# Group member order

The order `FirstOfGroup` and `ForGroup` see, and the order `GroupEnumUnits*` meets units and calls its filter in.
Read from the 1.29.2 Legacy `Warcraft III.exe` and measured on five stock maps
([#2035](https://github.com/saschb2b/open-work-work/issues/2035)). Groups themselves are in [jass-groups.md](jass-groups.md).

## Where a unit goes in a group

Every native adds through one function (`0x4EF7D0`). It ignores the order the script adds in:

1. The unit goes in front of the first member of its own type with a higher id. Null slots are passed over.
2. With no such member a Hero, a type whose rawcode starts with a capital letter, goes to the front of the group.
3. Any other unit goes to the end.

So one type is always in id order. Types follow each other in the order their first member came in. Heroes lead.
`group_place` (`api_group.h`) does this.

## Which id a unit has

The id is the unit's place in the game's table of objects, not `GetHandleId`. The table gives out the place freed last
(`0x99FC40`, freed in `0x99FCF0`), or a new one at its end. `units/g_group_id.c` keeps these ids.

| Situation | Order in a group |
|---|---|
| Units `main` creates | oldest first |
| The first units made after the start | newest first, in front of the older ones |
| Later units, once the free places are used up | oldest first again |
| Units made after some were removed | they take the places of those, the last removed first, also while the script still holds the removed unit |
| A trained unit | gets its id when it is done, not when it is queued |

The second row comes from the creeps. Each one `main` creates leaves free places behind. Footmen made by a timer after
the start, until the order turns:

| Map | Creeps | Footmen in 1.29.2 | Here |
|---|---|---|---|
| Booty Bay | 36 | 26 | 24 |
| Hills of Glory | 48 | 32 | 32 |
| Lost Temple | 100 | 66 | 67 |
| Plaguelands | 102 | 72 | 68 |
| Divide and Conquer | 240 | more than 148 | 160 |

A hundred more hostile creeps made by `main` add about 60. A hundred Ogres of Player 1 or Neutral Passive add about
10. `G_LeaveCreepGroupIds` therefore frees two places for every three hostile creeps.

## Which unit a query meets first

| Query | Order |
|---|---|
| `OfPlayer`, `OfType` | newest to oldest |
| `InRange`, `InRect` | by cells of 256 world units, the bottom row first, each row from the left (`0x8092A0`). In a cell the newest first |

A unit counts in the first cell its collision box touches inside the query's box. 64 Footmen 32 apart are met in runs
of eight, along both axes. The filter runs in this order. The group then sorts by the rules above. `units/area_order.h`
holds this order for the queries and for [the Amulet of Recall](stock-item-spells.md#amulet-of-recall), which
brings its units in it.

The area queries leave out units `ShowUnit` hides and those with Locust, before the filter. An invisible ward or trap is
in: 1.29.2's `GroupEnumUnitsInRect` found a Sentry Ward (`summon-spots.j`,
[#3158](https://github.com/saschb2b/open-work-work/issues/3158)), ours left it out with the hidden ones, whose render flag
it shares. Not measured: `IsUnitHidden` for a ward, and a ward a script hides. Test: `wc3_group_enum_area.*`.

## Gaps

- The exact number of free places differs by a few units from map to map (first table). What a creep frees is not read
  from the game.
- 1.29.2 also frees a few single places as temporary objects end. One to four units of a large batch then stand apart
  from the rest there and not here.
- In 1.29.2 a unit that walks into a cell is met before the units already in it. Here it keeps its age.
- The order `GroupEnumUnitsSelected` meets units in is not measured. It follows the entity order.

## Reproduce

`python3 tools/oww.py parity NAME --ensure --stock MAP` with these probes:

| Probe | Result |
|---|---|
| `group-order-timing` | 5 of 5 rows match, none of these 5 did before |
| `group-cells` | 7 of 8 rows match. The last is the unit that left its cell and came back |
| `group-cohorts` | 4 of 7 rows match. The others differ in the place of units 25 to 27 |
| `group-ids` | 6 of 20 rows match. The others differ by the single places and the length of the first run |

`wc3_group_member_order.*` covers each rule.
