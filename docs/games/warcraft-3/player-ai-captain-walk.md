# The Walk Of A Computer's Attack Captain

1.29.2's attack captain is no unit, but it has a place on the map and walks: from its home to its goal, to the enemy its
group fights and home again. `CaptainIsHome`, `CaptainAtGoal` and `CaptainRetreating` answer for the captain, not for
its units. Open Work Work had no such place and asked where the members stood, until
[#2139](https://github.com/saschb2b/open-work-work/issues/2139): a captain that had lost its group was never home again,
and community AIs such as AMAI wait for that ([below](#what-amai-does-with-it)). How it keeps its group together is in
[its group](player-ai-captain-group.md), whom it fights, what its group is told then and what ends that in
[its fight](player-ai-captain-fight.md), when it is outweighed and which orders fire in
[the captain, measured](player-ai-captain-measured.md). The natives themselves are in [player AI](player-ai.md).

## Measured in 1.29.2

Plunder Isle, Player 2 a computer with an AI script of the probe's own. Points are relative to its start location. Home
is (-500, 250), the units start at (-1100, 330) and the goal is (-2300, 450) unless said otherwise. The probes are
`ai-captain-*.j` with their `.ai` in `tools/parity/probes/`, each with its command in the header. The captain's place is
read from the widget that `AddAssault`'s `move` order names.

### What it answers

`ai-captain-place.j`, `ai-captain-goal.j`:

| Native | True when |
|---|---|
| `CaptainIsHome` | the captain is up to 710.6 from its home (yes at 688 to 704, no from 711), with or without units |
| `CaptainAtGoal`, sent out | it is up to 291.5 from its goal (yes at 239 to 286, no from 297), whoever it fights there |
| `CaptainAtGoal`, not sent out since `CreateCaptains` | the same, and the goal is the home it got then (`ai-captain-init.j`) |
| `CaptainAtGoal`, otherwise | as `CaptainIsHome`, for the home it had when it last turned there (`ai-captain-new-home.j`) |
| `CaptainRetreating` | it runs home from a fight, won or lost, until it is within 500 of its home and half of the group is [near it](player-ai-captain-group.md) |
| `CaptainIsFull` | `InitAssault` ran and no `AddAssault` since came up short. Later losses change nothing |

The two distances follow from how its code checks one (0xad2210): distance² ≤ 2 · range² + 5000, with 500 for the home
and 200 for the goal.

### Its walk

`ai-captain-place.j`, `ai-captain-sent.j`:

- It goes at the speed of its slowest member (270 for Footmen, 320 for Gryphon Riders, which it follows in a straight
  line) and at 522 without one. When the last one is released or paused it keeps the pace it had until its next order
  (0xad24b0). The last one's death ends its walk, but for the first 700 from its home
  ([the rule](player-ai-captain-measured.md#group-retreat)).
- It waits for a member that is [not near it](player-ai-captain-group.md): it goes slower then and in a melee script comes
  to its group. Units it has only just got are not near before its next look, so sent out in that moment it stands beside
  one of them at once, 304 or 654 away.
- It stops within 200 of its goal. With nobody to fight there it turns home at once, from an invulnerable Farm too
  (`ai-captain-goal.j`): every member gets `move`, and `CaptainRetreating` stays false. Without units it is home 0.1 to
  0.2 s later. One that is at home at its goal already stays there with them (`ai-captain-new-home.j`).
- On the way back it stops within 500 of its home. Members nobody could route to a goal in the wood gave up beside it,
  and the captain walked on through the trees.

### In a fight

[Its fight](player-ai-captain-fight.md) has whom it takes and what ends it. `ai-captain-goal.j`, `ai-captain-again.j`,
`ai-captain-next.j`, `ai-captain-pass.j`:

- It walks to within 200 of the nearest enemy its group fights, at its group's pace, and follows it to a target farther
  off (a Rifleman 765 away).
- After its last kill it runs ahead of its group at up to 522, with `CaptainRetreating` true. An enemy it has not taken
  yet does not count: when a Farm died about 500 ahead of it, with a Ghoul of its group there already, it went on to its
  goal.
- After `AttackMoveKill` it waits beside its target for as long as that lives, `CaptainAtGoal` true, and goes home when
  it is dead. A target that a trigger kills or removes while the captain is on its way still leaves it walking to the
  place. One that walks away gets the group sent after it once the captain has arrived where it was.

### What its natives change

`ai-captain-init.j`, `ai-captain-again.j`, `ai-captain-suicide.j`, `ai-captain-wood.j`, `ai-captain-pass.j`,
`ai-captain-goal.j`:

| Native | Effect |
|---|---|
| `InitAssault` | forgets the requests and nothing else: the group, its march and a retreat go on |
| `AddAssault` | counts the captain's own units first, then takes free ones, the newest first, from the trees too. Those nobody asks for stay and go along |
| | a new member gets 851974 and `move` on the captain, and once all are [near](player-ai-captain-group.md) at a look the whole group gets the order home. Without a new one nobody is ordered. One hidden with `ShowUnit` and artillery get only the 851974 and stay (`ai-assault-released.j`, `ai-captain-regroup.j`) |
| | that order home is `move`. Until the captain's first trip it is `AImove`, to the home `CreateCaptains` chose, whatever `SetCaptainHome` said since. A captain at rest goes along and stops within 200 of the place |
| | a Ghoul with lumber in its hands is neither taken nor counted. It gets 852660, brings the lumber home, stands there with 851974 and is taken by the next call. Each call until then tells it again, one that stays short without `SetIgnoreInjured` twice, as its second pass looks at everybody anew (0xabaeb0, `ai-wood-threat.j`) |
| `HarvestWood`, `HarvestGold` | a pass takes the newest workers first, out of the group too: on the march, at the goal and on the run home. After `SetSlowChopping(true)` it leaves the group alone, and [while the town has an attacker](player-ai-home-army.md#ghouls) it takes no Ghoul |
| `CaptainAttack`, `AttackMoveKill`, `AttackMoveXY`, `SuicidePlayer` | send it out, also in the middle of a retreat. Nobody gets the order again who is on it already, to a point less than 200 from the new one |
| `AttackMoveKill` for the unit it goes for already | nothing, also when that has walked off (0xac9640). common.ai repeats the call every three seconds |
| `CaptainGoHome` | turns it round without `CaptainRetreating`. Ignored while `CaptainIsHome` is true and in a retreat |
| `SuicidePlayer` | one `AImove` for the whole group: to the point of `SetStagePoint` first, then to the target, and home once that is dead |
| `SetCaptainHome` | the home. A group that rests, walks or fights 1400 from the new one goes on with that, and goes back to where it stood after a fight. At rest each of them gets the captain's last order on the captain once (`ai-captain-new-home.j`) |
| | a captain without a group that stands over 710.6 from it is there at once, a nearer one stays (0xad1d00). After `SetGroupsFlee` one whose group is [too weak or too small](player-ai-captain-measured.md#group-retreat) runs there as from a lost fight |
| `TeleportCaptain` | puts it on the free cell at the point. At rest it stays there, under way it walks on from there |
| `ResetCaptainLocs` | the town's home again, and the captain at it |

### Its home without SetCaptainHome

No melee script calls `SetCaptainHome`. `ai-captain-town.j`, `ai-captain-homeless.j`: the attack captain is at home 300
from the main hall, directly away from its Gold Mine: (-199, -224) with the mine at (512, 576), (245, 172) at the other
start, the same for a Town Hall, a Great Hall and a Tree of Life. The home is chosen when `CreateCaptains` runs. The
defence captain's, where [new units walk](player-ai-unit-homing.md), is the middle of hall and mine.

- A computer whose AI starts without a hall is at home at the Gold Mine in reach of its player's start, also once it has a
  hall 3685 from any mine. With no mine in reach it is at the start itself (0xac8290).
- With a hall that [works no mine](player-ai-gathering.md#towns-and-mines) as the AI starts, as in many a campaign, both
  captains are at that hall. This is read in its code (0xac7e90, 0xac822a) and not recorded. Ours held the nearest mine of
  the map for that hall's, however far, and units gathered halfway there
  ([#3395](https://github.com/saschb2b/open-work-work/issues/3395)).

The computer itself is at home there too from then on (0xabd160), whatever `SetCaptainHome` and `ResetCaptainLocs` do, and
its [way to an expansion](player-ai-expansion.md#which-mine-it-takes) begins there. When a hall within 707 of that place
falls (0xac1960), the computer moves to the hall it made last of those it still has, and both captains' homes with it.
Without another hall nothing changes. Recorded with `ai-captain-second-home.j`, 0.1 s after the main hall fell: the captain
is away from home, and `CaptainGoHome` sends its group to the second hall. Ours gives the computer a home as its AI starts
as well, for a script that asks for an expansion without `CreateCaptains`.

## In the engine

The state is `botCaptain_t` in `ai/bot_state.h`, and `ai/bot_captain.h` declares what the sources share:

- `ai/g_bot_captain_walk.c`: the walk (`G_BotCaptainWalk`, once a frame before the script runs) and the answers. The
  captain asks for the same flow field as its first living member, so it costs no route of its own, and goes straight
  where that field ends. `CM_FlowEndForRadiusFlags` tells it where that is, from terrain and buildings alone as the
  field does. The nearest point that is free of units too can lie elsewhere, and finding it copies the whole path map
  ([#3394](https://github.com/saschb2b/open-work-work/issues/3394)).
- `ai/g_bot_captain_orders.c`: what its group is told.
- `ai/g_bot_captain_stray.c`: [who of them is not near it](player-ai-captain-group.md#in-the-engine).
- `ai/g_bot_captain_home.c`: the homes, a lost hall (`G_BotHallLost`), `TeleportCaptain` and `ResetCaptainLocs`.
- `ai/g_bot_assault.c`: who is in the group.
- `ai/g_bot_captain.c`: [its fight](player-ai-captain-fight.md#in-the-engine).
- `ai/g_bot_home_army.c`: what differs for [the defence captain](player-ai-home-army.md), which walks in the same way.

A running AI's captain is [saved](save-load.md) with its place, pace and target.

Tests: `t_captain_walk.c`, `t_captain_group.c`, `t_captain_home.c`, `t_bot_harvest_races.c` and `t_home_army_wood.c` (the
harvest pass) and `wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`.

## What AMAI does with it

The retreat job of [AMAI](player-ai-amai.md) ends a retreat only once `CaptainIsHome` is true and calls `CaptainGoHome`
again until then. Ours wanted every member within 128 of the home and called an empty group never at home, so AMAI's
Human and Undead stayed in their first retreat for the rest of the game: over 380 and 220 tries in 20 minutes on Echo
Isles. Blizzard's own scripts wait for the same answers in `SleepUntilAtGoal`, which has no time limit, and build their
next wave with `InitAssault` while one may still be out.

## Left open

- `SuicidePlayer` without `SetStagePoint` sent a wave 2057 from its target by a point of its own 680 short of it, and
  one from 1260 straight at it. How 1.29.2 chooses is not known. Ours goes straight.
- `ClearCaptainTargets` changed nothing after `CaptainAttack`. After `AttackMoveKill` the group attacked the target's
  place 0.5 s later. Ours only forgets the target.
- 1.29.2 orders its group at its next look, up to 0.5 s after the script's call, ours at once.
- The two captains never share a cell in 1.29.2: with one home for both the attack captain stood 42 beside it. Ours puts
  them on the same one.
- A computer whose AI starts without a hall has its defence captain at the start's Gold Mine too (0xabd160). Ours has no
  defence captain there until it gets a hall.
