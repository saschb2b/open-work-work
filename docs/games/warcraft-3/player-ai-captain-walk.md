# The Walk Of A Computer's Attack Captain

1.29.2's attack captain is no unit, but it has a place on the map and walks: from its home to its goal, to the enemy its
group fights and home again. `CaptainIsHome`, `CaptainAtGoal` and `CaptainRetreating` answer for the captain, not for
its units. Open Work Work had no such place and asked where the members stood, until
[#2139](https://github.com/saschb2b/open-work-work/issues/2139): a captain that had lost its group was never home again,
and community AIs such as AMAI wait for that ([below](#what-amai-does-with-it)). When a group turns home from a fight
and which orders fire there is in [the captain, measured](player-ai-captain-measured.md). The natives themselves are in
[player AI](player-ai.md).

## Measured in 1.29.2

Plunder Isle, Player 2 a computer with an AI script of the probe's own. Points are relative to its start location. Home
is (-500, 250), the units start at (-1100, 330) and the goal is (-2300, 450) unless said otherwise. The probes are
`ai-captain-*.j` with their `.ai` in `tools/parity/probes/`, each with its command in the header. The captain's place is
read from the widget that `AddAssault`'s `move` order names.

### What it answers

`ai-captain-place.j`, `ai-captain-goal.j`:

| Native | True when |
|---|---|
| `CaptainIsHome` | the captain is less than 700 from its home (yes at 688 to 704, no from 710), with or without units |
| `CaptainAtGoal`, sent out | it is less than 300 from its goal (yes at 239 to 286, no from 297), whoever it fights there |
| `CaptainAtGoal`, not sent out since `CreateCaptains` | the same, and the goal is the home it got then (`ai-captain-init.j`) |
| `CaptainAtGoal`, otherwise | as `CaptainIsHome` |
| `CaptainRetreating` | it runs home from a fight, won or lost, until it is within 500 of its home |
| `CaptainIsFull` | `InitAssault` ran and no `AddAssault` since came up short. Later losses change nothing |

### Its walk

`ai-captain-place.j`, `ai-captain-sent.j`:

- It goes at the speed of its slowest member (270 for Footmen, 320 for Gryphon Riders, which it follows in a straight
  line), keeps that when the last one dies, is released or paused, and does 522 when it never had one.
- Sent out from its home or on its way back, it comes to a group whose middle is about 600 or more away (it came at 625,
  not at 575).
- It stops within 200 of its goal. With nobody to fight there it turns home at once, from an invulnerable Farm too
  (`ai-captain-goal.j`): every member gets `move`, and `CaptainRetreating` stays false. Without units it is home 0.1 to
  0.2 s later.
- On the way back it stops within 500 of its home. Members nobody could route to a goal in the wood gave up beside it,
  and the captain walked on through the trees.

### In a fight

`ai-captain-goal.j`, `ai-captain-again.j`, `ai-captain-next.j`, `ai-captain-pass.j`:

- Every half second it looks for an enemy within about 470: a Footman at 467, not at 479, a Farm at 470, not at 512,
  paused units too. Its group gets `attack` at that place and the captain stops within 200 of it.
- It follows its group to a target farther off (a Rifleman 765 away).
- When the enemy dies, another one in reach is next. With none left every member gets `move` home and the captain runs
  ahead of them at up to 522, with `CaptainRetreating` true. An enemy it has not taken yet does not count: when a Farm
  died about 500 ahead of it, with a Ghoul of its group there already, it went on to its goal.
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
| | a new member gets 851974 and `move` on the captain, and at its next look the whole group gets the order home. Without a new one nobody is ordered. One hidden with `ShowUnit` gets only the 851974 and stays (`ai-assault-released.j`) |
| | that order home is `move`. Until the captain's first trip it is `AImove`, to the home `CreateCaptains` chose, whatever `SetCaptainHome` said since. A captain at rest goes along and stops within 200 of the place |
| `HarvestWood`, `HarvestGold` | a pass for more Ghouls than are free takes them out of the group, on the march, at the goal and on the run home too |
| `CaptainAttack`, `AttackMoveKill`, `AttackMoveXY`, `SuicidePlayer` | send it out, also in the middle of a retreat |
| `CaptainGoHome` | turns it round without `CaptainRetreating`. Ignored within 700 of its home and in a retreat |
| `SuicidePlayer` | one `AImove` for the whole group: to the point of `SetStagePoint` first, then to the target, and home once that is dead |
| `SetCaptainHome` | the home alone, the captain stays where it is |
| `TeleportCaptain` | puts it on the free cell at the point. At rest it stays there, under way it walks on from there |
| `ResetCaptainLocs` | the town's home again, and the captain at it |

### Its home without SetCaptainHome

No melee script calls `SetCaptainHome`. `ai-captain-town.j`, `ai-captain-homeless.j`: the attack captain is at home 300
from the main hall, directly away from its Gold Mine: (-199, -224) with the mine at (512, 576), (245, 172) at the other
start, the same for a Town Hall, a Great Hall and a Tree of Life. Without a hall, or with one 3685 from its mine, it is
the Gold Mine at the player's start. The home is chosen when `CreateCaptains` runs and stays when the hall is lost. The
defence captain's, where [new units walk](player-ai-unit-homing.md), is the middle of hall and mine.

## In the engine

The state is `botCaptain_t` in `ai/bot_state.h`, and `ai/bot_captain.h` declares what the sources share:

- `ai/g_bot_captain_walk.c`: the walk (`G_BotCaptainWalk`, once a frame before the script runs), the orders that go with
  it and the three answers. The captain asks for the same flow field as its first living member, so it costs no route of
  its own, and goes straight where that field ends.
- `ai/g_bot_captain_home.c`: the homes, `TeleportCaptain` and `ResetCaptainLocs`.
- `ai/g_bot_assault.c`: who is in the group.
- `ai/g_bot_captain.c`: when a hit or a death turns it home.

A running AI's captain is [saved](save-load.md) with its place, pace and target.

Tests: `t_captain_walk.c`, `t_captain_group.c`, `t_captain_home.c`, `t_bot_harvest_races.c` (the harvest pass) and
`wc3_bot_save.a_captain_on_its_way_goes_on_after_a_load`.

## What AMAI does with it

AMAI's retreat job ends a retreat only once `CaptainIsHome` is true and calls `CaptainGoHome` again until then. Ours
wanted every member within 128 of the home and called an empty group never at home, so AMAI's Human and Undead stayed in
their first retreat for the rest of the game: over 380 and 220 tries in 20 minutes on Echo Isles. Blizzard's own scripts
wait for the same answers in `SleepUntilAtGoal`, which has no time limit, and build their next wave with `InitAssault`
while one may still be out.

## Left open

- On its way ours attack-moves its group and lets the units take what they meet. 1.29.2 sends the whole group with
  `attack` at the enemy the captain takes ([#1734](https://github.com/saschb2b/open-work-work/issues/1734)).
- A retreating group never turns on its pursuers in ours
  ([#1633](https://github.com/saschb2b/open-work-work/issues/1633)).
- `SuicidePlayer` without `SetStagePoint` sent a wave 2057 from its target by a point of its own 680 short of it, and
  one from 1260 straight at it. How 1.29.2 chooses is not known. Ours goes straight.
- `ClearCaptainTargets` changed nothing after `CaptainAttack`. After `AttackMoveKill` the group attacked the target's
  place 0.5 s later. Ours only forgets the target.
- 1.29.2 orders its group at its next look, up to 0.5 s after the script's call, ours at once.
- The two captains never share a cell in 1.29.2: with one home for both the attack captain stood 42 beside it. Ours puts
  them on the same one.
- `AddAssault` of one Ghoul while all six were on a long way to the trees gave a group of 0 and ordered every Ghoul
  852660 twice (`ai-captain-wood.j`). Not explained.
