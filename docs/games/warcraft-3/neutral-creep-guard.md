# Neutral Hostile guard and camp AI

The Neutral Hostile guard system uses an anchor established at unit creation and
keeps this separate from [a player unit's place](guard-position.md).
It covers automatic acquisition, bounded pursuit, return-to-anchor movement,
lethal-hit camp assistance, wake-up, construction-start provocation and Monster
Lure placement.

## Guard lifecycle

`creep_guard_enabled` controls whether automatic guard policy is available.
`creep_guard_phase` has exactly one of `CREEP_GUARD_IDLE`,
`CREEP_GUARD_COMBAT`, or `CREEP_GUARD_RETURNING`.
The phase belongs to the server simulation and is persisted in the save.

`[Misc] GuardDistance` (600 fallback), `MaxGuardDistance` (1000 fallback),
and `GuardReturnTime` (5 seconds fallback) control leash policy. They are read
once per map into `game.constants` (`guardDistance`, `maxGuardDistance`,
`guardReturnMs`) by `InitConstants`, never per creep tick.
Positive damage refreshes the no-hit timer. Outside the hard range, or outside
soft range after the timeout, an automatically fighting creep attempts a Move
back to its original anchor. Stopped moves retry on a simulation-time one-second
backoff, no more than three actual attempts; the terminal blocked hold counts
as a stopped Move. Root, stun, pause, Cyclone and
other immobilizing conditions delay attempts without consuming that budget.
No teleportation occurs. If the target is lost and automatic combat becomes
idle, the unit can enter return policy even without an attack-end callback.

### When the target dies or is lost

The end of one attack is not the end of the fight. `[Misc]` describes going home only as the leash: the creep
"begins thinking about heading back" beyond `GuardDistance`, turns around after `GuardReturnTime` of chasing
"without getting attacked by anyone", and always returns beyond `MaxGuardDistance`. Nothing there sends it home
because one target died. So `G_CreepGuardCombatEnd` (reached from the kill in `T_Damage`, from the attack move's
target check when the target turns invisible or is loaded, and from the guard tick) first looks for the next
target, in `creep_guard_reacquire`, and starts the return only when there is none:

1. the nearest enemy the creep's own acquisition scan finds (`G_FindNearestEnemy` at `G_AcquisitionRange`, 200 on a
   melee map), excluding flying scouts and respecting the guard's attack target mask;
2. else the nearest enemy with a live Attack order on the creep or on one [whose hits call it](#who-answers)
   (`G_CreepsStandTogether`), at any distance.

Why two groups and not one wider radius: the acquisition range is what the map's script set for what a creep picks
by itself, and a kill is no reason to widen it. Scanning at `GuardDistance` or `CreepCallForHelp` instead would
send a camp after an idle worker 500 away once it has killed a scout. The enemies in the second group are the ones
the creep answers anyway, at their next hit, through retaliation or the call for help; before a returning creep
answered hits, starting the return first made a camp jog home under fire. Taking them at combat end is that same
answer, given before the return starts. They have no distance limit because retaliation has none; the leash
bounds the chase, and its timers (`creep_guard_outside_ms`, `creep_guard_last_hit_ms`) are not reset by the new
target.

The phase stays `CREEP_GUARD_COMBAT` throughout, so no auto-combat end and start is dispatched in between. A
Shift-queued order still outranks the next target. An immobile creep (`AI_IMMOBILE`) is left to the throttled
idle scan: a target in acquisition range but out of weapon reach would otherwise restart its attack every tick.
What a creep does once it is returning is in [When a returning creep is hit](#when-a-returning-creep-is-hit).

### When the target runs out of reach

Pulling a hurt unit back from a creep makes a retail creep take the next unit it can hit; the guard keys in
`[Misc]` describe only when it gives up and goes home. The engine's creep used to chase its first target for as
long as the leash allowed, because retaliation (`T_Damage`) never retargets a unit that is already attacking, so one
unit running circles inside `MaxGuardDistance` held a melee creep while the rest of the army hit it.

`G_CreepGuardTick` now calls `creep_guard_retarget` for a creep in `CREEP_GUARD_COMBAT`. On its acquisition interval
(`G_ShouldAcquireThisFrame`, every 500 ms at the unit's own phase), while the creep is in the attack's chase move and its target is beyond its
weapon's reach (`S_AttackTargetOutOfRange`, range buffer included), it takes a new target from the two groups of
`creep_guard_reacquire`:

1. the nearest enemy with a live Attack order on the creep or its camp;
2. else the nearest enemy its own acquisition scan finds (`G_FindNearestEnemy` at `G_AcquisitionRange`).

Either must be at least `AI_RETARGET_MARGIN` (100) closer than the current target. The rule and the margin are a
guess (`BZ_COMPAT_GUESS`): no data file states them, and the margin only keeps two enemies at about the same
distance from swapping the chase every interval. A creep mid-swing, an immobile creep, one with a queued order and
a lured creep keep their target. An explicit or scripted Attack puts the creep out of the combat phase, so it never
switches; a player's unit never runs the creep guard. A player's chase takes a nearer enemy by a rule of its own
with the same margin ([crowd melee](crowd-melee.md#the-front)), which leaves a camp's creeps to this one. The leash timers are not reset by the new target, so with
nobody else to take the creep chases until the leash sends it home.

### When a returning creep is hit

`Units\MiscGame.txt` (1.29.2, ROC and TFT copies alike) has `GuardDistance=600`, `MaxGuardDistance=1000`,
`GuardReturnTime=5.0`, and its comment says a creep that has strayed `GuardDistance` turns home after
`GuardReturnTime` of chasing "without getting attacked by anyone", while beyond `MaxGuardDistance` it "always returns
home regardless of who's attacking it". Read together: inside `MaxGuardDistance` an attack keeps or puts the creep
in combat; beyond it the creep goes home whatever happens. That is the data's reading and long-standing play
experience (hitting a creep on its way back turns it around). No retail measurement of it exists.

The engine used to ignore every hit on a returning creep until it was home, and this page called that intended, so
each leash gave the player free hits for the whole walk back. Since the owner's decision of 2026-12-07:

- **Hit inside the leash.** `T_DamageInternal` (`skills/s_attack.c`) asks `G_CreepGuardReturnHit` (`g_ai.c`). When
  the creep is returning and both it and its attacker are within `MaxGuardDistance` of its guard anchor, the hit is
  answered as for an idle creep: an ordinary retaliation Attack, then `G_CreepGuardExplicitOrder` and
  `G_CreepGuardAutoCombat` move it from `CREEP_GUARD_RETURNING` to `CREEP_GUARD_COMBAT`.
- **Camp mates.** The hit's `G_CreepGuardCallForHelp` already fired for a returning victim. Idle mates
  [answer](#who-answers) as for an idle camp. Returning mates do not: they were not hit.
- **Beyond the leash.** A creep further than `MaxGuardDistance` from its anchor keeps walking and ignores the
  attacker.

Decided here, because the data does not settle them:

- **The leash timers restart on re-aggro** (the engine's reading). `G_CreepGuardAutoCombat` sets
  `creep_guard_last_hit_ms` to the hit and `G_CreepGuardExplicitOrder` clears `creep_guard_outside_ms`. Kept, the
  old timers would send the creep straight back home on the next tick, since it had been outside `GuardDistance`
  without a hit for `GuardReturnTime` already.
- **Only an attack turns it.** `ai_stand` still skips acquisition for a returning creep, so an enemy walking beside
  it is ignored; acquiring by proximity would make a camp ping-pong at its leash edge.
- **The attacker must stand inside `MaxGuardDistance` too.** A ranged unit just outside it hitting a creep just
  inside would otherwise pull the creep across the hard leash, which sends it home, where the next hit turns it
  again: the creep stutters at the edge. Chasing a target that is inside keeps the chase (a straight line between
  two points inside the circle) inside. Such an attacker gets free hits until the creep is out of its range.

Home is the Move's own near-goal band (`move_settle_distance`: one step plus collision plus the slot margin), so a
creep parked beside an anchor another camp member occupies has arrived. Any other Attack that reaches a returning
creep (Taunt, bot AI) is leashed combat, not a failed return attempt. Sale, construction and Monster Lure notices
still skip a returning creep. Tests: `games/warcraft-3/game/tests/t_creep_return_reaggro.c` (turned at 700, walking
on at 1100, a camp mate joining, an enemy walking beside it ignored, and the ranged attacker outside the leash
ending with the creep at home rather than stuttering).

The generic `A_ORDER_ACCEPTED` ability notification does not cancel guard state;
it is also used by internal abilities. Explicit accepted target/point orders
cancel automated ownership. Queued and scripted orders retain precedence.
Do not use the ability notification as proof of external player/script intent.

## Camp assistance and target eligibility

### Which creeps make a camp

Every creep belongs to one camp from the moment it is made, or given to Neutral Hostile (`G_CreepCampJoin`,
`units/creep_camp.c`). The first creep of a camp leads it. A new creep joins the camp whose leader is nearest, nearer
than `[Misc] CreepCampPathingCellDistance` (26 cells of 32 units, so 831 and not 832), however near the other
members are. As near to two leaders it joins the camp made first. With no leader that near it leads a camp of its own.
A camp keeps its creeps through a change of form and when its leader dies or is removed. A creep given to a player is
out of it.

A building of the creeps is one of a camp like any creep, and leads it when it was made first. A ward is in none, nor is
a unit that was a summoned one when it was given to the creeps. What a creep of a camp summons itself joins it
([scenes 22 and 28 to 31](player-ai-creep-camps.md#measured-in-1292)). Until #2139 buildings were in none, so two creeps
on either side of one did not help each other.

A camp has 12 places. A creep takes the first free one, and the living creep in the first place leads. So the next one
leads after the first is dead, and a new creep in the dead one's place leads before him. The thirteenth creep beside a
full camp leads the next (`ai-creep-camps.j`, [scenes 16, 17, 23, 26 and
27](player-ai-creep-camps.md#measured-in-1292)). `edict_t.creep_camp` holds the serial of the creep that began the camp,
`edict_t.camp_slot` the place. Until [#2139](https://github.com/saschb2b/open-work-work/issues/2139) a camp had any
number of places, and nobody joined it any more once the first creep was dead.

A creep removed in the same instant still leads. Map scripts and probes that clear an area and fill it again at once
therefore put the new creeps into the old one's camp. Wait a moment between the two to keep camps apart.

A computer's script goes for [these camps](player-ai-creep-camps.md) as well.

### Who answers

| What happens | Who comes |
| --- | --- |
| A creep takes on an enemy by itself | its whole camp, and for each mate that comes, the creeps of other camps beside that mate |
| A creep is hit, the last hit too | its whole camp, the creeps of other camps beside it, and those beside each mate that comes |

Beside means within `[Misc] CreepCallForHelp` (600) to the other creep's edge. Whoever comes as a stranger calls nobody.
A creep more than 2000 from the enemy, edge to edge, stays (`CREEP_ANSWER_RANGE`). Creeps under an order, walking
home or unable to move stay too, and sleepers wake. A called creep with a spell for the occasion
[throws it at once](creep-opening-spells.md). Nobody comes for an invulnerable enemy, and the creep it hit
[steps back](flee-when-hit.md) (`creep-flee.j`, #2139).

Measured with `creep-camp.j` (#2267) on [an empty map](creep-opening-spells.md#which-enemies-each-spell-wants). Every row
agrees in both engines. Gnolls (radius 31) stand in a row, and the one at 0 sees a Footman (31) or is hit by one:

| Gnolls at, in the order made | Seen | Hit |
| --- | --- | --- |
| 0, -831 | both | both |
| 0, -832 | the first | the first |
| -800, -1600, 0 | all three, whoever calls | all three |
| 0, -800, -1600 | the first two | the first two |
| 0, -1000, -550 | the first | the first and the third |
| 0, -1200, -631 | | the first and the third |
| 0, -1200, -632 | | the first |
| 0, -800, -1431 | all three | |
| 0, -800, -1432 | the first two | |
| 0, -800, the Footman 2060 from the second | | both |
| 0, -800, the Footman 2070 from the second | | the first |
| a Gnoll Hut at -800, 0, -1600 | both | both |
| 0, -1600, a Gnoll Hut at -800 | | the first |
| a Gnoll Hut at 0, which is hit, -800 | | nobody |

The engine used to compare each creep's home with the caller's, within 832 on sight and 600 on a hit. Half of a wide
camp stayed behind, and a High Priest at its far end never joined. Tests: `wc3_creep_camp.*`.

`BZ_COMPAT_GUESS`: a stranger's home must be as near to the caller's home as the two creeps are to each other. So a creep
chasing far from its camp does not raise the camps it passes.

### Which enemies count

Autonomous idle creeps ignore flying scouts. An awake guard can acquire a finished structure on its ordinary
scan. On Lost Temple (#1916), the isolated Forest Troll Berserker at (-6788, -2780) left the Barracks at
(-6272, -3072) alone at acquisition 200 and fired at 500. The centres are 592.8 apart. The scan counts
collision radii (`wc3_camp_barracks`).

The full #1916 camp also has a Town Hall at (-6848, -2432). Run
`python3 tools/oww.py parity tools/parity/probes/camp-split.j --record`. The four acquisition events
in one frame describe one choice and its camp alert. Retail shares the Barracks at 0.289 s, then the
Golem and western Berserker switch to the Hall at 0.373 and 0.378 s. Here the western Berserker
shares the Hall at 0.300 s. The southern Berserker turns to the Barracks at 0.500 s. At 22 s food
is 4 in both games and Barracks life is 1381 here (previously 1500) and 1274 in retail.

The southern guard scans 736 from the Hall and 655 from the Barracks. The old centre cutoff of
500 and the 100-unit chase margin each excluded the Barracks. When chasing a building beyond
weapon reach, compare buildings by centre distance within the scan's collision edges. Keep the
margin for moving targets. To reverse retail's initial alert, delay the Barracks to 0.55 s and
omit training. Only the southern guard switches in retail, at 0.799 s. Here the Barracks misses
its 0.500 s scan and the Hall is in reach before the next scan. The initial scan phases still differ
(#2979).

A newly started construction provokes eligible nearby creeps, by day and by night, using
`[Misc] BuildingPlacementNotifyRadius` (`Units\MiscData.txt`, "Radius of creep notification when a new building gets
placed", 600 in 1.29.2 and the fallback), measured from the building to both the creep's anchor and its position.

Every notice (call for help, sale, construction, Monster Lure) hands each eligible creep to one helper,
`G_CreepGuardProvoke` in `g_ai.c`, which keeps one order:

1. A creep under Sleep cast as a spell (`BUsl`, `WC3_STATUS_STATE_SLEEPING`) is left asleep: only damage ends it.
2. A naturally sleeping creep (`ACsp`) is woken, before its abilities are asked, because natural sleep itself
   answers `A_NO_ACQUIRE`. The construction notice used to ask first, so a camp asleep at night ignored a building
   started beside it.
3. A creep whose abilities answer `A_NO_RETALIATE` or `A_NO_ACQUIRE` stays out; any other attacks the target and
   enters guard combat.

`t_construction_wake.c` covers a sleeping guard anchored 400 from a started building (woken, attacking), one at
700 (asleep) and one under the Sleep spell (asleep, no order). Level-7+ creeps use
an approximate wounded-unit/Hero preference, with distance tie-breaks.
This scoring is not yet proven retail-equivalent.

## Monster Lure

The TFT Monster Lure (item `lure`, ability `AImo`) is read from its row in `Units\AbilityData.slk`. In 1.29.2:

| Cell | Value | World Editor label (`Units\AbilityMetaData.slk`, `UI\WorldEditStrings.txt`) | Used |
|---|---|---|---|
| `UnitID1` | `nlur` | Lure Unit Type | the ward placed at the target point |
| `Dur1` | 60 | Duration | the ward's timed life |
| `BuffID1` | `BImo` | Buffs | the ward's buff, "Monster Lure" |
| `Area1` | 1750 | Area of Effect | how far from the ward creeps are drawn |
| `DataB1` | 5 | Activation Delay | seconds from placement until the pulls begin |
| `DataA1` | 1 | Number of Lures | how many wards the cast places |
| `DataC1` | 2 | Lure Interval (seconds) | seconds between pulls; the first comes one interval after the delay |

There is no `[Misc]` key for the lure: `CreepLureRadius` is in no file of any 1.29.2 archive
(`mpqtool -data <dir> grep CreepLureRadius` finds nothing), so the radius is the row's Area.

### Measured in 1.29.2

Probe maps placed a lure (`UnitUseItemPoint` of item `lure` at a Paladin's feet) among Forest Trolls of Neutral
Hostile, by day (`GAME_STATE_TIME_OF_DAY` 12) and by night (0, all of them asleep), with more trolls created at set
times after it; a troll counted as drawn once it moved 25 from its spawn (its order was then `attack`).

| Row | Ward placed | Pulls | After the ward |
|---|---|---|---|
| stock (DataA 1, DataB 5, DataC 2) | 1 ward, at 10.0 s | 17.1, 19.2, ... 27.2, ... 47.2 s: every 2 s from 7 s after placement | it expired at 70.0 s; a troll at 71.5 s stayed |
| DataB 1, DataC 5 | 1 ward | 16.1, 21.2, 26.1, 46.2 s: every 5 s from 6 s after placement | |
| DataA 3 | 3 wards, at the point and beside it | as stock | |

The first pull is DataB + DataC after placement; nothing is drawn at DataB alone. Trolls that came into Area after a
pull were drawn at the next one, all the ward's life. At night every troll in Area woke and came, one put to sleep by
`UnitAddSleepPerm` too; one outside Area (1900) stayed asleep. Not measured: a creep under the Sleep spell, a creep
already fighting or returning, and what the creeps do once at the ward.

### In the engine

`CAbilityMonsterLure` (`skills/s_wards.c`) summons DataA wards and gives each the row's buff for the ward's
duration. That buff is the saved owner of the pulls: its `next_tick` is the next pull, DataB + DataC after placement
and then DataC after the last, so a save resumes the beat without a thinker or a save field of its own. When the
tick arrives (`A_STATUS_TICK`), `G_CreepGuardLure(lure, Area)` hands every eligible guard within Area of the ward to
`G_CreepGuardProvoke`, which wakes a naturally sleeping creep before asking `A_NO_ACQUIRE` and leaves one under the
Sleep spell down. Eligible means idle or asleep at its camp: queued, scripted, returning, fighting and immobile
creeps keep their orders, as with camp assistance. A row with no interval pulls once. A row without a `BuffID`
cannot hold the delay; the lure then pulls at placement and says so on `stderr`. Tests:
`games/warcraft-3/game/tests/t_monster_lure_repeat.c` and `t_monster_lure.c`.

A lured creep is further than `MaxGuardDistance` from its camp before it reaches the ward, and nothing hits it on
the way, so both leashes would turn it around. `G_CreepGuardTick` skips them while the creep's attack target is a
living lure ward. When the ward dies or expires the attack ends and the creep walks home as after any fight.

Open, because the data does not settle it:

- **Other targets near the ward.** A lured creep that turns on a unit attacking it is leashed like any creep that
  far from its camp, so it goes home. Whether retail keeps it at the ward is not known.
- **What the creeps do at the ward.** Here they attack it (`nlur` is a 200 HP ward and creep weapons list `ward`
  among their targets). In 1.29.2 a drawn creep's order is `attack` (measured); whether it targets the ward or
  attack-moves to its point is not known.

## Acquisition range

A unit scans within `runtime.acquisition_range` (`G_AcquisitionRange`). Saves retain this value. At spawn,
`G_DefaultAcquisitionRange` reads `UnitWeapons.acquire`. An armed type with a missing or zero cell uses
its full day sight in 1.29.2, 900 for the [Counter-Strike TD tower](tower-defense.md) and 1400 for a modified
Footman. An explicit range can exceed sight. A tower with 800 sight, 2000 attack range and 3000 acquisition
hit a target 1800 away when a scout revealed it. It ignored the same target in fog, with acquisition set to
1000, or at 2400 even in sight (`t_tower_acquire.c`). Neutral owners have no player sight grid.

Armed workers stay passive when idle, holding position or patrolling. Attack and attack-move still work.
The acquisition scan reads the current worker classification. In 1.29.2 a script changing that classification
on a standing unit sometimes needed a subsequent order before the change took effect.

The World Editor can set a placed creep's acquisition range in `war3map.j` with
`call SetUnitAcquireRange( u, 200.0 )` (all 64 creeps of `(2)EchoIsles.w3x`). The shore camp on
`(4)LostTemple.w3m` keeps the type's 500 for the golem and three trolls.

`SetUnitAcquireRange` and `GetUnitAcquireRange` write and read `runtime.acquisition_range`, the same value the
Reforged unit field `uacq` reaches. `GetUnitDefaultAcquireRange` returns the type default described above,
whatever the setter stored. The setter stores the script's value as given,
except a value of 50 or less, which 1.29.2 refuses: the unit keeps the range it had, the type's or one set before
(#1740, `tools/parity/probes/acquire-zero.j`, `wc3_acquire_floor.*`).

For a stationary probe setup 300 apart, use 51 on both units. `tools/parity/probes/hero-idle-range.j`
(#2336) samples a Mountain King and Footman every 0.02 s through 0.5 s. With default range or a request
of zero both keep 500 and can move under order 0. With 51 both stay put in both engines. In the east-facing
zero case the King turned 17 degrees in 1.29.2 and 53 here. Acquisition phases differ, so a zero request
does not give a reproducible starting pose for measuring a later spell.

| Set (Footman, type 500) | `GetUnitAcquireRange` after | Walked by 4 s to a held enemy at 300 |
|---|---|---|
| 0, 1, 50 | 500 | 153 |
| 300, then 0 or 50 | 300 | 153 |
| 51, 60, 88, 90, 100, 199 | the value set | 0 |

A Rifleman (type 600) takes 80, 100 and 300 and refuses 50 alike: the floor is one constant, not the weapon range.
Before, a script's `SetUnitAcquireRange(u, 0)` left a unit that never acquired anything.

The range limits only what an idle creep picks by itself. Retaliation (`T_Damage`), the camp's call for help, a
started construction and Monster Lure do not go through acquisition, so a creep hit from 300 away answers although
it acquires at 200.

### Measured in 1.29.2

Splice `tools/parity/probes/shore-attack.j` into (4)LostTemple and run the copy with
`python3 tools/oww.py retail MAP --result shore-attack.txt`. A Peasant heads from (1600, -6400) toward
(3728, -7024) at night. All three trolls are asleep and the golem is awake. At 1.8 s all three trolls are
awake. The first swing comes at 1.85 s, the first hit at 2.39 s, and the Peasant dies at 5.30 s.
Previously all three trolls slept through the walk here and the Peasant kept all 220 life. They now
wake by 2.0 s and the Peasant takes a lethal hit at 5.0 s. The golem casts Hurl Boulder here
([#1125](https://github.com/saschb2b/open-work-work/issues/1125)).

`guard-range.j` on a [flat map](move-unreachable-goal.md#running-it) isolates the first scan. Pause the
target, keep an awake guard at x = 0 and a sleeping troll at x = -384, and check their positions a second
later. Use `--result guard-range.txt`. At acquisition 500 the last target centre that triggers pursuit is
exactly 500 plus both collision radii.

| Guard | Target | Last pursuit | First ignored |
| --- | --- | ---: | ---: |
| Golem (32) | Peasant (16) | 548 | 549 |
| Golem | Footman (31) | 563 | 564 |
| Golem | Knight (32) | 564 | 565 |
| Ogre (48) | Peasant | 564 | 565 |

With the golem set to 200 the Peasant boundary becomes 248/249. With the Peasant at 520 and the golem
back at 500, moving the sleeping troll west to x = -831 still wakes it. At -832 it sleeps. This fits
`CreepCampPathingCellDistance` (26 cells of 32 units), the reach of [a camp's leader](#which-creeps-make-a-camp).
`G_UnitAcquire` calls the camp once on taking the target.
`t_creep_first_contact.c` checks both boundaries through the scheduler before the first hit.

### Structures in reach of a creep made later

A Neutral Hostile unit made after `main()` with nobody in its acquisition range attack-moves at the nearest enemy
structure within 1470, centre to centre, on its acquisition scan (`creep_structure_walk`, `CREEP_STRUCTURE_RANGE`).
Once there, it takes the structure on. A camp creep, one standing when `main()` ended (`camp_tier` set by
`G_StampInitialCreepCamps`), skips that long walk but can still acquire a structure in range.
Measured on Plunder Isle with the homing kit (`build/probe/run.py`,
`attacknhA` to `attacknhF`, 2026-12-14). Footmen of Neutral Hostile were made by script 0.2 s into a scene, with a
computer's Town Hall at S + (-320, 64):

| Probe | Footman | Point `attack` at the structure |
|---|---|---|
| `attacknhA`, `attacknhC`, `attacknhD` | 1100, 1250, 1350, 1450, 1460, 1465, 1470 from a hall | each, 0.02 to 0.49 s after it was made |
| | 1475, 1490, 1500, 1550, 1700 from a hall | none |
| `attacknhA`, `attacknhB`, `attacknhD` | 1250, 1440, 1450, 1460 from a Farm | each |
| | 1475, 1500 from a Farm | none |
| `attacknhD` | 1250 and 1460 from a hall at midnight (`tod 0.000`) | each: not sight, which is 800 at night |
| `attacknhA`, `attacknhB` | 1250 from a hall of Player 0, a Rifleman instead | each |
| | 1250 from a standing or paused computer Footman | none |
| | a Footman of Player 0, of the computer without its AI, of player 13 | none |
| `attacknhB` | a hall made 1.85 s after the Footman | at its next scan, 0.15 s after the hall |
| `attacknhE` | the map's Gnoll camp, a hall made 800 from it | none |
| `attacknhF` | a Footman made in the map script's `CreateNeutralHostile`, a hall made after start | none |

The Footmen walked to the hall and stopped at its edge. A Footman whose scripted move ended beside the hall attacked
8 ms after its stand (#1181's first control), off its scan phase; the engine waits for the scan. How far such a
creep follows before its guard pulls it home is not measured.

## Acquisition timing

An idle unit does not see an enemy the moment it comes into range: it scans once every `AI_ACQUIRE_INTERVAL`
(500 ms), on a frame of the cycle that is its own for life. `G_ShouldAcquireThisFrame` (`g_ai.c`) gates every scan:
`ai_stand`, Patrol, attack-move, Follow, Hold Position, the creep retarget and the combat and idle cast turns.
`G_AcquirePhase` places the unit in the cycle by a hash of its entity number and `spawn_time`. All of that is
server state, so the same game plays the same, a LAN guest's and a replay's view included, and no `G_Rand` draw is
spent: phases drawn from the game's random stream would have shifted every later draw and needed a field in the
save. Units made on one frame still land on different phases.

### Measured in 1.29.2

`tools/parity/probes/acquire-scan-phase.j` (run it with
`python3 tools/oww.py parity tools/parity/probes/acquire-scan-phase.j --record`) puts three scanners on Lost Temple,
a Forest Troll Berserker of Neutral Hostile and two Footmen, and every 1.537 s makes a new Peasant 300 in front of
each, 40 rounds (2026-12-14):

- Each scanner acquired on a fixed phase of a 0.50 s cycle, its own: the gaps between its acquisitions were 1.508 or
  2.008 s, and the three units sat 0.06, 0.21 and 0.34 s into the cycle (an earlier run of the same scene).
- A Peasant was acquired 0.008 to 0.500 s after it was made, never later.
- Two runs of the same map gave the same trace to the millisecond (`--record` samples twice): the phases do not
  change from game to game, as the engine's do not.
- A creep made 0.50 to 0.95 s before its Peasant scanned anywhere in the half second, not at a fixed offset from
  its own creation (the spells worker's runs): the phase is set per unit, not counted from the birth.
- Changing a unit's owner (`SetUnitOwner`) makes its new enemies acquire it at once, so a probe must create the
  target, not convert it.

The engine scanned every 300 ms on a stagger by entity index, every unit always on the same frames as its
neighbours: a Peasant walking out of a camp's range from its edge was always caught, while in 1.29.2 one in four or
five got away. `t_acquire_scan_phase.c` checks the period and phase of one unit, that the phases of 200 creeps
spread over all five frames of the cycle, that a Peasant in range for 0.4 s escapes about one creep in five, and
that a second pass over the same births gives the same result.

The engine's trace of the probe gave delays of 0.104 to 0.590 s: the scan found a Peasant made on its own frame,
but `EVENT_UNIT_ACQUIRED_TARGET` reached its triggers on the next frame's event pass (`G_RunFrame` runs
`G_RunEvents` and `jass_runevents` before `G_RunEntities`, where the scan publishes it). `G_UnitAcquire` now runs
the pass at once (`G_RunEventsNow`), as the cast and order events do, and the probe gives 0.001 to 0.497 s, phases
0.0, 0.2 and 0.3 (`t_acquire_same_frame.c`). What remains is the 100 ms server frame: phases fall on frames, so two
units in five share one ([#1338](https://github.com/saschb2b/open-work-work/issues/1338)).

### Walking into range

A unit that walks into range is seen at the creep's next scan, as a unit that appears there is, and a map's own camp
creeps scan on the same half-second cycle as a creep made by script. Measured on Lost Temple (2026-12-14), a Peasant
walking in from 700 every few seconds, the step no multiple of 0.5 s:

| Probe | Scanner | | 1.29.2 | Open Work Work |
| --- | --- | --- | --- | --- |
| `acquire-walk-in.j`, 30 Peasants | Forest Troll Berserker made by `CreateUnit` | distance at acquisition | 458 to 537 (451 to 541 in a run with two more scanners) | 472 to 548 (453 to 529 before the event ran at the scan) |
| | | after the Peasant was within 500 (16 and 6 cases; the rest came before) | 0.04 to 0.22 s | 0.09 s (0.09 to 0.29 s before) |
| `acquire-camp-walk.j`, 12 Peasants | the camp at (1600, -7072): three Forest Trolls, a Rock Golem | distance at acquisition | 475 to 541 | 455 to 522 |
| | | after within 500 (6 and 7 cases) | 0 to 0.16 s | 0.09 to 0.29 s |

- **No scan on range entry and no faster cycle for camps.** The acquisitions of each scanner fell on one phase of a
  0.5 s cycle, spread over the half second of the Peasant's approach. A Peasant walks 95 in half a second, so the
  distance at the first scan falls anywhere from the range down by that much. The engine's delays sat a frame
  later until the event ran at the scan; its 0.01 s `in` timer still fires on 100 ms frames, so its "after within
  500" is a frame's skew, not the scan's ([#1338](https://github.com/saschb2b/open-work-work/issues/1338)).
- **The range reaches the edge of the target**, for every standing unit, not only a creep
  (`acquire-walk-in-player.j`, [crowd melee](crowd-melee.md#the-front)). A Peasant was acquired up to 541 from a
  creep of 500 acquisition range, centre to centre. The engine's farthest is 548, 500 plus both collision radii as `guard-range.j` measured
  above (529 while the event came a frame, 19 of a Peasant's walk, late).
- **1.29.2's phase drifts slowly**, by 0.008 to 0.009 s per round in both probes. Its scans fall on its own game
  steps, not on an exact 0.5 s grid. The engine's are exact.

So one scene cannot pin a creep's phase. The Lost Temple shore scene (`shore-attack.j`) had 1.29.2's Rock Golem camp
moving within 0.1 s of the Peasant reaching 500. That is one draw from the spread above: the engine's camp moved 0.3
s after, inside the same half second.
[#1340](https://github.com/saschb2b/open-work-work/pull/1340)'s switch from a 300 ms stagger to these phases moved that scene's first
swing from 3.7 to 4.0 s against 1.29.2's 3.14 s. Matching the scene would take 1.29.2's phase for that one unit; its
rule is not known.

## Neutral building sales

A sale at a neutral building (Mercenary Camp, Goblin Laboratory, Tavern) provokes the creeps guarding it.
`G_CreepGuardSale(shop, buyer, kind)` in `g_ai.c` is called by `G_ShopPurchaseUnit` and `G_ShopPurchaseItem`
(`g_stock.c`) after a completed sale, so a refused purchase (no gold, out of stock, no customer) provokes nobody.

| Kind | `[Misc]` key in `Units\MiscGame.txt` | 1.29.2 | World Editor label |
|---|---|---|---|
| `CREEP_SALE_UNIT` | `UnitSaleAggroRange` | 600 | Gameplay - Unit Sale Creep Aggro Range |
| `CREEP_SALE_ITEM` | `ItemSaleAggroRange` | 0 | Gameplay - Item Sale Creep Aggro Range |
| `CREEP_SALE_ABILITY` | `AbilSaleAggroRange` | 0 | Gameplay - Abil Sale Creep Aggro Range |

A range of 0 provokes nobody, so with stock data only a hired unit does; a map's `war3mapMisc.txt` can give the
other kinds a range. The stock values are also the fallbacks when the key is missing. Eligibility is the same as
for a started construction: an idle or naturally sleeping guard with an attack that can reach the target, no queued
or scripted order, not returning, not immobile. A natural sleeper is woken before its abilities are asked, because
natural sleep itself answers `A_NO_ACQUIRE`; a creep under the Sleep spell stays asleep (the order of
[camp assistance](#camp-assistance-and-target-eligibility)).

Not established by data, chosen here:

- **Whom the guards attack.** The buyer (the customer the shop served), not the unit that was sold. For a shop its
  owner buys from without a customer, the buyer is the shop itself.
- **Where the range is measured.** From the shop, to both the creep's guard anchor and its current position, as the
  construction notice does.
- **Ability sales.** The engine has no sale path for an ability yet, so nothing passes `CREEP_SALE_ABILITY`.
- **`NeutralUseNotifyRadius`** (`Units\MiscData.txt`, 900, "Creeps - Radius to Notice Neutral Building Use") is
  not read. No data file, script or editor string says what consumes it or what a creep does on noticing, so it
  is left alone rather than guessed.

Look the values up with
`build/bin/mpqtool -data "<Warcraft III folder>" cat 'Units\MiscGame.txt'`; the labels are the
`WESTRING_MISCVAL_USAR`/`ISAR`/`ASAR`/`NUNR` rows of `UI\WorldEditStrings.txt`, keyed by `Units\MiscMetaData.slk`.
Tests: `games/warcraft-3/game/tests/t_sale_aggro.c`.

## JASS and computer AI

`SetUnitCreepGuard` controls the Neutral Hostile guard policy.
`RemoveGuardPosition`, `RecycleGuardPosition`, and `RemoveAllGuardPositions`
operate on the existing computer-AI guard-post roster, not the creep leash.
Automatic preplaced-unit registration and replacement parity are incomplete.

## Persistence and testing

Save version **88** replaces the two mutually exclusive guard-phase booleans
with a serialized lifecycle enum. Older saves are rejected in accordance with
repository policy. Existing tests cover lethal assistance, retry bookkeeping,
anchor independence, enabled/disabled policy, and state round-trips.
Added integration tests exercise a real return `CAbilityMove`/waypoint through
`WriteGame`/`ReadGame`, and drive retry recovery through `G_RunEntities`.
`t_creep_reacquire.c` covers the next target after a kill and after a lost target, and the inverse cases (nobody
left, an idle enemy beyond the acquisition range, an attacker of another camp). `t_creep_retarget.c` covers a
creep leaving a fleeing target for the footman attacking it, chasing alone until the leash, and an explicit Attack
(a player's footman, a creep a script ordered) keeping its target.

Known gaps: complete JASS VM dispatch tests for guard natives, inverse tests
for ownership changes, retail camp membership, missed/absorbed hit leash refresh, exact high-level
target scoring, and multiplayer order replay. Passing unit tests will not by
itself establish retail parity. Build the affected WC3 target and run `make test`
before committing, per `CONTRIBUTING.md`.

## Explicit orders and ownership transitions

Accepted immediate Stop/Hold Position and active no-target abilities and
direct UI Move clear autonomous creep-guard ownership. A Shift-queued order
clears it only when it starts, so the running auto-acquired attack stays
leashed; when the leash fires with an order queued, the creep starts that order
instead of walking home. Internal ability-order notifications do not clear it. Ownership changes into Neutral
Hostile initialize a new guard anchor at the conversion location; transfers
out disable the policy. Neither path changes the independent Stop anchor.

## Final spawn placement and guard disabling

`unit_create()` can move a requested spawn to a nearby legal point after
`SP_SpawnUnit()` initializes the creep guard. For eligible Neutral Hostile
units, the final CreateUnit position replaces the initial guard anchor after
the unstuck search; later Move orders and normal displacement do not.

Disabling `SetUnitCreepGuard(unit, false)` cancels an active AI-owned return
Move through Stop cleanup without recording a new player Stop anchor.
An explicitly ordered Move is not interrupted, and already-idle guards do
not receive a new Stop order. Ownership transfers use the same non-recording
Stop cleanup when an autonomous return is active.

Regressions exercise collision-corrected CreateUnit placement, an active
return Move disabled mid-flight, preservation of an explicit Move, and
owner transfer without resetting the Stop anchor.
Run the affected build and `make test` locally before merging.

## Unit transformations

`G_TransformUnitType` passes the previous type to `G_SpawnUnitForm`. Only a fresh
spawn passes zero and publishes the creation orders. A morph restores the existing Neutral Hostile guard anchor,
enabled policy, lifecycle phase, and retry/damage timestamps after rebinding so
a morph away from the original position does not relocate its home or re-enable
a deliberately disabled guard. Newly created units still initialize normally.

On Lost Temple in 1.29.2, research `Redc` level 2 for Neutral Hostile and player 1. Register immediate
order listeners before creating each Druid of the Claw, then issue `bearform`. Both Druids issued Stop
(851972), 851974 and Bear Form (852138), in that order. Both were `edcm` five seconds later with no
repeat of the first two orders. The Gargoyle control refused Stone Form even with `Rusg` researched.
Reproduce [#2325](https://github.com/saschb2b/open-work-work/issues/2325) with
`python3 tools/oww.py parity tools/parity/probes/creep-bear-orders.j --record`.
