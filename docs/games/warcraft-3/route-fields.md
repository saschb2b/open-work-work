# Waiting for a route field

A mover with no open line to its goal goes by a flow field ([lifecycle](pathfinding.md#flow-field-lifecycle)): the way
from each cell of the map to one goal, for one size of mover and one pathing mask. `server/sv_routing.c` builds one at a
time. On a 512x512 map that takes four or five ticks, so there are about 150 a minute for everybody. This page tells what
movers do until theirs is there, who gets the next one, how many are kept and what a fallen tree or a new building
changes.

## What leads a mover meanwhile

As long as there is no field to its goal, or only one from before the last change of the obstacles (`CM_FlowIsCurrent`), a
mover goes

1. straight to its goal if nothing is in the way now,
2. by the way it finds itself: a search within 48 cells, and once for each order a complete one
   ([many walkers](pathfinding.md#many-walkers-to-points-of-their-own)). It outlives a change if its remaining legs are
   still open (`move_local_route_open`),
3. by the field from before the change,
4. by a field that ends beside its goal (`CM_FlowBeside`): at most 1024 away from it on foot (`HEATMAP_NEAR`), and farther
   from the mover than from the goal.

With none of these it stands and says so (`CM_AwaitFlow`). A computer's captain, which is no unit, does the same without
the second way.

## Who gets the next field

Every mover asks for its field in each tick. `heatmap_job_start_next()` takes the oldest request of those who stand. The
oldest of those on their way comes when nobody stands, or after three others (`HEATMAP_PASSES`).

- A request that nobody has repeated for ten ticks (`HEATMAP_ASKED`) falls out. Its mover has got another order.
- Whoever stands also waits for the oldest request beside its goal. A captain calls its group to where it is about once a
  second, each time to another cell. The group would get in line anew each time, and with a dozen groups its turn never
  came.

## How many are kept

A field takes four bytes a cell, 1 MB on a 512x512 map. The first 16 slots are always there (`HEATMAP_CACHE_LEAST`).
Beyond them a new field takes the slot of the one that nobody has gone by for longest, if that is ten seconds or more
(`HEATMAP_IDLE`), else another slot: up to 64 of them, and 64 MB in all. With 16 for everybody, three of four new fields
in a game of twelve computers took the place of one that units were on their way by, and those stood.

## When the obstacles change

A tree that falls, a new building and one that is gone change the static pathing, and a field knows it as it was when its
build began. The field stays in use until the next one has taken its place. It leads from cell to cell only where the
mover fits now, so nobody walks into the new building. Where it leads nowhere the mover waits for the next one, because a
way may have opened since. A build that a change overtakes is finished all the same: a game of twelve computers seldom
goes four ticks without a change.

`CM_BakeStaticObstacles()` compares the cells before and after and leaves everything alone if none has changed. A
building that is begun or done keeps its footprint, and the wreck of one has none left to clear. In games of two and of
twelve computers that was about four in ten calls (152 of 341, 108 of 275 and 413 of 1,042).

Before [#3397](https://github.com/saschb2b/open-work-work/issues/3397) each call threw away all fields, the running
build, the queue and the ways the movers had found themselves, and everybody on a long way stood until the field was
built again.

## Measured

`tools/parity/probes/route-trees.j` sends four Footmen from each start location of `(4)LostTemple` to the next one and
fells trees far from their way, one every half second. The way they cover in 8 s without and in 8 s with that, and how
many tenths of the second 8 s they stand:

| | Without | Trees falling | Standing |
| --- | --- | --- | --- |
| 1.29.2 | 2125 to 2143 | 2110 to 2135 | 0 |
| Before | 2159 to 2160 | 1339, 540, 107, 53 | 30, 60, 76, 78 |
| Now | 2159 to 2160 | 2159 | 0 |

Twelve computers of the level Master on `(12)EmeraldGardens` for 12 minutes, with `wc3_route_wait_debug 1`. How long units
stood without a route, in seconds, with one rule after the other:

| | In all | Median | 90 % | 99 % | Longest |
| --- | --- | --- | --- | --- | --- |
| Before | 41,015 | 2.0 | 11.6 | 43.6 | 240 |
| Fields and ways outlive a change | 49,778 | 0.2 | 32.6 | 118 | 290 |
| Requests nobody repeats fall out | 24,992 | 0.3 | 7.6 | 16.9 | 58 |
| A field that ends beside the goal leads there too | 12,183 | 0.2 | 2.0 | 10.4 | 83 |
| Up to 64 are kept, and whoever stands comes first | 7,949 | 0.1 | 1.1 | 6.1 | 27 |

The first rule alone made it worse. Each change asked for all fields again, and before that they had only been built for
those who still asked. At most 28 fields were in use at once. The queue is as long as ever, 40 to 60 requests from the
sixth minute on, but most of those who wait in it are on their way.

`wc3_walk_on` in `t_walk_on.c` covers the rules through `G_RunFrame`.
