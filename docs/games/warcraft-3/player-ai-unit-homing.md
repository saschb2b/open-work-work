# A computer's units walk to its town

What 1.29.2 does with a computer player's new unit, measured for #1006 and #1008, and how much of it Open Work Work
does. The engine issues the guard orders, sends the unit walking home, gathers it there with `AImove` and sends it
home again after certain orders ([In the engine](#in-the-engine)).

Most of these units are led by the computer's defence captain, as a wave is by its other one:
[the units a computer keeps at home](player-ai-home-army.md) has its rules. The widget they walk to is that captain itself.

## Measured in 1.29.2

Plunder Isle with Player 2 a Human computer running the melee AI unless said otherwise. Points are relative to its
start location S, where its Town Hall stands; its Gold Mine is at (512, 576). The probes are `order-ends-computer.j`
to `-4.j` and the `p8` set (`walk-noai`, `walk-ai`, `take`, `back`, `guard`, `train`, `startb`) in the AI-heal probe
folder of the AI workers' notes, with their logs.

### Coming into play

- **Every unit and building of a computer player issues `stop` (851972) and the nameless 851974** as it comes into
  play, after its default autocast order (`healon` for a Priest): inside `CreateUnit`, when its training ends (a
  Footman from a Barracks), when its construction ends (a Farm, an Altar of Kings), with or without an AI script
  (`walk-noai`). A creep does the same ([autocast](autocast.md)); a user's unit issues nothing.
- **A new worker takes its job around those orders** (#1191, `workerskinds` with and without `MeleeStartingAI`): a
  Peasant or Peon issues 851974, `harvest` on the town's Gold Mine, `stop`, 851974, `harvest`; a Wisp the same with
  `smart` on a tree (retail named a second tree the second time, #1226); an Acolyte with no Haunted Mine 851974,
  `stop`, 851974. A Peasant with no mine left gives 851974, `stop`, 851974. A Footman or Ghoul keeps `stop`, 851974.
  `G_BotSendHome` gives a worker this sequence through `G_BotWorkerOrders`, the same as a recycled gold worker
  ([recycling](#recycling-a-gold-worker)); a town whose mine is Haunted or Entangled was not measured and keeps the plain pair.
  `t_ai_worker_create.c` covers each kind.
- **With its AI running, a unit then issues `move` (851986) and walks home**, still inside `CreateUnit` or at the end
  of its training. The move is a target-order event whose target is a widget that is no unit, no item and no
  destructable (`GetOrderTargetUnit` null, `GetOrderPointX` 0) standing at the home.
- **The home is the middle of the main hall and its town's Gold Mine**: (256, 288) here, and (-320, -224) with the
  two start locations swapped and the mine at (-640, -448) (`startb`). No melee script calls `SetCaptainHome`.
  Setting separate homes in the Human script sent a Footman and a Priest to the defence captain at
  (300, -500), with the attack captain at (-500, 250). Killing the hall at 1 s and creating a completed
  replacement at the other start at 7 s left the destination at (256, 288) at 2, 6, 8 and 13 s.
- **The other melee scripts** also sent Ghoul, Shade, Kodo Beast, Grunt, Archer and Crypt Fiend walking.
  Peon, Acolyte and Wisp did not walk. Orc used (256, 288). Night Elf used (288, 352) with its Tree of Life
  at (64, 128). Undead gathered at (256, 288) but the walk widget stood at (240, 336) (#1165).

### A walk target can differ from the gathering point

The Undead offset depended on the starting workers. Moving the Acolytes and Ghoul away before
`MeleeStartingAI` put the widget at (256, 288). Placing Human Peasants at the three Acolyte positions
(257, 304), (341, 304) and (299, 368) reproduced (240, 336) with a Human AI. The first free single
cell in the [placement search](unit-placement-cells.md) is centred there. Later workers crossing the
point do not continually replace the target. Both runs gathered at (256, 288).

Adding and removing a Farm near this start after the AI began left the target unchanged. At the opposite
start, use a Footman **east** of the hall at (1500, 500). The west spot is an isolated pocket and gave
repeated point orders. Both Human and Undead returned a target at (-320, -224) from the east, then
(-336, -272) in the scenes after a Farm at (-320, -192). The gathering point remained (-320, -224).

**An AImove pass moves the widget off a building** (#1165). The walk target left the home only on a pass that gave
AImove while a building stood on the widget. It then went to the first free cell of the
[placement search](unit-placement-cells.md) from the home, counting standing units' squares:

| Probe | Setup | Target |
|---|---|---|
| `widgetcrowdfarmb` | Farm at (-320,-192), four Footmen AImove'd at 7.008 | (-336,-272) from 8 s on |
| `widgetspotlateb` scene 4 | Farm at (-320,-256), Footman A stopped at (-302,-135) | (-272,-176): A's square holds the two nearer cells |
| `widgetaloneb` | the Farm alone, no pass | home |
| `widgetshortb` | Farm at (-320,-192) from 7 to 10 s, no pass in that time | home |
| `widgetcrowdb`, `widgetlogfoot4b` | four Footmen at the home, no building | home |
| `widgetreleaseb` | Farm removed after the move | stayed moved |

The `widgetlog*` probes hold the widget handle from the first walk and log its position every tick, in a fresh game
per case. With no building on the widget it never moved. Retail's Farm, asked for (-320,-224), stood at (-320,-192)
or at (-320,-128), wherever the Peasants on their gold route left room, so the widget does not keep buildings off.

Native: `G_BotMoveWidgets` runs after a pass that gathered the units at home (`G_BotArmyGoOn`, and `G_BotGatherHome` for a
script without a home army). Where a live structure's collision circle covers a captain's `home_widget`, it searches again
from the home with the zero-collision marker of `G_BotSetCaptainHome`. Structures block that search by their circles; with
a Farm's 72 the native search gives retail's cells for both moved cases above. `t_ai_home_widget_shift.c` covers the move,
the stay after removal, and units without a building. Native's `CreateUnit` puts that Farm at (-384,-128), off the widget,
so on the real map the target still stays at the home (#1310).

### Units and their orders on the walk

- **Which units walk**: Footman, Knight, Rifleman, Priest, Sorceress, Paladin, Gryphon Rider, Siege Engine, Flying
  Machine, Water Elemental, a Grunt and a Sheep given to the Human computer. Not a Peasant or Militia: the AI sends them to harvest instead (a new Peasant issues
  851974, `harvest`, `stop`, 851974, `harvest` on the mine). Not artillery: a Mortar Team, Catapult, Meat Wagon or
  Glaive Thrower issues `stop` and 851974 and stays. The Siege Engine (instant weapon, siege attack) walks, so the
  weapon type decides (`artillery` or `aline` in `weapTp1`), not the attack type. Units made before the AI started
  (`MeleeStartingAI`) never walk and are never gathered, and four Footmen made while the AI was answering the death
  of two of its units walked nowhere (`back` s8 to s11).
- **The walk ends at the home or short of it**: 149 short, and twice at (-177, 352), probably where the town's buildings
  block it. On the way the unit casts nothing of its own: a Priest passed its mate at 40% life and healed it never
  (#1008); a script's `stop` right after `CreateUnit` kept it in place and it healed at 0.023 s and every 1.53 s.

### Guard positions

The walk is the AI's guard position: the natives that remove it end the walk. What else they do to a unit is in
[units a script takes from its computer](player-ai-released-units.md).

- **`RemoveGuardPosition` right after `CreateUnit`** issues `stop`; the unit stays and is never gathered, near or far
  from home (`guard` s1, s3). The same during the walk, at 1.5 s, stops it too, and a later script move does not end
  in a walk back (s4).
- **`RecycleGuardPosition` right after `CreateUnit`** issues `stop`, `undefend`, `stop`, 851974 and `move`: the walk
  starts again (s2). A Footman stopped at 0.5 s and recycled at 1.5 s gave the same sequence. Removing
  the guard first omitted the leading stop. Paladin and Grunt omitted `undefend`, and the Mortar Team
  issued two stops and 851974 without a walk.
- **`RemoveAllGuardPositions(Player 2)`** before `CreateUnit` changes nothing: the unit walks and is gathered (s11).

### Recycling a gold worker

On Plunder Isle a computer's Peasant stopped at 0.5 s and recycled at 1.5 s issued
`stop`, 851974 and `harvest` on the Gold Mine **twice** at 1.5 s. A Peon gave the same sequence.
Removing the guard at 0.25 s skipped the first stop. Removing the mine instead left two pairs of
`stop` and 851974. All three controls gave the same orders with `MeleeStartingAI` disabled (#1170).

A Wisp gave the same orders with `smart` on a tree (`ai-harvest-released.j`).

`G_BotRecycleWorker` asks the town for its mine or tree and orders the worker directly. It does not change
the script's harvester reservations or add the worker to the combat gathering list. It drops the worker from
`bot->gatherers`, so the next harvest pass assigns it again ([gathering](player-ai-gathering.md)). The runtime list of
removed guards checks the edict's spawn time. Bot shutdown and a successful load clear the list, since
loading can restore the same edict address and spawn time. `t_ai_worker_recycle.c` exercises both resets.

### Gathering at the home

This is the defence captain's order to its group once everybody is near it
([gathering](player-ai-home-army.md#gathering)). What the probes with one or two units showed of it:

- **The AI gathers its units near the home with `AImove` (851988)**, a point order to the home, on its tick at whole
  game seconds + 0.008 s: a unit made at 0.5 s got it at 1.008 s. It takes a unit once it is within one distance of
  the home: a Footman stopped 852 or 855 away got it, one 858, 861 or more away did not (`range`); a trained Footman
  walking in got it at 25.008 s, 731 away. That is a group of one's 825 and the Footman's collision, 31. On arrival a unit
  that was sent alone issues 851974 twice. Whoever comes later has everybody gathered again (`ai-home-late.j`).
- **It takes** Sorceress, Rifleman, Knight, Gryphon Rider, Mortar Team, Water Elemental, Militia, Grunt, Paladin,
  Priest, even a Sheep; never a Peasant. A script's `stop` or `move` at creation does not keep a unit out: `AImove`
  at 0.008 s overrides the script's move.
- **A unit not yet gathered that is out of range or hidden holds the gathering back**: no other gets `AImove` until it
  is near, shown or released (`ai-gather-held.j`,
  [units a script takes](player-ai-released-units.md#gathering-at-the-home)). The paused units of `take` s22, `back`
  s14 and `guard` s9 did so because they stood out of range. One paused near the home does not, nor does one whose
  guard position was removed (s10).
- **An arrived Footman that is moved 400 or 900 away** at 4 s got no further `AImove` for 11 s: the captain calls nobody
  before he is lost, for a group of one 1056 off. Recycling it at 4 s instead gave a new `AImove` at 4.008 s and two more
  851974 at 4.359 s.

### When an order ends

The original `walkback` scenes moved 200 east from **where the unit had reached**. Changing the time also
changed the destination. The apparent 1.102 s cutoff was an artefact of a tree line (#1006).

Start a Footman or Paladin at S + (-1500, 500) ten seconds into the game. Issue each point order at 0.5 s to
S + (-998, 426). Log issued orders and sample `GetUnitCurrentOrder` every 0.1 s. Repeat after removing the
destructables in S + (-1700, 100) to S + (-500, 900). Both units gave the same results. Each return below is
851974 followed by the target order `move` to the home widget.

| Order | Trees present | Trees removed |
|---|---|---|
| Move | One return | Stays at the destination |
| Patrol | One return at the first turn | Keeps patrolling |
| Attack-move | Two returns in the same instant | One return |

Moving to the same trees at 1.5 s also gave a return, while moving to (-1300, 200) at either time gave none.
At (-1200, 480) only the larger Paladin returned. A Footman attacking a unit returned once when its target died.
A paused enemy beside the initial walk elicited no attack. An enemy that attacked drew the answer in
[A hit on the walk home](#a-hit-on-the-walk-home), which is distinct from a script's attack order.

A user's unit and a Neutral Hostile unit issued no 851974 after a clear move or a scripted Holy Light. Moving
into the trees gave the user's unit none either, but Neutral Hostile issued 851974 then attack. After
`RemoveGuardPosition` the computer's blocked move gave 851974 alone (#1164). Repeating the move to
(-998, 426) without a melee script gave 851974 and a point `attack` back to the computer Footman's own
spawn at 2.305 s, then two 851974 on arrival at 4.102 s (#1181). Moving the spawn to (-1300, 200) or
(-1400, 350) moved the target with it. A clear move gave neither order. `G_BotReturnToSpawn` waits until
the stand transition finishes so it cannot overwrite the attack. A new order cancels the return.

A Neutral Hostile Footman issued attack towards S after **both** destinations, at 2.313 s after the blocked
move and 1.813 s after the clear one. Only the blocked move emitted 851974 (2.305 s). With no starting units
there was no attack. A lone enemy Town Hall at (-320, 64) drew an attack to its position even before a move.
Putting that hall at (512, 64) instead gave no attack. This acquisition is independent of the spawn return.

The older Footman sample (`order-ends-computer-3.j` s7) reproduced. After the move at 0.5 s it stood at
(-1195, 473), 1463 from home, outside gathering range. The second move at 4 s aimed at (-995, 473) among trees.
It issued the pair at 4.617 s and was first gathered at 7.008 s.

In separate scenes a Paladin moved 200 east at 0.5, 1 or 1.5 s. Only the first and last moves brought it back.
Stop, Hold Position and a script's Holy Light at each of those times ended without a return. With a paused
Footman at 40% beside it and a stop at 1 s, the Paladin ordered its **own** Holy Light at 3.008 s on the
[3 s beat](ai-spell-casting.md#when-a-unit-gets-its-turn), then issued the pair at 5.313 s after its backswing.

### A hit on the walk home

Probes `fight` and `fight2` (the homing kit's `run.py`, logging every attack start and every hit with the life left):
a computer's Footman at S + (-1500, 500) on its walk home, attacked from 1.5 s by player 0's Footman made 106 ahead
of it.

| Scene | First hit taken | Second hit | Attacker gone |
|---|---|---|---|
| `fight` s1, attacker with 20 life | 2.172: point `attack` where the attacker stood | 3.523: `move` 189 away from it; 4.008 `attack` again | dies 4.938: 851974, `attack` at its corpse, `AImove` home |
| `fight` s2, 2000 life | 2.125: the same | 3.477: the same; later hits nothing | removed 10.000: the same three |
| `fight` s3, guard position removed at 0.5 s | no order: it fought back as an idle unit | | |
| `fight2` s1 to s4 (Grunt, Rifleman, attacker paused after its hit, two attackers) | the same answer at the first hit | a step away in s1 and s4 | 851974, `attack`, `AImove` |

The answer comes in the instant of the hit, at 97% life, so it is no flee (#868). It is the defence captain's, which takes
whoever hits one of its units and goes for him with all of them. So is the `AImove` with which a unit already home answered
an enemy near the town (`fight` s6, 8.070 s). The step away at 409 life and the attack after it are explained under
[what follows a step](ai-unit-flee.md#what-follows-a-step).

### An ally's building is hit

Probe `tools/parity/probes/ally-defend.j` (#1627), one scene per game, picked by `ad_pick`. Lost Temple: Player 2 is
the computer the game puts in the unused slot, given the melee start and `human.ai` (which turns on `SetDefendPlayer`)
and allied with Player 1 both ways. Four of its Footmen are made 1400 from its start toward the map's middle (walk) or
350 from it (home). A Player 1 Farm with a paused Player 1 Footman beside it stands D from the start on that line, and
three Neutral Hostile Footmen beyond it attack the Farm, 1 s into a walk scene and 10 s into a home scene. The home is
345 behind the start. Times are from the scene's start.

| Scene | Farm first hit | The computer's Footmen |
|---|---|---|
| walk, D 1500 | 2.0 s | `attack` at the attacker on their gathering ticks, 3.007 and 4.007 |
| walk, D 3000 | 3.5 s | `AImove` home on the 5.007 tick; `AImove` to the attacker at 6.937 |
| walk, D 2000 and 2500 | 8.2 and 8.3 s, after they were gathered | `AImove` to the attacker on the hit's frame |
| home, D 1500 to 3000 | 11.0, 17.2, 17.3 and 3.0 s | `AImove` to the attacker on the hit's frame |
| home, D 1500 | | `attack` where the attacker stands as they arrive, 18.5 s |

All of it is the [defence captain](player-ai-home-army.md)'s answer to a hit on the computer's own town, which an ally's
building is a part of with `SetDefendPlayer`:

- **A hit on a building is what counts**, or one beside something of the computer's own. The paused Footman was hit 2.2 s
  and 5.6 s into the home scenes at 1500 and 3000, with nothing of the computer's near, and nobody moved. A creep that hit
  him beside a Farm of the computer's drew all of them in that instant (`ad_pick` 4 with `ad_owner` 1, #2954).
- **They answer at any distance**, on the frame of the hit. With the captain already in a fight with somebody who hit one
  of them, or with the enemy in its sight, they get `attack` instead.
- **The late answers** (walk 3000, and 1.74 to 2.2 s after a far gathering in the earlier runs of #1627) have two reasons.
  A unit calls for help at most every 3 s, whoever hits it, and a Farm hit first by nobody the computer minds is silent for
  so long. The captains hear only the first call between two even seconds of game time
  ([#1783](https://github.com/saschb2b/open-work-work/issues/1783)).
- **The orders on whole seconds** (`move` home, `attack` at the attacker, `move` home again) are the captain letting him go
  after three looks without a call, and taking him again at the next one. The Farm calls no sooner than 3 s after the last
  time, at the next blow then, so on a long way the army turns round though the attack goes on: at 6.0, 3.0 s after the
  first hit, in the home scene at 3000. In the one at 1500 it went on without a word. Its captain had
  [set out late](player-ai-home-army.md#the-towns-attacker) and was not 710.6 from its home yet at the third look.

## In the engine

`G_BotUnitReady` (`g_bot.c`) is where a unit reaches the bot: from `unit_create` (CreateUnit), from the end of training
(`ai_train_build`) and from `G_CompleteConstruction`. It calls `G_BotSendHome` (`g_bot_home.c`):

- a unit or building of a player whose `jass.controller` is `MAP_CONTROL_COMPUTER` issues `stop` and 851974 through
  `G_PublishGuardOrders` (`g_monster.c`), the creeps' call;
- while the player's AI script runs, a unit that is no structure and no worker (`G_UnitIsWorker`, the Peon
  classification) joins `bot_t.homing` and the defence captain's group (`G_BotEnlist`), unless an open guard post of its
  type takes it (`G_BotTakePost`);
- of those, one that does not harvest gold (`S_HarvestGathers`) and has no `artillery` or `aline` first weapon
  publishes a target order `move` on a shared waypoint at the captain and walks there (`order_move`, as the captains'
  other moves do: the script path refuses a `move` on a widget that is no unit).

What the captain's units do from then on is in [the home army](player-ai-home-army.md#in-the-engine). The rest of this
section is for a script that has not called both `StopGathering` and `CreateCaptains`, which every stock one does: nobody
leads its units, and `ai/g_bot_home.c` looks after each by itself.

`G_BotGatherHome`, from `G_BotRunFrame`, drops dead units from `homing`, publishes 851974 twice for a gathered unit
whose `AImove` has ended (`G_GetCurrentOrderId` 0), and on the frame that starts each game second (`level.time % 1000
< FRAMETIME`) gives every unit not yet gathered a published point order `AImove` and a move there, unless one of them
is hidden or `BOT_GATHER_RANGE` (856) or more from the home. A paused one waits for the next second after its pause. A
gathered unit ordered elsewhere is done with, and so is a Ghoul a harvest pass took.

A hit taken on the walk (`T_DamageInternal` calls `G_BotHomeHit` once the unit survived it) by an enemy unit, while the
unit is still on its move to the home widget, issues a point `attack` where the attacker stands and puts the entry in
`BOT_HOMING_FIGHT` with the attacker and its `spawn_time`. `G_BotHomeFight`, on every pass of `G_BotGatherHome`,
follows where the attacker stands. Once it is dead, removed (`G_IsDeferredFree`) or its edict holds another unit,
the unit publishes 851974, a point `attack` at that last place and is gathered with `AImove`. That comes a frame
after the death, as the AI's pass runs before the units' thinkers. A script's order of another kind ends the answer
and leaves the unit out. `t_computer_unit_walk_hit.c`.

A hit on an ally's building reaches the captain through `G_BotTownHit` (`ai/g_bot_threat.c`), as one on the computer's own
does: `SetDefendPlayer` on, the owner without a script and allied with the computer both ways, and the attacker its enemy.
On a nonlethal primary hit `T_DamageInternal` dispatches the orders of all of them together before the building's own
damage callback, as 1.29.2 did in every recording, and rechecks the participants in case a listener removed one.
`t_bot_ally_defend.c`, `t_ally_defend_callbacks.c`.

Until [#3391](https://github.com/saschb2b/open-work-work/issues/3391) a part of its own answered for allies alone, fitted
to these recordings: a reach of 2450 round the home, `attack` on the gathering tick and one attack on arrival. The
captain's rules give all of that without it. The second round of orders at 6.0 s near the Farm, 851974, `attack`,
`AImove` and `move` home, is its patience running out between two hits on the Farm, at 5.789 and 6.211 s.

`G_EndCurrentOrder` notifies `G_BotMoveEnded` once for a point move. A blocked move outside the active
homing list publishes 851974 for a computer or creep, ending that order immediately. An active guard
leaves the event to `G_BotWalkBack`, which pairs it with the walk after the unit has entered stand.
`t_ai_blocked_move.c` counts both events and checks the clear ground and user controls.

`G_BotBlockedPoint` checks the issued point against the unit's pathing radius. The resolved waypoint can be a
walkable cell beside the trees even when the requested point is blocked. Patrol changes legs without ending
the order. `ai_stand` tells `G_BotIdleCast` when a Hero cast on its own, so a scripted spell with the same order
ID does not cause a return.

`G_BotStart` gives both captains their default homes (`G_BotTownHome` in `ai/g_bot_captain_home.c`): the defence captain,
where new units walk, the middle of the main hall and its mine, and the attack captain
[a place behind the hall](player-ai-captain-walk.md#its-home-without-setcaptainhome). `G_BotSetCaptainHome` keeps the
point for gathering and places `home_widget` once with `G_FindUnitUnstuckPosition`. A hall that works no mine is the
home of both itself. Without a hall the defence captain has none and nothing walks. When that hall falls, the homes
[move to the newest other one](player-ai-captain-walk.md#its-home-without-setcaptainhome) and new units walk there
(`G_BotHallLost`).
The stock `common.ai` calls `CreateCaptains` during `StandardAI`. Clearing their orders and membership erased
both destinations, so `G_BotCreateCaptains` must initialise the town home again. The old `test_idle.ai`
fixture skipped that call. `test_create_captains.ai` exercises it.
`G_BotRemoveGuardPosition` stops any unit of the computer, drops it from `homing` (`G_BotRemoveHome`) and leaves it to
the script ([units a script takes](player-ai-released-units.md#in-the-engine)). `G_BotRecycleHome` drops the old
assignment before sending the unit home again, so it can be gathered again exactly once. Workers remain under harvest
control.

Tests: `t_computer_unit_walk.c` (no AI, AI walk, worker and artillery, `RemoveGuardPosition`, trained, built),
`t_computer_unit_gather.c` (range and the second tick, arrival, a worker, what holds the gathering back),
`t_computer_unit_walk_back.c` (issued orders on open and blocked ground) and `t_ai_guard_return.c`
(captain creation, Heroes, the two Footman moves, Patrol, attack-move and both sources of Holy Light).
`t_ai_recycle_guard.c` checks stopped, removed and arrived guards with separate captain homes.
