# Harvest timing

How long a worker's chop and trip take, measured in 1.29.2 (December 2026). The harvest flow itself is in
[economy and unit presentation](economy-and-unit-presentation.md#gathering-contract).

## Chopping a tree

One chop cycle follows the worker's Harvest ability and its own swing, not the attack animation's length:

1. The swing starts. The tree loses the ability's `DataA` life, and the worker gains that much lumber, at the
   worker's `dmgpt1` (UnitWeapons.slk).
2. The backswing (`backSw1`) plays out. A worker that now carries its capacity (`DataB`, plus Lumber Harvesting
   research) leaves for the drop-off.
3. Otherwise the next swing starts `Dur` after this one began. If the swing is longer than `Dur`, it starts at once.

| Worker | Ability | `dmgpt1` | `backSw1` | `Dur` | 1.29.2 chop period | Open Work Work |
|---|---|---|---|---|---|---|
| Peasant, Peon | Ahar, 1 a chop, 10 a trip | 0.433 (Peasant) | 0.567 | 1.1 | 1.10 s | 1.1 s |
| Ghoul | Ahrl, 2 a chop, 20 a trip | 0.39 | 0.44 | 1.35 | 1.35 s | 1.4 s (100 ms ticks) |

Open Work Work counts the waits in server ticks of 100 ms, so a Ghoul's 1.35 s takes 14 ticks.

The code is `ai_swing`, `ai_backswing` and `harvest_cooldown` in `games/warcraft-3/game/skills/s_harvest_lumber.c`.
`ai_swing` swaps the move to the backswing without `unit_setmove`, so the attack animation is not picked again in
mid-swing. The test is `games/warcraft-3/game/tests/t_lumber_chop_period.c`. Before
[#1673](https://github.com/saschb2b/open-work-work/issues/1673), the cooldown waited all of `Dur` after the attack
animation ended. A Peasant then chopped every 2.0 s and took a 22.8 s trip, against 1.29.2's 13.9 s.

### Measured

A local probe scene on the walkback map logged each change of tree life, `IsUnitHidden`, `GetUnitCurrentOrder` and
the player's resources every 0.05 s. It used one Peasant on a tree 640 from a Town Hall, and one Ghoul on a tree 640
from a Necropolis:

| Worker | First chop after arrival | Chop period | Leaves after its last chop |
|---|---|---|---|
| Peasant, 1.29.2 | about 0.45 s | 1.09 to 1.10 s | 0.60 s |
| Ghoul, 1.29.2 | about 0.43 s | 1.34 to 1.35 s | 0.45 s |
| Peasant, Open Work Work | 0.5 s | 1.1 s | 0.6 s |
| Ghoul, Open Work Work | 0.4 s | 1.4 s | 0.5 s |

The Peasant's lumber trip took about 14.0 s in 1.29.2 and 14.7 s here. Part of the rest is where the worker stops
at the tree: 128 from the tree's centre in 1.29.2, 99 here.

### The order on the way back

A worker carrying its load back has the target order `resumeharvesting` (852017; `OrderId2String` names it so,
`returnresources` is 852020) on its drop-off, and at the deposit the target order `harvest` on its mine or tree again.
Each switch fires the issued-target-order events, `GetOrderTargetUnit` the Town Hall or Necropolis, then the mine
(`tools/parity/probes/econ-return-order.j`, 1.29.2: a Peasant on gold switches as it leaves the mine and at each
deposit; a Peasant and a Ghoul on lumber after the full load's backswing and at the deposit). A Wisp, which never
carries lumber back, and an Acolyte keep `harvest`.

Open Work Work publishes both where the trip turns: `harvestgold_walkback` in `skills/s_goldmine.c` and
`harvest_cooldown` in `skills/s_harvest_lumber.c` for the way back, the post-deposit resume in each for `harvest`.
An explicit Return Resources order and a walk retargeted to another drop-off keep the order they had (#1721;
`games/warcraft-3/game/tests/t_return_order.c`).

## Mining gold

On an ordinary mine the first worker **to enter** claims it (#2657). Two Peasants ordered before either enters
both start `harvest`. The later arrival loses the order at contact unless **both** owners grant each other
`ALLIANCE_SHARED_ADVANCED_CONTROL`. A second order issued during occupation is refused immediately under the
same conditions. Neither direction alone suffices. Mutual advanced control works even with passive alliance off.

On Lost Temple in 1.29.2, two Peasants with separate Town Halls each took 10 and returned on `resumeharvesting`
under mutual control. Otherwise only the first entrant returned gold. Stop the second Peasant at creation to avoid
automatic gathering, then issue its order when the first becomes hidden for the consecutive control. Retrying every
50 ms after the first left at tick 24 succeeded at tick 64, even with that worker stopped or paused at tick 41.
This matches `[Misc] GoldMineOwnDuration` in `Units\MiscData.txt` (2 seconds in both editions).
`goldmine_can_share` reads current membership or the latest departure (`paced_at`) on a worker that still remembers
this generation of the mine. Removing or reassigning that worker can erase the departure record early.

For the warning control, let Player 2 take the first load and Player 1 the second from 1,520 or 20 gold. Keep
their mutual grants and change Player 1's grant to a distant Player 0 while the second worker is hidden. In both
cases the Human listener heard the warning with a standing or newly added grant, and heard nothing after revocation
or with Player 2's grant alone. The stock Knight clips matched the recorded audio at 2 kHz. Both workers still
deposited 10 apiece. The regression in `t_shared_mine.inc` also counts the positional death sound independently.

Ordinary Gold Mine warning voices follow extraction. In 1.29.2, a Peasant's load crossing from above 1,500 to 1,500 gold
played the listener's race skin `GoldMineLowSound`. Setting an idle mine to 1,500 and further loads below the line
were silent. A refill above 1,500 rearmed the next crossing. Taking the last gold played `GoldMineCollapseSound`
for the worker's owner and players that owner grants `ALLIANCE_SHARED_ADVANCED_CONTROL`, even with the mine
outside their camera's audible range. The mine's positional collapse effect plays independently.
[Measured controls](https://github.com/saschb2b/open-work-work/issues/2028#issuecomment-7720824121)

The Haunted and Entangled excavation ticks trigger the same warning keys when they take the crossing or final load
from their gold reservoir. In 1.29.2 these overlays selected the Undead and Night Elf advisor voices even on a Human
seat. The overlay's owner heard both cues. A remote owner granting the listener advanced control also made both
audible, while passive alliance alone was silent. The notification follows the extraction and the overlay's world
death sound retains its own path.

In 1.29.2 a harvesting worker's gold trip takes 5.0 s wherever the mine stands, unless the mine is too far for that.
The worker stays 1.0 s inside the mine and walks each way in 2.000 s. It walks its first trip at its own speed (190
for a Peasant). From its second trip on, each mine exit sets the speed for both legs:

| Mine from the Town Hall | Leg | First trip | Later trips | Trip, 1.29.2 |
|---|---|---|---|---|
| (0, 1024) | 610 | 190, legs of 3.4 s | 227.9 (1.2 times), legs of 2.85 s | 6.65 to 6.75 s |
| (768, -64) | 358 | 190 | 194.7, rising to 195.6 | 5.0 s |
| (640, 320) | 337 | 190 | 189 | 4.95 to 5.05 s |
| (576, 576) | 290 | 190 | 155 | 4.85, then 4.95 to 5.0 s |
| (512, 576) | 245, at 45 degrees | 190, legs of 1.45 to 1.5 s | 139.1, falling to 130.8 | 4.84, 4.91, then 5.0 s |

So the rule has three parts. The first trip walks at the worker's speed. Every later leg aims at 2.0 s. The speed
goes no higher than 1.2 times the worker's own. It can go below MinUnitSpeed (150): 1.29.2 measured 130.8. A plain
move order along the same 45-degree leg walks at 190, and so does any unit's move on open ground at any heading. The
pace belongs to the harvest, not to movement.

Two Peasants on one mine each keep a 5.0 s trip. They enter 1.0 s apart (45-degree site) or 1.2 s apart (90-degree
site): a stock mine holds one worker at a time (`Agld` `DataC`).

Still open:

- **The transient law.** Each later trip's speed is not leg / 2.0 s at once. On the 90-degree site leg / 1.848 s fits;
  on the 45-degree site it does not (139.1, then 133.3, then 130.8).
- **Slots.** Whether 5.0 s is the mine's 5 slots of 1.0 s each.

Lumber trips show no such pace: a Peasant walks them at 190 ([measured](#measured)).

### How Open Work Work paces a trip

Each worker's `goldMine_t` record holds a `pace` (0 before its first full trip, which means its own speed) and
`paced_at`, the level time it last left the mine with gold. On entering the mine again, `goldmine_pace_trip` in
`games/warcraft-3/game/skills/s_goldmine.c` scales the pace by the time since `paced_at` over 4.0 s
(`GOLD_TRIP_LEG_MS` twice) and caps it at `GOLD_TRIP_PACE_CAP` (1.2). Move reads the pace through `S_GoldTripPace`, in
`unit_current_speed` after the speed clamp, only while the worker's move is the gold walk or walkback. A new gather
order (`harvest_gold_start`) clears the pace.

The time counts a wait outside a full mine. Workers sharing the one-worker mine slow down until each walks into its
own 1.0 s slot. If the wait were left out, a worker held up there would keep its pace and its trip would last more
than 5.0 s.

A worker leaves the mine `Agld`'s mining duration after `goldMine_t.entered`, the level time it went in (#1900).
Counting `ent->wait` down a frame at a time lost 100 ms whenever the worker leaving a full mine let in a waiter that
came later in the frame's edict order: that waiter ticked in the frame it entered and left after 0.9 s. Five or more
Peons then took 920 gold out of a mine in 84 s where 1.29.2's took 840, one worker out a second
(`tools/parity/probes/econ-harvest.j`, Player 1). `games/warcraft-3/game/tests/t_mine_stay.c` holds every stay to
1.0 s.

The next mining slot goes to the worker that reached the full mine earliest. With six Peons and 430 units between
the mine and Great Hall centers, all six entered at least six times in 40 seconds in 1.29.2. In a separate
ordering control a later-issued worker reached the mine first and entered next. Reversing the arrival order
reversed the admissions. `goldMine_t.waiting_since` holds the worker's first waiting tick until the move ends.
Waiters first recorded on the same engine tick keep edict order. Retail tie handling remains unmeasured.
Previously the lowest edict won every vacancy and the last of six could wait indefinitely.
[#2042](https://github.com/saschb2b/open-work-work/issues/2042)

Feedback on the measured trip gets there within one or two trips. The first paced trip can overshoot: 5.8 s once in
the two-Peasant scene, against 1.29.2's 4.84. The tests are in `games/warcraft-3/game/tests/t_gold_trip_pace.c`. The
pace is saved with the record (save version 245).

| Site (probe scene) | Trip, 1.29.2 | Before #1674 | After |
|---|---|---|---|
| (768, -64) | 5.0 s | 5.2 to 5.3 s | 4.9 to 5.0 s |
| (640, 320) | 4.95 to 5.05 s | 3.9 s | 4.9 to 5.1 s |
| (512, 576), 45 degrees | 4.84, then 5.0 s | 3.9 s | 5.1, 5.0, 4.9, 5.1 s |
| (512, 704) | 4.69 to 5.2 s | 4.5 s | 4.9 to 5.1 s |
| (0, 768) | 5.0 s | 5.2 to 5.3 s | 4.9 to 5.0 s |
| (0, 768), two Peasants | 5.0 s | 5.2 to 5.3 s | 5.0 s |
| (512, 576), two Peasants | 4.84, 5.06, 5.05 s | 3.9 s | 5.8, 5.0, 5.1 s |

The probe scene's far sites (mine asked for at (0, 1100) and beyond) put the mine elsewhere here than in 1.29.2
([#1787](https://github.com/saschb2b/open-work-work/issues/1787)), so their legs do not compare. They still reach the
1.2 cap, at 228.
