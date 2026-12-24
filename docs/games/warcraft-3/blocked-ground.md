# A unit on ground it cannot stand on

What happens to a unit that `SetUnitX` and `SetUnitY` put on closed ground, or whose ground a script closes under it
([#3126](https://github.com/saschb2b/open-work-work/issues/3126)). Measured in 1.29.2 with
`tools/parity/probes/blocked-setxy.j`, `blocked-setxy2.j` and `blocked-setxy3.j`. Code:
`games/warcraft-3/game/units/blocked_ground.c`. Tests: `wc3_blocked_ground.*`. `SetUnitPosition` is another matter: it
[looks for a free spot itself](pathfinding.md#jass-repositioning-setunitposition-vs-raw-xy).

## What 1.29.2 does

**An idle unit stays there for good**, also while it holds its position, is paused, turned, hit or moved again by
`SetUnitX`. Ours put it on the nearest free spot at the next step, up to 31 cells away, and only when its middle was on
a closed cell.

**Its next order moves it first, inside the call.** That is any order it takes: `move`, `attack`, `patrol`, `smart`,
`stop`, `holdposition`, `defend`, `heal`, `thunderclap` or a building's. An enemy it takes on by itself does the same. The
unit is put on the first free spot of [`CreateUnit`'s walk](custom-map-compatibility.md#footmen-frenzy) round its cell,
which ends after four rings here. A unit that stands half on closed ground counts too, and other units are in the way.

| Closed cells round the unit | Footman (31), Peasant (16) | Paladin, Rifleman, Mountain King (32) |
| --- | --- | --- |
| 1 | (0, -32) | |
| 5 by 5 | (-64, -96) | (-96, -128) |
| 7 by 7 | (-96, -128) | stays |
| 9 by 9, 13 by 13 | stays | stays |

Under the middle of a Farm it leaves too; in a Barracks, a Town Hall, a wood of nine trees, in deep water and at the
map's edge it stays.

**A unit that cannot leave** still shoots, heals and casts from there. Its `move` reads as its order right after the call
and is over within half a second, its `patrol` goes on without a step.

**A unit that was walking** when the script moved it leaves at once as well, and its order is over.

A flyer and a unit without collision are never moved.

## How ours does it

`CAbilityStop` hears every order a unit accepts and every fight it begins, and calls `G_LeaveBlockedGround`.
`G_BlockedGroundHolds` tells the walk (`move_steer_egress`) that there is no way out, and `G_HeldOrderIsOver` ends such a
`move`, as for a [building its own footprint holds](moving-buildings.md). `G_SettleRepositionedUnit` runs on the step
after a script moved a unit and only deals with one that was walking.

Two kinds of our units stand on closed ground by themselves and are left alone: a Human builder inside its site and a
Wisp in the tree it gathers. They [walk out](pathfinding.md#escaping-a-baked-footprint). In two games of computers, 12
minutes each with all four races, no other unit was ever on closed ground when its order came.

## Not matched yet

- Under a Farm the unit leaves to the other side, (80, -80) and not (-48, -80).
- `smart` at an enemy 100 away ends in 1.29.2 when the unit cannot leave. Ours stays on it.
- `defend` switches Defend here without an order that is heard, so the unit stays until its next one.
