# Reinforcement streams

How units sent one after another to one point stand once they arrive, as a Footmen Frenzy barracks sends them
(issue [#2888](https://github.com/saschb2b/open-work-work/issues/2888)). They pack round the point, whether ordered
to Move or to Attack. The code is `move_leg_queue` in `games/warcraft-3/game/skills/s_move.c`, the tests are in
`games/warcraft-3/game/tests/t_crowd_stream.c`. [Arriving at a crowd](move-crowd-arrival.md) has the settling rule,
[crowd melee](crowd-melee.md#the-march) the queue.

## What 1.29.2 does

`tools/parity/probes/crowd-stream.j` makes 24 Footmen on Lost Temple's lane, one every 0.6 s, and orders each 1600
along the lane to the same point. 12 s after the last one was made (two identical retail runs):

| Order | 1.29.2: farthest, mean from the point | Open Work Work before | now |
|---|---|---|---|
| "attack" | 193, 123 | 797, 293 | 291, 151 |
| "move" | 195, 122 | 288, 156 | 288, 156 |

## The single file

The attack-moves stood in a line away from the point. Two rules met:

- **The queue.** An attack-mover queues behind a mate attack-moving to the same point instead of stepping round it
  ([the march](crowd-melee.md#the-march)). A mate parked at the crowd ([#2829](move-crowd-arrival.md)) keeps its
  attack-move, so it still counted as walking. So did one stalled at the crowd, for the 0.8 s before it parks.
- **The settling chain.** The unit queued there made no ground and touched a settled ally for its own point, so it
  parked as well, and the next one queued behind it.

The chain alone does no harm. A plain Move settles by the same `S_MoveCrowdTouchesSettled` and packs, because it
slides round the settled unit during its own 0.8 s. The fix is in the queue: **nobody queues behind an attack-moving
mate that is parked, or stalled in contact with the settled crowd on its point.** The arrival goes round it. A mate
held up anywhere else is still queued behind, so the march files out as before. Move never had such a mate and is
unchanged.

## Measured

`python3 tools/oww.py test wc3-engine 'wc3_crowd_stream*'`: 32 units, every other one ranged, attack-move to a point
while a fight goes on 900 beyond it. The counts are the same in every run. Times are the median of 5 alternating
runs of the debug build on a Core Ultra X7 358H with other work running (load 8 to 11).

| | Before | Now |
|---|---:|---:|
| Farthest from the point: single file | 1862 | 386 |
| Block of 8 x 4 | 702 | 489 |
| Through a gap 192 wide | 897 | 320 |
| Detour searches while arriving: file, block, gap | 0, 0, 1 | 0, 0, 1 |
| Pathability checks while arriving: file | 124,171 | 154,818 |
| Block | 102,538 | 144,189 |
| Gap | 674,059 | 693,864 |
| Tick while arriving: file, block, gap | 0.77, 0.79, 0.82 ms | 0.80, 0.81, 0.84 ms |
| Settled, 5 s: detour searches, checks (file) | 0, 1,560 | 0, 1,900 |
| Raid of 6 Footmen 450 from the point: units of the file that swing within 10 s | 4 | 29 |
| Mean time to the first swing, 10 s for a unit without one | 9.1 s | 4.2 s |

The extra checks are the arrivals' way round the crowd. What [#2829's settling](move-crowd-arrival.md#measured-mass-crowd-impact)
saved stays saved: 100 Footmen after their fight make 0 detour searches and 3,432 checks in 30 ticks (3,414 before).
On the 1,000-unit stress map (`make_stress_map.py --cap 1000 --wave 20`, `oww.py tick --roc --ticks 900 --warmup 300`,
release) the two undisturbed runs of each build have a median tick of 29.5 and 30.2 ms before, 31.0 and 30.6 ms now.
Its waves fight in the open and seldom settle, so it measures the cost of the queue's new test, not the packing.

## Not matched

- 1.29.2 packs tighter, for both orders (193 against about 290).
- 1.29.2 ends the order of every arrived attack-mover. Open Work Work's outer units keep theirs while parked, so they
  can step up when a gap opens ([#2829](move-crowd-arrival.md#beyond-retail-mass-crowd-settling)).
