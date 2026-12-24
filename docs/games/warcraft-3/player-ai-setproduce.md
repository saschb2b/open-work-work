# What SetProduce Answers

`SetProduce(qty, id, town)` is the one native Blizzard's build loop makes units and buildings with. Its boolean
decides whether the loop goes on to the next entry of the build order, so what "true" means matters more than it
looks. In 1.29.2 and here it is true when **the whole request started**, and for a unit or Hero also while it **waits**:
a finished producer of it stands idle, or a dead Hero of it is not being revived yet. Everything else is false, and
`SetUpgrade` is [always false](#measured-every-answer).

## Measured: every answer

1.29.2 and this engine, three asks per case, one after another (#2905). The map script sends the request with
`CommandAI`, the AI script answers through its player's name. All rows of both probes match:

```sh
I=Scripts/produce-answers.ai=tools/parity/probes/produce-answers.ai
python3 tools/oww.py parity produce-answers --ensure --timeout 400 --import $I
python3 tools/oww.py parity produce-buildings --ensure --timeout 400 --import $I
```

| Request | Answers | Why |
|---|---|---|
| Footman, idle Barracks | true, false, false | started, then the Barracks trains |
| Footman, idle Barracks, no gold | true ×3 | waits |
| Knight, idle Barracks without a Keep | true ×3 | waits, though a requirement is missing |
| Footman, one of two Barracks trains | true, false, false | the idle one took it |
| Two Footmen, one Barracks | false ×3 | one started, none idle for the other |
| Footman, Barracks training, unfinished or missing | false ×3 | nothing to wait for |
| Peasant, hall upgrading to a Keep | false ×3 | a busy producer |
| Hero, idle Altar | true, false, false | as any unit |
| Hero, Altar training another, unfinished or missing | false ×3 | as any unit |
| Hero who lives already, idle Altar | true ×3 | waits, though the type limit forbids it |
| Dead Hero, Altar idle or training another | true, false, false | his revival started, then runs |
| Dead Hero, no Altar or no gold | true ×3 | waits |
| Hero after `SetNewHeroes(false)` | true, false, false | trained all the same, melee and campaign AI |
| Farm, one Peasant, idle, mining or building | true, false, false | ordered, then he is away |
| Farm, two or three idle Peasants | true, true, false | the first stood at his site after 2 s |
| Farm, Barracks and Altar at once, five idle Peasants | true, false, false | one order at a time |
| Two Farms, three idle Peasants | false ×3 | never both at once; the first two asks order one each |
| Farm, no gold or no lumber | true at every ask | the order goes out and [comes to nothing](#a-building-without-the-money) |
| Farm, a Peasant on a move order, or none | false ×3 | nobody is sent |
| Farm, a Peasant patrolling, attacking a point, hidden or released | false | nobody is sent ([units a script takes](player-ai-released-units.md)) |
| Arcane Sanctum without its requirement | false ×3 | a building never waits |
| Keep, idle hall | true, false, false | the upgrade started |
| Keep, hall training, or no gold | false ×3 | a building never waits |
| Castle without an Altar, tower upgrade without a tower | false ×3 | a building never waits |
| Unknown id, quantity zero | false | |
| `SetUpgrade`, also when the research starts | false ×3 | |

- **One building order at a time.** While the AI's worker walks to his site no other is sent, whatever the building.
  The next order goes out once the construction has begun, with the same sites in both engines. A worker whose build
  order came from a map script instead was taken off it in 1.29.2 and counts as the AI's own here.
- **The creep camp.** Player 1's start on Lost Temple has creeps in reach of its Peasants. The probes remove them. A
  Peasant hit on its way gives up the building here, unlike in 1.29.2, so the same site was ordered again
  ([#2982](https://github.com/saschb2b/open-work-work/issues/2982)).

### A Building Without The Money

`produce-unpaid.j` asks for a Farm every two seconds, twelve times, with the creeps removed (#2983):

```sh
python3 tools/oww.py parity produce-unpaid --ensure --timeout 400 --import $I
```

1.29.2 never asks for the price. The newest free worker outside the mine hears the Farm as an order on its site, 851974
and its work again: `harvest` at the town's Gold Mine, also when it stood idle, or 852660 with gold on its back, after
which it stands until the next ask. The answer is true, at every ask. It is false only while nobody is outside the mine.
With the money there again the next ask really orders the Farm. An upgrade without the money is false.

`G_BotSendBuilder` (`ai/g_bot_site.c`) raises the same orders, `G_BotWorkAgain` (`ai/g_bot_home.c`) finds the work. Ours
sent nobody and answered false. `StartUnit` asks only for what it can pay, so the stock build loop never gets here.
`u05x02.ai` and `u05x03.ai` ask for their Guard Towers directly.

## Evidence (1.29.2)

Read the scripts with `build/bin/mpqtool -mpq "<data>/War3x.mpq" cat 'Scripts\common.ai'` (through `-data` the file
prints once per archive).

- `common.ai`, `StartUnit` (line 1219): returns `true` when `TownCount(unitid) >= ask_qty`; returns `false` with the
  comment `// if we're waiting on gold/wood; pause build orders` when not even one is affordable out of
  `total_gold`/`total_wood`; otherwise deducts `cost * need_qty` from those two running totals ("whether we make
  right now what we're requesting or not, assume we will and deduct the cost of the units from our fake gold total
  right away") and ends with

  ```
  // give the AI a chance to make the units (it may not be able to right now
  // but that doesn't stop us from trying other units after this as long
  // as we have enough money to make this AND the needed, unbuilt ones)
  //
  return SetProduce(afford_qty,unitid,town)
  ```

- `common.ai`, `OneBuildLoop` (line 1343): `if not StartUnit(qty,id,build_town[index]) then return`. A false ends
  the pass; the next one starts two seconds later from the first entry. `BuildAttackers` (campaign scripts' attack
  waves) leaves its loop the same way.
- The comment promises more than the native does: a request that cannot start now ends the pass too, unless an idle
  producer or a dead Hero makes it wait ([every answer](#measured-every-answer)). Reading the comment alone, the
  engine answered true for nearly every unit it knew until #2905.
- `StartUnit` never looks at food, a producer or a requirement, and no script tests for them before asking. The
  build orders rely on that: `human.ai` has `SetBuildUnit( 1, hero_id )` ahead of the Peasants, Footmen and Farms
  of the opening while the Altar is still being built, and `SetBuildUnit( 1, KEEP )` among requests for Peasants
  that the same hall trains.
- The other callers ignore the result: `u05x02.ai`, `u05x03.ai` (`call SetProduce(count,GUARD_TOWER,-1)`),
  `u05x07.ai`, `u05x11.ai` (`ZIGGURAT_2`), `h05xD.ai` (`call SetProduce(1,unitid,-1)`), `ConvertNeeds` and
  `CampaignBasicsA` (through `StartUnit`). `demo.ai` carries the same comment above its own two-argument call.
- `o05_darkgreen.ai` asks for `HIPPO_RIDER`, which no building trains, ahead of `CHIMAERA` in one wave
  (`CampaignAttackerEx( 2,2,2, HIPPO_RIDER )`, then `CHIMAERA`). No producer means false, so the Chimaeras wait until
  every rider has been merged from an Archer and a Hippogryph.

## Measured: one unit at a time

Retail 1.29.2 on the Plunder Isle probe kit (`buildlogq`: stock `human.ai`, 50000 gold, every
`EVENT_PLAYER_UNIT_TRAIN_START`, `_FINISH`, `CONSTRUCT_START` and research start of the computer logged through
`Preload`; #1606):

- Each producer trains **one unit at a time**. The Town Hall started each Peasant 1 s after the last one finished
  (s1 6.1, 22.1, 38.1, 54.1, 70.1, ...: 15 s of training and the next pass of the 2 s build loop), the Barracks
  each Footman 2 s after (74.1, 96.1, 118.1, 140.1, 162.1). Nothing was ever queued behind a unit in training.
- Every building waited for the unit entry ahead of it in `build_sequence`. "9 Peasants", asked with two missing,
  started one at 22.1 and the second Farm did not follow; it was placed at 42.8, after the ninth Peasant had started
  at 38.1. Likewise Farm three after the eleventh Peasant and the first Footman (76.0), Farm four after the
  fourteenth Peasant (125.9), the Blacksmith after the fifth Footman (166.3) of a Barracks that had been training
  and short of food. So the native answered false while its producers were busy and the request could not start all
  it asked for, and `OneBuildLoop` ended its pass there.
- A request that started everything it asked for went on in the same pass: the first Farm was placed 3 s after the
  seventh Peasant started, as fast as a worker walks there.
- Measured directly with an AI script that runs `if SetProduce(1, 'hfoo', -1) then call SetProduce(1, 'hhou', -1)`
  every 2 s beside a finished Barracks (`buildaiq`, `buildaiqc`): while the Barracks trained, no Farm followed, and one
  did on each pass a Footman started (s1 15.8, 35.5, 58.7). With the Barracks **idle but the player out of food**
  (12 of 12) the answer was **true**: a Farm on every pass from 4.1 s, and the Footman only once the first Farm was
  finished. A missing price on an idle producer is no refusal.
- A Peasant asked of a Town Hall that is upgrading to a Keep answers **false**, like a busy trainer (#2886,
  [requests while a building is not ready](building-construction/structure-upgrades.md#requests-while-a-building-is-not-ready)).
- A Cannon Tower asked for with no worker and no Scout Tower left to upgrade answered **false** on every later call
  in Footman Frenzy ([the runs](footman-frenzy-ai-research.md)).

Before this, the engine filled producer queues up to `MAX_BUILD_QUEUE` and answered true for every known unit: at
0.1 s it queued seven Peasants and seven Footmen, `StartUnit` counted them all, and the build order ran several times
as fast as 1.29.2's (Blacksmith 22 s in, Arcane Vault 68 s, against 166 s and 308 s).

The same runs found a second accelerator: the **Construction Site Indicator** of an ordered building
(`G_CreateBuildPreview`, a spawned unit of the building's type sent to its owner only, `SVF_OWNER_ONLY`) passed for a
finished building. `GetUnitCountDone(BLACKSMITH)` counted it, so `human.ai`'s `c_smith_done` asked for Blacksmith
researches before a worker had begun one, and they were queued in the indicator; one of a Barracks took Footmen.
`G_BotUnitAlive` and `GetUnitCount`/`GetUnitCountDone` now skip owner-only edicts (every one is a marker).

With both, the native timeline on the same kit (start of each Peasant and building, s1 seconds) matches 1.29.2:
Peasants to the frame, Farms at 42.7, 74.8 and 122 against 42.8, 76.0 and 125.9.

Two more accelerators, fixed after: trainees regenerated life and finished early (#1612), and **Auto Repair power-built
the computer's constructions** (`SetPeonsRepair(true)` turns Repair autocast on): an idle Peasant joined the Barracks
as a helper and it took 55.7 s. In 1.29.2 (`buildlogrep`, no AI) a Peasant with `repairon` stood idle 300 units from a
Barracks another Peasant built and got no order for its whole 60.07 s; Auto Repair now never joins a construction its
builder works on (`skills/s_repair.c`, `t_autorepair_construction.c`), while the player's own Repair order still
power-builds. With these the first Footman starts at 76.1 against 74.1 (the Barracks began 0.5 s later).

**Opening pace rechecked (#1606).** Two native `buildlogq` runs at `b463593aa` gave the same first five
Footman starts. The old 20-second spacing and early Defend research no longer reproduce. The opening
still differs in when the builder reaches the site. Times below are seconds from scene 1.

| Event | Native | 1.29.2 |
|---|---|---|
| Barracks construction | 14.5 | 13.883 |
| First five Footman starts | 76.1, 98.1, 120.1, 142.1, 164.1 | 74.102, 96.102, 118.102, 140.102, 162.102 |
| Blacksmith construction | 172.3 and 172.5 | 166.273 |
| Defend by 240 seconds | No | No |

**A pass near completion (#2342).** On a flat map give Player 1 a hall, a finished Barracks, eight Farms
and 50000 gold and lumber. Call `InitAI()` so `GetGold()` reads the computer's resources. Every two seconds,
either ask for one Footman when count equals done, or reset the build array, call
`SetBuildUnit(GetUnitCountDone('hfoo') + 1, 'hfoo')` and run the stock `OneBuildLoop()`. Its sole entry
calls `StartUnit`. Log count, done and `TownCount` before the call, using a string array for digits
(`I2S` returned empty strings in the retail AI). Record train events with `R2SW(TimerGetElapsed(clock),1,5)`.

Both loops on both engines saw 1/0/1, 2/1/2 and 3/2/3 on passes 20, 42 and 64, and started at 0, 22 and 44 seconds:
the Footmen of those runs end just after the pass they are due on. Others end just before it and are replaced on it,
such as one begun at 110 s. Which of the two follows from the second the unit was begun at
([the clock's steps](tick-clock.md)). `wc3_ai_train_pass.*` covers both, `tools/parity/probes/production-ticks.j`
compares 285 s of Footmen, Riflemen, Heroes, researches and hall upgrades. Until #2342 every unit due on a pass was
still in training here when the script looked, so its successor waited two more seconds.

**A waking thread (#2342).** Repeat the direct loop inside `StartThread`. After the check at 20 s
sleep 0.1 s, then repeat the same cycle from that wake. With a finished Barracks and six Farms,
retail finished at 20.00266 and 40.10120 and started the next two at 20.10001 and 40.20001.
Native finished at 20.00000 and 40.10000 and started at 20.10000 and 40.20000. The first pass
after completion can train again. This control separates the timing of the next check from any
fixed two-second cooldown.
`python3 tools/oww.py test wc3-engine 'wc3_ai_train*'` checks the queue on every frame for both loops.

**Measuring.** `python3 build/probe/run.py buildlogq` (the local retail probe kit; results in
`build/probe/buildlogq.log`) and the same map natively: `lobby_start_local "Maps/buildlogq.w3m"`, `lobby_config 2 2
PlunderIsle`, `lobby_slot 0 1 0 1 1 0 0 1 100 Player`, `lobby_slot 1 1 1 2 1 1 1 1 100 Human`, `map
"Maps/buildlogq.w3m"` in an `+exec` file, `-com_fast_forward +com_frame_limit 2600`, the map in
`$XDG_DATA_HOME/warcraft-3/Maps/`; the `Preload` log lands in `$XDG_DATA_HOME/warcraft-3/CustomMapData/` once the
probe's 240 s are up (a shorter run writes nothing). Its s1 times start about 10 s into the game.

## What the engine does

- `SetProduce` (`games/warcraft-3/game/api/api_ai.h`) answers true when `qty > 0` and either `G_BotProduce` started all
  `qty` or `G_BotRequestWaits` is true. `SetUpgrade` starts the research (`G_BotUpgrade`) and answers false.
- `G_BotRequestWaits` (`games/warcraft-3/game/ai/g_bot_trainer.c`): never for a building. For a type the player owns a
  dead Hero of, while he is not being revived. Otherwise while one finished producer of the town that trains the type
  has nothing in training and is not upgrading, whatever its train command lacks.
- `G_BotBuilder` (`g_bot.c`) passes over a worker the script has in hand (`G_BotWorkerBusy`), as 1.29.2 does.
- `G_BotProduce` answers how many of `qty` started; the engine's own caller (`G_BotFillGuardPosts`) spends a guard
  post's replacement only on a unit that entered a queue. A trainee goes only into an **idle** producer of the town
  (no unit training, empty queue, train command AVAILABLE), the one nearest the town hall first, so a request
  starts at most one unit per producer. It also stops at a refused train command, no worker or build site, another
  worker's footprint still pending, a dead Hero no Altar can take.
- A waiting request creates nothing the script can count. `GetUnitCount`, `GetUnitCountDone` and
  `GetTownUnitCount` see queued trainees, constructions and builders' `build_project` orders only, so `StartUnit`
  asks again on the next pass until something really started.
- The native first answered `made > 0`, then true for every known unit, since #1606 with the busy producer as the one
  exception. #2905 measured the rest: a pass does end at the second building of a pass, at a Hero whose Altar is
  unfinished or busy and at a Keep whose hall is training, and it goes on behind an idle producer without food.
- The stock `human.ai` on Lost Temple started the same things at the same seconds before and after #2905: a busy
  producer or a price ended its passes already. Scripts that ask for towers or Heroes they cannot get feel it, such as
  Footman Frenzy's threatened clans.

## Tests And Checks

- `python3 tools/oww.py test wc3-engine 'wc3_ai_setproduce.*'` (`games/warcraft-3/game/tests/t_ai_setproduce.c`,
  scripts `Scripts/test_set_produce_waiting.ai`, `test_set_produce_builders.ai` and `test_set_produce_answers.ai`, which
  asks one native per waiting AI command and fails on the wrong answer): the rows above for units, Heroes and
  buildings, the worker on a script's order or released, and what each request costs.
- `python3 tools/oww.py test wc3-engine 'wc3_bot_train_idle.*'` (`games/warcraft-3/game/tests/t_bot_train_idle.c`,
  script `Scripts/test_set_produce_busy.ai`): one unit per idle producer; two Footmen asked of one Barracks start
  one and answer false, a second ask answers false; a training Barracks out of food is still busy, an idle one out
  of food waits.
- The scripts of the building-upgrade and hero-revival tests assert the rest: false for a busy hall, a tower already
  upgrading and a Hero already in the revive queue, true for a new Hero with `SetNewHeroes(false)`, who is trained.
- A whole game: `human.ai` on `Maps/(2)PlunderIsle.w3m` against an idle human player, fast-forwarded, with `players`
  and `units` at fixed ticks ([scripted play](../../diagnostic-tools.md#scripted-play); the `+exec` file is the one
  of [gathering](player-ai-gathering.md#tests-and-checks) with the map and a Human computer in slot 1). A trace
  build (`WC3_DEBUG_AI=1 WC3_TRACE_AI=1 BIN_DIR=build/trace/bin LIB_DIR=build/trace/lib`, a tree of its own) prints
  `WC3_DEBUG_AI produce request ...` and `produce result id=... made=N` for every call, a
  `production_shortfall ... stop=<reason>` line for each request that started less than asked, and
  `WC3_DEBUG_AI count id=... gold=... lumber=...` lines that give the computer's gold second by second.

## A Whole Game, Measured

`human.ai` (Normal) on `(2)PlunderIsle`, 1.29.2 data, The Frozen Throne, the other player idle; what the computer
owns at tick 3200 (320 s), six runs before the change and six after. Both columns predate the one-unit-at-a-time
rule above, which slows every column to 1.29.2's pace. Runs differ: the Hero is drawn at random and
`peon_assignment` sleeps `GetRandomInt(1,3)` seconds.

| At tick 3200 | Before | After |
|---|---|---|
| Blacksmith built | 2 of 6 runs | 6 of 6 |
| Footmen | 3, 3, 6, 6, 6, 6 | 6, 6, 6, 7, 7, 8 |
| Farms | 4, 4, 4, 4, 4, 5 | 4, 4, 5, 5, 5, 5 |
| Peasants | 15, 15, 16, 16, 16, 16 | 16 in every run |
| Runs with no gold income left | 2 of 6 | 0 of 6 |

The first passes show the difference directly. At 2.2 s the Farm cannot be placed while the Altar's footprint is
pending; before, the pass ended there and the Barracks and the next Peasant were asked for two seconds later, now
the same pass asks for the Barracks (also waiting) and queues the Peasant.

**A measurement ends when the idle player dies.** The computer destroys an idle opponent about 370 to 410 s in.
Blizzard.j then gives it its result with `RemovePlayer`, and a player with a result has its script stopped
(`G_BotRequestStop` in `games/warcraft-3/game/script/g_events.c`); the units keep doing what they were doing. Anything
sampled after that tick is no AI behavior: the computer's gold climbs by its miners' income for the rest of the run
and nothing is built. Putting both slots on one team in `lobby_slot` did not keep the idle player alive.

## A Builder Inside A Mine

Fixed (#583). A computer whose every building request ends in `stop=no_worker_or_build_site` while it has workers
and money is waiting on `G_BotBuildPending` (`games/warcraft-3/game/ai/g_bot.c`): building orders go out one at a time,
and one worker still holds a `build_project` it never carries out.

- **What happened.** `G_BotBuilder` took any living worker that builds the type, also one inside a gold mine: a Wisp
  boarded in its Entangled Mine (hidden cargo, `S_CargoTransportForUnit`) or a Peasant on its trip inside
  (`S_GoldMineWorkerIsInside`). `G_IssueBuildOrder` accepted the order, but the worker never left the mine, so its
  `build_project` stayed set for the rest of the game. On Lost Temple (east start, 1.29.2 data) the Night Elf's
  Ancient of War went to a Wisp in the mine 49 s in; from then on every Moon Well, Ancient and Tree of Life failed and
  the computer sat at 20 food of 20 with 10930 gold at minute 20. With a Moon Well built before that, it stalled at 30.
- **Fix.** `G_BotBuilder` skips a worker inside a mine or hidden, as `G_BotExpansionPeon` already did. With every
  worker in the mine the request waits a pass instead of leaving an order nobody carries out.
- **The second cause: a Wisp at its tree.** With that fixed the same Night Elf built until minute 3, then stopped
  again with nothing pending and ten Wisps free to build: every one was gathering lumber. A Wisp at work stands at
  its tree's centre (`ai_wisp_walktree` in `skills/s_harvest_lumber.c` sets its origin to the tree's), inside the
  tree's pathing, and a site was taken only on a walkable line from the builder, so every line failed on its first
  cell. A site is now one in the walkable region the worker's way begins in (`G_BotWorkerRegion` in `g_bot_site.c`):
  where the worker stands, or for one inside a footprint the nearest pathable point, the one its own move walks out
  to first (`move_egress_begin` in `s_move.c`). The region is looked up [once a search](server-tick.md#hotspots).
- **Test.** `python3 tools/oww.py test wc3-engine 'wc3_bot_elf_food.*'` (`games/warcraft-3/game/tests/t_bot_elf_food.c`):
  a Tree of Life at 30 food with four Wisps boarded in its Entangled Mine and a fifth outside; the Moon Well goes to
  the fifth, and with none outside nothing is left pending, so the next request takes the first Wisp that comes out.
  A third test sends the only Wisp to gather at a tree (its origin inside the baked tree footprint) and gives it the
  Moon Well. `wc3_bot.build_site_requires_direct_static_route` covers `G_BotWorkerRegion` on open ground and in a
  wall.
- **How to see it.** The trace build's `production_shortfall ... stop=no_worker_or_build_site` for every building
  while `players` shows money. A temporary `fprintf` in `G_BotBuildNearTown` that lists, every 20 s, each of the
  player's workers with its `orders->build_project`, `RF_HIDDEN`, `S_GoldMineWorkerIsInside`, its move's animation
  and `G_BotBuilder` tells the two apart: a worker whose `build_project` stays set and never moves (the first cause),
  or builders free (`stand lumber`) and nothing pending (the second). With both fixed the Lost Temple Night Elf was at
  50 of 60 food at minute 12 (it had been at 20 or 30 for the whole game).

## Farms That Wall In The Miners

A computer whose gold stops for good a few minutes in (gold stuck at 7 or 8, 15 Peasants, lumber still rising) is
not this native. Seen in 6 of 15 runs before the change and in none of 10 after it, which is a matter of where the
Farms happen to land, not a cure. Fixed in the route finder: the Farms do not seal the hall, the miners were sent to
the one side of it they could not reach.

- **What happens.** On PlunderIsle's south-west start the hall stands at (-3520, -5632) and its mine at
  (-4160, -6080). The old search took the first site around the hall with a clear straight line from
  the worker. The [current search](ai-build-site.md) starts between the hall and mine. In the stalled runs the four Farms came to
  (-3776, -5888), (-3648, -5888) or (-3648, -5952), (-3456, -6016) and (-3328, -5888): a row along the hall's south
  side that closes when the fourth one starts (gold income ends within a second of its `building_started`, 223 s
  in). After that every gold miner and most lumber carriers walk in place just south of the row, around
  (-3570, -6010) and (-3330, -6010), with the hall as goal and their load on them (`walk`, `CAbilityGoldMine` or
  `CAbilityHarvest`, `goalentity` the hall), and never arrive.
- **Why (measured).** The pathmap of a stalled game, read cell by cell at 300 s: the Farms at (-3776, -5888) and
  (-3648, -5888) and the one at (-3328, -5888) stand flush against the hall's no-walk centre, and with the one at
  (-3456, -6016) they leave a pocket under the hall's south face whose only way in is a lane two 32-unit cells wide.
  A 16-unit Peasant then routed only through cells with a free 3x3 block around them, so the lane was closed to it
  (since #403 it stands on 2x2 cells, as in 1.29.2, and fits: [footprint classes](pathing-footprint.md)). The
  hall's east and north faces stay open and a Peasant south of the row can reach them. Return Resources took the
  nearest cell of the ring round the hall, which lay in the pocket, got a partial route that ends in the lane, and
  walked in place there. So the row does not wall the hall in: the endpoint choice ignored what the worker can reach.
- **Fix.** The footprint approach searches in `server/sv_routing.c` rank ring cells outside the worker's walkable
  region below every reachable one ([pathfinding](pathfinding.md#a-return-endpoint-the-worker-can-reach)).
  `games/warcraft-3/game/tests/t_return_walled_hall.c` rebuilds that pathmap; both stall positions now deliver.
  Eight whole games of `dev` before PR 256 with the fix: four built exactly this row
  ((-3776, -5888), (-3648, -5952), (-3456, -6016), (-3328, -5888)) and gold went on rising and falling in all eight
  up to tick 3400 (in those four, 98 to 108 gold, 33 food, at the last sample; the same run without the fix sat at
  `gold=7` from tick 2400 with nine Peasants walking in place). The miners now go round the Altar to the hall's
  north face or round the fourth Farm to its east face, a longer walk than before the row closed.
- **Placement, evidence and reading.** Nothing in `Scripts\common.ai`, `Units\MiscData.txt` or `MiscGame.txt`
  says where a computer may build; `G_BotBuildNearTown` is the engine's own. The building pathing textures are
  evidence: `PathTextures\16x16Simple.tga` (Town Hall) is a 12x12 no-walk centre with a 2-pixel border that is
  unbuildable but walkable, `4x4SimpleSolid.tga` (Farm) has no border, `16x16Goldmine.tga` has a 4-pixel one. The
  engine stamps no-walk and no-fly from these, never unbuildable, so a Farm can stand flush against a hall. Reading,
  not checked in 1.29.2: retail refuses a building on another's unbuildable pixels, which would always leave a hall a
  64-unit ring to walk round and would have prevented this row. That is a placement change for every player and is
  not part of this fix.
- **How to see it.** The run above with samples from tick 2000; a stalled run shows `PLAYER 1 gold=8` at every
  sample, and `units hhou` gives the Farm positions.
