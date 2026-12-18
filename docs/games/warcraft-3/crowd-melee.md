# Crowd melee

How a blob of melee units fighting another blob files out, meets the enemy and packs behind its front line. The
ordered units queue behind the groupmate ahead instead of swerving round it. The fronts stop where they meet. The
units at the back wait, go round the line, or turn to an enemy they can reach, and none of them paces back and
forth. The code:

- `games/warcraft-3/game/skills/s_move.c`: `move_leg_queue`, `move_chase_blocked`, `move_chase_hold`, `M_ChaseCrowded`.
- `games/warcraft-3/game/skills/s_attack.c`: `attack_retarget_nearer`, `attack_retarget_in_crowd`.
- `games/warcraft-3/game/units/g_ai.c`: `G_FindNearerEnemy`, `G_FindOpenEnemy`.

The tests are in `games/warcraft-3/game/tests/t_crowd_melee.c`.

## Choosing the first target

Run `python3 tools/oww.py parity tools/parity/probes/acquire-fortified.j --record` on Lost Temple.
Each Water Elemental reports its first `EVENT_UNIT_ACQUIRED_TARGET` before movement and damage can obscure
the choice. A Footman at (350, 70) competes with one nearer unit at (200, -70). These are the winners in 1.29.2.

| Attack removed from | Siege Engine | Farm | Guard Tower | Demolisher | Footman |
|---|---|---|---|---|---|
| Both | Far | Far | Far | Near | Near |
| Near only | Far | Far | Far | Far | Far |
| Far only | Near | Far | Near | Near | Near |
| Neither | Far | Far | Far | Near | Near |
| Neither, far paused | Near | Far | Near | Near | Near |

To isolate armor, repeat with `--import war3map.w3u=FILE`. Use version 2 original-unit string modifications
of `udty` to `large` for hmtt, hhou and hgtw and `fort` for ocat, hpea and hrif. The disarmed Siege Engine
and Demolisher swap outcomes. Both buildings keep theirs. The armed Demolisher now loses to the active
Footman too. This rules out a fixed preference against mechanical units or a sort on UnitData.prio.

For attack-move, add `call IssuePointOrder(u,"attack",x+600,y)` immediately after registering the acquisition
event in `PK_Test`. In 1.29.2 all 25 first choices stay the same. The old attack-move scan always chose the
near unit, missing 13 pairs including the Farm beside a paused Footman (pair 21, zero-based).

`ai_acquire_priority` models these choices within each existing bot or creep priority. Active ordinary units
that can hit back come first. Unarmed or paused structures and Fortified targets come last. Distance decides
within a group. Standing and attack-move scans share the ranking. Only standing scans add collision reach.
Explicit target orders, chase retargeting and the choice of a distant structure to walk toward keep their own rules.

In `ally-defend.j` (#2313), register `EVENT_UNIT_ACQUIRED_TARGET` on each N unit in `Ad_Scene` before
comparing damage. With `ad_pick` 4 all three take the paused Footman first in both engines. With 7 all three
take the Farm first. Retail N0 then takes the Footman at 4.304 s and hits it at 5.554 s. That second choice
is missing here. The first Farm hit alone cannot diagnose the switch. With 5 retail logs no automatic pick
before the scripted order at 10 s. Here N0 takes the Footman at 5 s.

Logging positions every half second in scene 7 puts N0 at (−3918, −1287) at the retail switch,
187 from the Farm and 305 from the Footman. Here N0 stays at (−3925, −1303) and swings at the
Farm. The Footman is farther away in both games. A smaller distance margin cannot explain this switch.

Check summon placement before changing priorities for #1834. In `hero-effects-human.j` round 4, register
`EVENT_UNIT_ACQUIRED_TARGET` on the Water Elemental in `Sum`. In areas 0 and 1 it starts 272 ahead of the
caster at Y −48 in retail and −16 here. Set `SetUnitY(u,-48)` in area 0 and `SetUnitY(u,-16)` in area 1
in that callback. Both engines then take the Gryphon in area 0 and the Footman in area 1. In the unmodified
`hero-effects-neutral2.j`, Bear and Quilbeast now each hit the ordinary Footman 41 times in area 0.

For a switch after acquisition run `python3 tools/oww.py parity tools/parity/probes/acquire-swap.j --record`.
The first target A moves from 200 to 450, 600, 750 or 900 at 1.5 s. B moves from 700 to 200.
In both games the Witch Doctor and Berserker switch at 750 and 900, the Water Elemental switches
at all four distances and an explicit Attack stays on A. The Water Elemental used to follow A at 450.
The acquisition sequence matches on all 16 rows. Travel distances and some swing counts still differ.

Set `sw_wind` to true to move A at the first attacked event and leave B alone. Read A's life at 2.3 s.
The Witch Doctor hits through 750, the Water Elemental through 600 and the Berserker through 750.
Both games miss at the next distance in each row. A mobile missile attack uses the weapon buffer
while the shot is pending. Between shots it can reconsider an unreachable enemy at base range on its
normal scan. Applying the windup change to stationary towers also cost two tower returns in
`unit-detection.j`, so their existing range check stays separate.

## Approaching a stationary Hero

`tools/parity/probes/hero-approach.j` sends a Paladin, Blademaster, Tauren Chieftain and Footman toward a Paladin
on Hold Position. Each tries Attack and Attack Move, first in the open and then with three paused friendly Footmen
in the way. All 16 land a hit in 1.29.2. The Blademaster comes around the south end of the line and lands at
1.9 and 2.1 seconds. Open Work Work used to miss both hits and the Footman's direct attack for the full six seconds.

The Footmen can retain an attack walk while paused. A travel move and movement record alone therefore cannot tell
a follower whether the body ahead can advance. Waiting for that body's blocked frame count to grow can last forever.
`move_body_travelling` counts paused walkers as standing for the detour, chase wait and crowd queries. The same
Blademaster now lands at 1.8 and 2.0 seconds. The route and timing still differ. The engine regression in
`t_melee_approach.c` also checks that the attacker reaches normal melee range.

`tools/parity/probes/hero-point-repeat.j` aims at the held Paladin's own point from 500 away. At 0.5 s
intervals a fresh order replaced the chase with a walk until the next acquisition scan. The attacker could
lose the entire interval and never hit. `order_attackmove` now scans again when given the same point during
an active attack-move. After publishing the order, `unit_issue_point_order` lets a ready unit swing. Starting
the swing earlier would release movement before the group speed is installed. A resumed walk after losing
a target has no goal entity and keeps the usual scan schedule.

At 2 s with half-second orders the target has 624 of 650 life in both engines, previously 650 here. Orders
every 0.1 or 0.3 s still interrupt the Paladin's 0.433 s windup. With 0.1 s orders ours closes faster
(152 away along x at 5.5 s, retail 271). At 1 s intervals the number of hits still differs. The probe isolates
the order pattern. Footmen Frenzy Free For All v7.60 checks for idle Heroes every 3 s and its control point
logic checks for an ongoing fight before reordering, so the probe does not establish which path ran in a match.

On `a35b3c0fc`, three native runs of 2,000 ticks used a private copy of Footmen Frenzy Free For All
v7.60 with its own initialization triggers and AI. Use a local lobby with one human and five Normal
computers on separate teams, one Hero, middle income on, All Pick, unique Heroes and Experienced.
Record point orders, attacks on the test Hero and damage sources separately. Spells such as Death Coil
also deal damage. The control was an added Player 0 Paladin on Hold Position at (0, 0), healed every
half second. No probe issued an order to a computer Hero.

With the Paladin added at 70 s, only a ranged Hero swung at it in the first run. In the second,
the melee type `H032` swung from (-148, -66) and dealt 8. Several units had that type and owner,
so those events cannot establish a single Hero's route. Adding the Paladin at 10 s in the third run
caught two melee approaches. The Death Knight (`U002`) attack-moved
to (-242, -167) and the Crypt Lord (`U005`) to (-127, -174). They first swung at the Paladin from
(-141, -64) and (163, -71), followed by 22 and 35 damage from those positions. They started 49 and 19
swings at it respectively. The Paladin stayed at the origin in all 381 half-second samples. This run
did not reproduce continuous circling. Hero selection varies, and the added target differs from a
player's purchased Hero.

## What 1.29.2 does

`tools/parity/probes/crowd-melee.j` sets up two blocks of 24 Footmen on Lost Temple's open lane (y -2880), 6 deep, 4
wide and 72 apart, at x -3400 for Player 0 and x -1600 for Player 1. The players are enemies. Each block is
attack-moved by `GroupPointOrder` to the other's start. `GroupPointOrder` orders only 12 units of a group, in both
engines. The other 12 stand and acquire whatever comes within 500. Life is topped up every 0.1 s, so nobody dies, the
front holds and the rest pile up behind it. Damage rolls cannot make two runs differ: two retail runs gave the same
trace.

A reversal is a 0.1 s step more than 120 degrees off the unit's previous moving step, both at least 3 long.
`tools/parity/crowd_metrics.py` counts them.

The fighters are the units that swung; deep and long are their spread across and along the lane at 25 s.

| 25 s of the probe | 1.29.2 | before #1416 | after #1416 | after #1656 | after #1690 | now |
|---|---|---|---|---|---|---|
| Reversals, all 48 units | 17 | 365 | 51 | 20 | 19 | 7 |
| Reversals in the first 2.5 s, before contact | 1 | | 10 | 0 | 0 | 0 |
| Units with 5 or more, the worst unit | 1, 8 | 11, 85 | 4, 7 | 0, 4 | 0, 4 | 0, 2 |
| Mean path walked | 670 | 1566 | 835 | 565 | 574 | 570 |
| Units that swung by 5 / 10 / 15 s | 14 / 29 / 33 | 14 / 22 / 22 | 15 / 28 / 30 | 11 / 30 / 30 | 15 / 27 / 29 | 11 / 26 / 29 |
| Player 0's fighters: deep, long | 199, 1104 | | 466, 678 | 325, 608 | 129, 827 | 216, 889 |
| Player 0's front past Player 1's | 56 | | 333 | 188 | 0 | 95 |

How each engine plays it:

- **1.29.2** files the ordered half of Player 0's block out round its standing half row by row: each Footman stands
  0.2 to 1.3 s until the one ahead has moved off, the outer ones first, then walks. Where the two blocks meet, both
  fronts stop: from 4 s on no Footman moves along the lane, and the crowd only spreads across it, into a front line
  about 1100 long and 200 deep, pairs facing off along it. Its reversals come in the 2.5 s after contact; after that
  the crowd stands and steps on as gaps open.
- **Open Work Work before #1416** kept a compact, interleaved clump about 500 tall. Its back units paced: a Footman
  whose target stood behind its own fighting line walked 110 north along the line, found that side blocked, took the
  free side, walked 110 south and did it again every 0.5 s for the whole fight. Each tick it moved, so nothing
  counted it stuck: the detour round standing bodies ([move-unreachable-goal.md](move-unreachable-goal.md)) only
  re-searches after a stall, and Attack never fed the stall counter that Move, Patrol and Repair feed.

## The march

Open Work Work set every ordered Footman off at once. One whose way was blocked by the groupmate ahead, itself just
starting, swerved round it, then back, as the mate moved: 10 reversals on Lost Temple and 24 on the flat test map in
the first 2.5 s, where 1.29.2 made 1.

- **A walker on a leg queues behind a mate of the same leg** in its way (`move_leg_queue`), as a zero-collision walker
  closes up behind another (#969). It keeps its heading and steps up to the mate (`move_partial_step`) instead of
  taking the slide fan's side step.
- **A mate of the same leg** is the same player's walker on the same group leg (`movement_t.group_move_id`) or, for
  `GroupPointOrder`'s attack, which is issued unit by unit, attack-moving to the same point.
- **It queues only behind a mate that walks its way:** ahead of it, its own heading less than 90 degrees off this
  walker's, no slower, and not blocked for `MOVE_CLOSE_UP_PINNED` (2 s). The mate's heading counts, not its goal: an
  outer Footman going round its block's standing front walks across the leg's line, the way the inner one behind it
  wants to go.
- **Nobody queues behind a mate that has arrived:** one parked or stalled at the crowd on its point is walked round.
  Queued behind it, a stream of reinforcements stood in a [single file](crowd-stream.md#the-single-file).

## The front

Open Work Work's chasers kept the target they acquired at 500 and walked round the enemy's flank or between its
fighters to reach it, so the two sides mixed into a clump 466 deep, Player 0's front 333 past Player 1's. And its
attack-moved blocks came in as narrow as they started: `GroupPointOrder`'s attack went unit by unit to the bare point,
where 1.29.2 spreads the block over the move's grid on the way.

- **`GroupPointOrder`'s attack stands in the move's grid** (`S_MoveScriptGroupOrder`), as a player's attack-move does
  ([formation movement](formation-movement.md#attack-move)). `tools/parity/probes/group-attack-spread.j`, 12 Footmen
  in a 3 x 4 block 1800 from the point on Lost Temple's lane, 10 s after the order:

  | Order | 1.29.2: mean from the point, across | Open Work Work before | now |
  |---|---|---|---|
  | `GroupPointOrder` "attack" | 224, 571 | 102, 192 | 225, 564 |
  | `GroupPointOrder` "move" | 224, 582 | 225, 564 | 225, 564 |

  The block widens to about 570 before it meets the enemy, so the front starts that wide instead of about 370.

- **A chase the unit began itself takes an enemy clearly nearer** (`attack_retarget_nearer`). On its acquisition
  interval (`G_ShouldAcquireThisFrame`, 500 ms), a chase whose target is out of reach takes the nearest enemy at least
  `AI_RETARGET_MARGIN` (100) closer than the target (`G_FindNearerEnemy`), as a creep's chase does
  ([neutral creep guard](neutral-creep-guard.md#when-the-target-runs-out-of-reach)), if that enemy stands within its
  weapon's range and range buffer (340 for a Footman). That is the enemy it meets on the way. A unit whose target
  fled does not drop it for another it would have to walk to: an Ogre whose Paladin was moved 1100 away kept chasing
  it, though another Paladin stood 390 off (`wc3_bot_ward_timing`).
- **Begun itself** means acquired while standing, on an attack-move, a patrol or a follow, or answering a hit:
  `unitOrders_t.attack_ordered` is false (`attack_may_retarget`). An `Attack` order on a unit sets it
  (`order_attack_internal`), and that chase keeps its target. The field is saved (version 244). A camp's creep keeps
  its own rule, which takes its assailants first and never retargets a lured creep.

- **A standing unit acquires to the enemy's edge**, a player's as a creep's (`ai_find_enemy` in `g_ai.c`): the
  acquisition range is measured between the two bodies' collision edges, not their centres
  ([neutral creep guard](neutral-creep-guard.md#walking-into-range)). `tools/parity/probes/acquire-walk-in-player.j`, a
  standing Footman of player 1 (acquisition 500, collision 31) and 30 Peasants (16) walking in from 700:

  | | 1.29.2 | Open Work Work before | now |
  |---|---|---|---|
  | distance at acquisition | 458 to 537 | 415 to 491 | 453 to 529 |

  `t_idle_acquire_edges.c` checks the boundary, 547 for a Peasant and 562 for a Footman.
- **A group order reaches 12 units**, so `crowd-melee.j`'s blocks of 24 attack-move only half of each; the rest stand
  until the fight comes within their reach. `tools/parity/probes/crowd-melee-all.j` orders all 24 of each block, in
  two groups of 12 (see [the clash](#the-clash)).

## The rule

- **A chase counts its stall.** Within `MOVE_CROWD_REACH` (512) of its target, a chaser that does not beat its
  closest distance to the target counts as stalled, whether it walks or not (`move_chase_blocked`, the counter Move
  uses at the crowd on its point, [move-crowd-arrival.md](move-crowd-arrival.md)). A new target starts the count
  afresh.
- **Stalled, it looks for a way round.** After `MOVE_SETTLE_FRAMES` (0.8 s) the bounded detour round standing bodies
  (fighters, idle units, structures; walkers are not counted) is searched again, at most every
  `MOVE_DETOUR_RETRY_MS` (0.5 s). A route round the end of the line is taken: that is how the back ranks flow round
  the flank.
- **No way round: it stands.** A stalled chaser whose straight way is shut by standing bodies and that has no detour
  stands until the next retry (`move_chase_hold`), facing as it was and keeping its order. That is retail's
  stop-start, not a pace.
- **A chase the unit began itself turns to an enemy it can reach.** Every 0.8 s of a stall, the chase looks at its
  target. If standing bodies shut the straight way to it, the chase takes the nearest enemy within acquisition range
  whose straight way is open (`G_FindOpenEnemy`, `M_ChaseCrowded`). An `Attack` order on a unit never switches.
- **What stays.** The turning, the speed-priority slide, standing aside ([move-yield.md](move-yield.md)), a group's
  regroup and a Move's arrival at a crowd are as they were. Only an Attack walking to a unit takes these rules.

## Choices behind it

Techniques from RTS and crowd-simulation work, and why they were taken or left:

- **Retarget when blocked, with a "reachable" test.** Taken. Melee units that keep a target they cannot reach sit
  idle; switching to a reachable one is what fills the line. A path search per candidate is too dear, and "is it
  reachable" through allies gives false positives, so the test is a straight line clear of standing bodies, asked
  only after a stall.
- **Stall by lack of progress, not lack of motion.** Taken. Motion alone kept a pacing unit "unstuck" for good.
- **Stand when there is no way.** Taken. It is how Age of Empires' unit movement and 1.29.2 itself behave.
- **Queue behind the unit ahead instead of overtaking it.** Taken for groupmates. It is what 1.29.2 does at the start
  of a group's walk, and a follow-the-leader rule cannot jitter: the follower either steps up or stands.
- **Attack what you meet.** Taken for chases the unit began itself: a nearer enemy, by a clear margin, replaces a far
  target. It keeps both fronts where they met, as in 1.29.2, and lets nobody walk past an enemy to reach another.
- **Committing to a side.** Already in `unit_desired_heading` (the held side, #686). It does not stop the pace,
  because each side really is blocked in turn; the stall rule does.
- **Pushing idle allies, RVO/ORCA or boids separation.** Left out. They are the furthest from 1.29.2: retail units do
  not shove each other. ORCA also freezes in dense symmetric crowds, and separation forces cancel the seek force of
  a surrounded unit.

Sources: Dave Pottinger, "Coordinated Unit Movement" (Game Developer, 1999); the 0 A.D. unit motion source
(`CCmpUnitMotion_System.cpp`); "Boids for RTS" (jdxdev, 2021); the Legion TD 2 pathing and targeting notes.

## The clash

`crowd-melee-all.j` is the clash as a player meets it: both blocks of 24 attack-moved whole, in two orders of 12.
1.29.2 recorded twice, identical:

| 25 s of the probe | 1.29.2 | before | now |
|---|---:|---:|---:|
| Reversals, all 48 units | 35 | 75 | 29 |
| Of those, 2.5 to 5 s, 5 to 7.5 s (the blocks meet) | 5, 17 | 53, 16 | 15, 10 |
| Units with 5 or more, the worst unit | 2, 5 | 4, 7 | 1, 5 |
| Units that swung by 5 / 10 / 15 / 20 s | 23 / 41 / 46 / 48 | 29 / 45 / 48 / 48 | 17 / 42 / 48 / 48 |
| Front length, Player 0 and 1 | 1399, 1366 | 1136, 1176 | 1210, 1247 |
| Fighters deep, Player 0 and 1 | 196, 331 | 311, 294 | 209, 211 |

At the meeting 1.29.2's blocked Footman stands, 0.3 to 0.6 s, then walks one way round for several steps and turns
in: the re-path that `path-requeue.j` measured for one walker
([unit placement cells](unit-placement-cells.md#path-requests)), served from the crowd's shared budget. Open Work
Work's stepped aside for one tick and back the next. Now a walker with a body waits at the unit in its way before it
slides round it (`move_wait_at_blocker` in `s_move.c`, called from `unit_desired_heading`):

- **At a standing unit** it stands and asks for a new path from the budget (`move_path_granted`); once served, the
  detour search round the standing bodies (`move_idle_detour_steer`) is due at once. It asks once per
  `MOVE_DETOUR_RETRY_MS` (500 ms): blocked again on its new way within that, it slides as before. An attack counts
  the 500 ms from that search, so one following its detour route asks again at each stop and stands while standing
  units shut its way; a point move counts them from its request and walks round, as 1.29.2's walker left a U of
  paused units ([#1828](https://github.com/saschb2b/open-work-work/issues/1828),
  [path requests](unit-placement-cells.md#path-requests)). Counted from the request for attacks too, the clash's
  Footmen paced behind their fronts: 64 to 70 reversals and 44 of 48 engaged at 15 s. A walker within
  `MOVE_CROWD_REACH` of its own point does not ask: the crowd standing there settles it (`move_at_goal_crowd`,
  `t_move_crowd_settle.c`), and waiting there kept a block moved onto one point walking past its 5 s.
- **A chaser behind a walker going its way** (headings less than 90 degrees apart) stands while that walker moves and
  is not pinned (`MOVE_CLOSE_UP_PINNED`): the Footman behind its block's front rank steps on as the rank does.
- Zero-collision walkers keep their lanes ([#969](https://github.com/saschb2b/open-work-work/issues/969)).

Tried and dropped: standing a chaser instead of any detour or slide that turns it back on itself took the clash to 7
reversals, but 15 Footmen never reached the fight (33 swung) and the front shrank to 1000. Not counting a chaser on
its detour as stalled left a chaser walled off by a ring walking round it for good
(`an_attack_moving_chaser_walled_off_from_its_target_turns_to_an_open_enemy`).

## Not matched yet

- **The length of the front** in `crowd-melee.j`. 1.29.2's line reaches about 1100 across the lane, Open Work Work's
  about 890, so 29 Footmen swing where 1.29.2's 33 do. In the clash it is 1210 against 1400, and the first contacts
  come later (17 swung by 5 s against 23). Most of the gap is the standing halves of the blocks: 9 of
  Player 0's 12 join 1.29.2's fight and 5 join Open Work Work's, whose fronts meet about 40 farther from them. Reaching
  to the enemy's edge did not change that scene.
- **The margin** `AI_RETARGET_MARGIN` is a guess shared with the creep's chase; no data file states it.
- **An `Attack` order on a walled-off unit** circles the wall, gaining a few units now and then, as before.

## Running it

```sh
python3 tools/oww.py parity tools/parity/probes/crowd-melee.j --record   # retail twice, then Open Work Work
python3 tools/oww.py parity tools/parity/probes/crowd-melee.j            # Open Work Work again, retail from the fixture
python3 tools/parity/crowd_metrics.py build/parity/crowd-melee/comparison.json
```

The comparison never matches row for row (two engines' crowds differ in every position), so the tool's exit code is
1. Read the metrics. `t_crowd_melee.c` plays the same scene on a flat map. Before the change its worst Footman
reversed 40 times; after #1416 6 times and now 5, against 1.29.2's worst of 8 on Lost Temple. Its blocks reversed 24
times in the first 2.5 s before the queue rule, now once each.
