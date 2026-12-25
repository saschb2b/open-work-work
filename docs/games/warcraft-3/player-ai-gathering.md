# Computer Player Gathering

How `HarvestGold`, `HarvestWood`, `TownHasMine`, `TownWithMine`, `GetMinesOwned` and `GetGoldOwned` work for all
four races. The natives and the town model are in [player AI](player-ai.md); the gathering abilities themselves in
[race mechanics](race-mechanics.md).

## Contract

The racial scripts of 1.29.2 are the only thing that starts a computer's economy: `Blizzard.j`'s
`MeleeStartingUnits*` create the hall, the workers and the Haunted or Entangled mine
(`BlightGoldMineForPlayerBJ`, `IssueTargetOrder(tree, "entangleinstant", mine)`) and give no worker an order.

| Script | Gold | Lumber |
|---|---|---|
| `human.ai`, `orc.ai` | `HarvestGold(town, n)` | `HarvestWood(0, n)` |
| `undead.ai` | `HarvestGold(townid, 5)` behind `TownHasMine(townid)`, towns 0 to 3 | `HarvestWood(0, WG)`, `WG` the Ghouls not in the attack wave (`SetAssaultGroup(AG, AG, GHOUL)`) |
| `elf.ai` | `T = TownWithMine()`, `HarvestGold(T, 4)`, `HarvestGold(T, 1)`, `HarvestGold(T+1, 5)` | `HarvestWood(0, 1)`, `(0, 2)`, `(0, 20)` |

The units, from `Units\UnitAbilities.slk`:

| Unit | Abilities | Gathers |
|---|---|---|
| Peasant `hpea`, Peon `opeo` | `Ahar` | gold from a free Gold Mine and lumber, carried to a drop-off |
| Acolyte `uaco` | `Aaha` | gold at a Haunted Gold Mine it owns; nothing is carried |
| Ghoul `ugho` | `Ahrl` | lumber, carried to a drop-off |
| Wisp `ewsp` | `Awha` | gold by boarding an Entangled Gold Mine, lumber by attaching to a tree |
| Necropolis `unpl`, Tree of Life `etol` | `Arlm` | take lumber only: they are towns but no gold drop-off |
| Haunted Gold Mine `ugol` | `Abgm` | an overlay on the neutral `ngol`, which keeps the gold |
| Entangled Gold Mine `egol` | `Aegm`, `Aenc` | the same, with a cargo hold for five Wisps |

## Towns And Mines

- **A mine belongs to the nearest building of the player that takes returned gold or is a town**
  (`G_BotMineOwner`, `g_bot.c`). A town is the site of a completed TownHall-classified unit and keeps its mine
  when that hall is lost ([Towns Outlive Their Halls](player-ai.md#towns-outlive-their-halls)). Only gold
  drop-offs owned mines before, so a Necropolis or a Tree of Life had none.
- **A town only has a mine it can work** (`G_BotTownReaches`, `g_bot_expansion.c`,
  [#3395](https://github.com/saschb2b/open-work-work/issues/3395)): one less than 2560 from its hall on foot, looked for
  150 squares of the path grid far. Ours gave every mine of the map to its nearest town. On Twisted Meadows a computer
  whose own mine was empty sent its Peasants at one 2978 away that nobody can walk to. `GetGoldOwned` stayed over the 2000
  under which `human.ai` founds an expansion, so it had no gold for the rest of the game.
  1.29.2 looks once, when the hall is finished or the AI starts, and takes the mine with the shortest way (0xac7450). With
  a younger mine less than 2240 from that one it has [both](player-ai-expansion.md#which-mine-it-takes). Once they are
  empty it has none. Ours asks for the nearest mine left. That differs for a town with yet another one in reach: 95 of the
  946 starts of the installed melee maps have a second mine within 2560. A mine within 1200 counts without a way, as the
  towers built round a hall later may close it.
- **What counts as a mine is `S_GoldMineGoldFor(player, unit) > 0`** (`s_goldmine.c`): a free Gold Mine with gold
  left, or a Haunted or Entangled mine the player owns whose Gold Mine has gold left. It answers 0 for another
  player's overlay and for the Gold Mine hidden under any overlay. `S_GoldMineCanHarvest`, which the natives used
  before, is the test for a Peasant's order: it leaves every overlay out and passes the hidden Gold Mine, which still
  holds the gold.
- **A town's mine (`G_BotTownMine`) is its own overlay mine before any free Gold Mine**, then the nearest. Acolytes
  and Wisps can gather at no other.
- **A free Gold Mine at a Necropolis or a Tree of Life counts**, as it does at a Town Hall. `undead.ai` needs it:
  `undead_mine(townid)` asks for the Haunted Mine with `SecondaryTown(townid, 1, UNDEAD_MINE)` only behind
  `TownHasMine(townid)`. `elf.ai` never asks for `egol`; a rooted Tree of Life entangles by itself
  (`S_AutoEntangleNearby`).
- **`GetGoldOwned` sums `S_GoldMineGoldFor`** of each town's mine: an overlay's own `resources` is 0.
- **What a question costs.** Every town native ends in `G_BotHarvestTarget`, which `common.ai` reaches several
  times a pass (`TownHasMine`, `GetMinesOwned` and `GetGoldOwned` once per town, `HarvestGold`). It brings the towns
  up to date once (`G_BotTowns`), lists the player's finished gold drop-offs once and takes the mines from
  `S_GoldMinesFor`, which lists the overlays once and answers as `S_GoldMineGoldFor` does of each edict, in edict
  order. Before [#1267](https://github.com/saschb2b/open-work-work/issues/1267) the towns and drop-offs were
  refreshed for every mine and every Gold Mine scanned every edict for an overlay: on Divide and Conquer (about
  8,000 edicts, two dozen mines) one `orc.ai` pass took 45–130 ms, nine tenths of it here, once a game second
  ([server tick](server-tick.md)). Keep each scan of every edict outside the per-mine loop, and put the owner or
  player test first in a predicate that runs over every edict: an ability-list read (`G_ActorHasSkill`,
  `S_GoldMineIsOverlay`) per edict is what made the scans slow.
- **These scans walk the units alone.** Most edicts of a map are its trees. `ai/g_bot_units.c` keeps a list of
  the units in edict order and makes it again once an edict has been given out since
  ([#3394](https://github.com/saschb2b/open-work-work/issues/3394)). `FILTER_BOT_UNITS` (`ai/bot_units.h`) walks it
  as `FILTER_EDICTS` walks the edicts, with the same answers. A unit freed since then is still in the list, so the
  condition has to ask `inuse` here too. A walk whose body makes an edict and has the list made again goes on behind the unit
  it stands at (`G_BotUnitNext`). It went on at the old place in the new list before, which could pass over a unit. The towns, `GetUnitCount` and its like, `GetTownUnitCount` and the harvest
  passes read it. Trees are no units: the woodcutters' search for one still walks every edict.

## Workers

`G_BotHarvest` picks the [newest](#which-worker-a-pass-sends) free units for which `S_HarvestGathers(unit, resource)`
holds (`s_harvest_lumber.c`), by ability class (`code` of the unit's ability, so a map's own `A0xx` on `Aaha` counts).
A unit is not free while the script has it in hand: released with `RemoveGuardPosition`, hidden, or on an order the
script gave it ([units a script takes](player-ai-released-units.md)).

| Resource | Ability class |
|---|---|
| gold | `Ahar` with a gold capacity, `Aaha`, `Awha` |
| lumber | `Ahar` or `Ahrl` with a lumber capacity, `Awha` with valid data |

`S_HarvestGather(worker, target)` then starts the same move the player's Gather order starts: `wisp_harvest_start`
or `harvest_start` at a tree, `S_AcolyteHarvestOrder` or `S_CargoOrderBoard` at an overlay mine,
`harvest_gold_order` at a free Gold Mine. It answers false when no ability of the worker takes the target (an
Acolyte at a Gold Mine nobody has haunted); the worker stays reserved for that pass and idle.

1.29.2 counts only the workers its own passes sent (#1170). `bot->gatherers` remembers them across
`ClearHarvestAI`, by edict and spawn time. Bot shutdown clears the list and `RecycleGuardPosition` drops the
worker. A load restores the list only for a running AI. A worker the map or a recycle ordered to the mine is
assigned again at the next pass. Plunder Isle, custom
script `ClearHarvestAI` + `HarvestWood(0, 20)` every second: the starting Peasants, harvesting gold from their
creation orders, all went to trees at the first pass, and a recycled woodcutter took the two mine orders, then
851974 and `smart` on a tree at the next pass. With `HarvestGold(0, 20)` the recycled worker got a third 851974 and
`harvest`. A Peasant without cargo is ordered through `G_BotGatherer`: 851974, then `smart` on the tree or
`harvest` on the mine, which map triggers see. A Ghoul and a Wisp sent to a tree get the same 851974 and `smart`
(`ai-harvest-released.j`), also with lumber in its hands: three Ghouls with ten each went back to the trees, filled up there
and brought home twenty (`ai-wood-threat.j`, scene 2). One that `AddAssault`
[has sent home with its lumber](player-ai-captain-walk.md#what-its-natives-change) goes on with that first, and 1.29.2 then
gives it the 851974 and `smart`, where ours gives `harvest` on its last tree. A worker of a Haunted or Entangled Mine and
one that carries gold keep the silent start above; their published orders were not measured. Native passes run at whole seconds + 0.2 s, retail's at whole
seconds. `t_ai_recycled_wood.c` covers both resources, a map-ordered worker, shutdown, slot reuse and a load.

A member counts as already at work (`G_BotHarvesting`), and is reserved without a new order, when its move belongs to
`CAbilityGoldMine` or `CAbilityAcolyteHarvest` (gold), `CAbilityHarvest` or `CAbilityWispHarvest` (lumber), or when
it is a Wisp inside an overlay mine (`S_CargoTransportForUnit`, looked up only for hidden units) or walking to board
one (`CAbilityBattlestations` with the mine as `orders->resource_goal`). Giving such a Wisp a new order every pass
would pull it out of the mine every one to three seconds.

A unit in a captain's group never counts as a harvester, but a pass that needs more takes it from there
([what its natives change](player-ai-captain-walk.md#what-its-natives-change)), and the Ghouls of an attacked town
[leave their trees](player-ai-home-army.md#ghouls).

## The Woodcutting List

A town's woodcutters do not all go to its nearest tree (#1226). 1.29.2 lists up to eight trees at the town's first
wood pass and sends each woodcutter it orders to the next slot, in turn across passes, wrapping after the last.
Native: `botTown_t.trees`, filled by `G_BotPrepareTrees` and handed out by `G_BotNextTree` in `G_BotHarvest`, for a
worker carrying no gold. `G_BotTownTree`, a new Wisp's job, still names the nearest tree.

**Search distance (#1296).** `ai/g_bot_tree.c` limits the list to a circle of 1200 world units around the
town origin. On the 64 grid the nearest distances on either side are 1195.62 and 1202.45.
Inside the circle the town ranks short trips back to the hall.

To repeat, use the [flat map](ai-build-site.md#measurements) with a hall at (0,0), a mine at (-1536,-1536)
and ten Peasants west of the hall. Place `LTlt` trees before starting the computer, call `ClearHarvestAI()`
and `HarvestWood(0,20)` every second, and log `GetOrderTargetDestructable()` positions on issued target
orders for two seconds. All orders came at time zero. The first layout in `t_ai_tree_range.c` alternated
(0,1152) and (320,1152) five times, skipping (512,1088) and five farther trees. Another layout alternated
(1152,320) and (-1152,-320), skipping (-1088,512), (1024,-640), (0,1216), (896,896), (-1152,1152) and
(-1280,0). With trees only at x = 2048, 2304, 2560 and 2816 on the east axis there were no orders.

So a town whose circle is bare gets no lumber any more. [Hard and Master](master-computer.md), our own computers, fill the
slots that stay free with the next trees within 2000 (`BOT_TREE_FAR`, #3397). On Twisted Meadows an Undead's circle had
25 trees at minute 10 of a game and none from minute 19 on, with 152 more up to 600 behind it. Its 16 Ghouls stood idle to
the end, and without the lumber for a new Haunted Gold Mine it had no gold either.

The probes ran on Plunder Isle with the custom script `ClearHarvestAI` + `HarvestWood(0, 20)` every second. Every
tree within 1500 of the hall was removed and eight were placed by script at known distances. Each run had the five
starting Peasants, then new ones. The probe names are those of #1226's measurement comments:

| Probe | Setup | What it showed |
|---|---|---|
| `treectl` | 8 trees on open ground | This list agrees with straight-line distance. The first five workers took slots 1–5, the next eight 6, 7, 8, 1, ..., 5 and six more 6, 7, 8, 1, 2, 3 |
| `treectl2` | A closed wall around the nearest tree and 4 nearer trees added in scene 2 | The walled tree stayed first, its worker walking around. The 4 new trees were never handed out |
| `treectl12` | 12 trees | The turn wraps after 8: the list holds 8 |
| `treectlkill` | Slots 2 and 6 (the next) killed, no other tree | The dead slots are passed over: T8, T7, T2, T3, T6, T5, T8, T7 |
| `treectlrefill` | Same kill as two nearer trees stand up | Both replacements join the list, the turn going on at slot 6 |
| `treeorder` | Plunder Isle's own forest | Same turn pattern; the list is the order below, not the 8 nearest |

**Enumeration and ties (#1296).** On the flat map above, record `EnumDestructablesInRect` over
the square from (-1200,-1200) to (1200,1200) before starting the AI. Visit 256-unit rows south to north,
then columns west to east, then newest creation first within a cell. Use floor on world coordinates.
For placed trees, `CM_ReadDoodads` prepends each record, so the last placement in the file has the
lowest spawn serial. Scripted trees have higher serials in creation order and come before the placements.
The positions (320,448) and (448,320) switched order when creation was reversed. Across the row
boundary (512,384) preceded (384,512) in either creation order. The original `treectl` pair T6 and
T5 now works at the measured coordinates. Tests are in `t_ai_tree_ties.c` and `t_ai_tree_list.c`.

`G_BotPrepareTrees` fills eight slots in that order. A closer ninth candidate replaces the first farthest
in place. An equal score leaves the old occupant there. Finally swap the nearest remaining entry
into each slot in turn. This can change the relative order of equal scores even with only eight
candidates. `t_ai_tree_selection.c` distinguishes those swaps from stable insertion.

**Route scores.** Use the [town route grid](ai-build-site.md#the-rule) in `ai/g_bot_route.c` from
the tree to the hall with a budget of 32 queue entries. Leave both endpoint rectangles clear,
including the far edges. For a 4×4 tree texture that clears three cells on each axis of the 64 grid,
including a shared edge with a neighbour. Sum the length of each link truncated to whole half-cells.
The map-aligned squares make translating the whole town by 64 or 128 change which trips tie.

`G_BotPrepareTrees` runs once per wood pass before choosing workers. In a pass inside the map script's own
start the route grid acquires tree obstacles as each tested footprint is restored. Restore all occupied cells
inside its rectangle, including those covered by a neighbour. Later searches start with every living footprint
present, even for trees created immediately before the pass. A pass at zero with no Peasants still
selects the startup list. Ten Peasants created at 0.5 seconds got that list on the one-second pass.

A stock script gathers first after its `Sleep(0.1)`, so it always has the whole wood in the grid (#3431). At the top
start of Lost Temple `elf.ai` gave its Wisps, from the hall, (-704,256) (-576,512) (384,640) (-768,128) (-640,384)
(-832,0) (512,640) (-704,512) (`ai-wisp-trees.j`). Here the first frame counted as the start too, and the last two
places went to trees behind the first row, which no Wisp gets to.

Number the twelve trees in `treectlring` below from 1 in creation
order. Starting the computer immediately gave 9, 10, 5, 8, 3, 2, 6, 7. Delaying only `StartMeleeAI`
by three seconds gave 9, 10, 5, 11, 3, 2, 6, 12. Replacing the trees and workers after the first pass
also gave that second list once the cursor was accounted for. Both lists had the same enumeration.

**Independent checks.** With Plunder Isle's own forest and the hall at (3776,4928) the first eight
targets relative to the hall were (-704,448), (-640,576), (-576,704), (512,-832), (-832,448),
(-768,576), (704,-704), (640,-832). The last tree is farther than the omitted (768,-576).
Both starts, including (-3520,-5632), agreed with 1.29.2 through orders nine and ten. On the
flat map replace all trees and eight workers between passes. Compare by pass, keeping each layout
in place for a whole number of native frames. All 316 layouts agreed, including overlapping stands,
arcs on all four sides, cutoff ties and two sets of random positions on the 64 grid.

**Refill (#2725).** Every pass first fills the slots that hold no living tree. Measured on the flat map, the hall at
(0,0): a random stand with eight new Peasants, then some trees gone, others new and eight more Peasants a second
later. 1.29.2's rule:

- The list always has eight slots. One that never held a tree has the trip 0, so it sorts first. A stand of four
  therefore takes slots five to eight, and new trees join it although none is gone.
- A listed tree keeps the trip measured when it joined. Trees outside the list, left out earlier or new, come in
  enumeration order. Each takes the first slot without a living tree. With none left it displaces the first farthest.
- Then the whole list is sorted again, a slot left over by the trip of the tree it held. The turn goes on at the same
  slot number. When nothing joined, nothing moves.

| Stands | Trees first, gone, new | Both passes agree |
|---|---|---|
| 60 | 8, 1 to 4, 0 to 3 | all 54 with a newcomer, 4 of 6 without (6 of 60 with the fresh ranking) |
| 60 | 18, 3 to 12, 0 to 3 | all |
| 60 | 5, 3 to 5, 0 to 3 | all 54 with a newcomer, none of 6 without |
| 60 | 4, 0 to 3, 1 to 3 | all |

Every stand starts where the turn of the one before ended, so a pass that counts differently shifts all later rows.
The rows that differed are stands where nothing can join, see below. `tree-refill.j` in `tools/parity/probes/` repeats
twelve stands on Plunder Isle.

The original Plunder Isle refill (`treectlrefill`) resumes at slot six and gives T5, T8, T7, N1, T2, N2, T6, T3. With
the hall at (0,0) 1.29.2 gives T6, T8, T7, N1, T2, N2, T3, T5. The town's save record keeps each slot's tree, spawn
time and trip, and the turn.

**Nothing can join (#2998).** In 66 stands with gone trees and no other within range, 1.29.2 still sent workers to some
of the gone ones. In slot order it skips the first gone tree and each one with a living tree behind it. Gone trees at
the end of the list keep their turn: of 8 2 6 1 7 4 (3) (5) with 3 and 5 gone, 5 got a worker. The program says why.
The walk through the slots (0xabf7f0) empties those of gone trees as it passes and stops at the tree it looks for, or
at the first empty slot when it looks for one. So a pass empties the first gone tree's slot and, with a living tree to
look up, every one in front of that. The turn (0xabee30) then takes each slot that still names a tree, felled or not.
`G_BotTreeSlot` does the same. Until then ours skipped all gone trees. It takes two gone within one second to see it.

Three more runs (`treectlring`, `treectlring8a`, `treectlring8b` in `build/probe/run.py`) placed trees exactly 640
from the hall, where a min-heap built by insertion never swaps:

| Probe | Trees, in creation order | Retail's list |
|---|---|---|
| `treectlring8a` | (0,640) (512,-384) (-640,0) (384,512) (0,-640) (-512,384) (640,0) (-384,-512) | (384,512) (-384,-512) (512,-384) (-640,0) (640,0) (-512,384) (0,640) (0,-640) |
| `treectlring8b` | the same 8, made in another order | the same list |
| `treectlring` | 12 at 640: (384,512) (-640,0) (512,-384) (0,640) (-384,-512) (640,0) (-512,384) (384,-512) (0,-640) (-512,-384) (512,384) (-384,512) | (384,512) (-512,-384) (-384,-512) (384,-512) (512,-384) (-640,0) (640,0) (-512,384) |

On the flat map the same eight offsets as 8a gave (0,-640) first and (384,512) last, with the same
six middle slots. Reproducing the Plunder Isle ring needs both the town's position within a 512-unit
square and its mine at (512,576) relative to the hall. See `t_ai_tree_routes.c`.

Five more runs (2026-12-14, `treectlxq1` to `treectlxq4` and `treectlxmix`; `run.py` takes the trees from `TREES`)
asked `CreateDestructable` for 8 trees exactly 650 from the hall each: one quadrant's 8 lattice points per run, then a
mix. 1.29.2 moved every tree down onto the 64 grid of the map, so `GetDestructableX/Y` of (160,630) was (128,576), 64
below and left; trees made exactly on that grid, as in every earlier probe, stay where they were asked for. The
distances below are from the hall to the moved trees:

| Probe | Retail's list (moved positions) | Their distances |
|---|---|---|
| `treectlxq1` | (576,128) (512,320) (576,192) (192,576) (128,576) (320,512) (384,512) (512,384) | 590 604 607 607 590 604 640 640 |
| `treectlxq2` | (-192,576) (-640,192) (-384,512) (-256,576) (-640,128) (-576,320) (-576,384) (-448,512) | 607 668 640 630 653 659 692 680 |
| `treectlxq3` | (-192,-640) (-256,-640) (-384,-576) (-640,-192) (-640,-256) (-576,-384) (-576,-448) (-448,-576) | 668 689 692 668 689 692 730 730 |
| `treectlxq4` | (576,-192) (576,-256) (512,-384) (512,-448) (192,-640) (128,-640) (320,-576) (384,-576) | 607 630 640 680 668 653 659 692 |
| `treectlxmix` | (576,-192) (128,576) (-192,-640) (-640,128) (640,0) (0,640) (-704,0) (0,-704) | 607 590 668 653 640 640 704 704 |

Only `treectlxq4` is a valid min-heap of straight-line distances. In the other four a slot is
nearer than its parent (`treectlxq1`'s fifth, 590 under 604). Use the actual positions read back
from JASS when checking the trip from each tree.

### Which worker a pass sends

A pass sends its idle workers **newest first**, whatever their distance from the hall: `G_BotHarvest` takes the free
worker with the largest `serial` (the creation counter `G_InitEdict` draws from `level.edict_serial`). It took the one
nearest the town until #1295. Measured on 1.29.2 with the custom-script kit (`build/probe/run.py`):

| Probe | Script every second | Workers | Sent |
|---|---|---|---|
| `treeorder` | `HarvestWood(0, 20)` | 8 and 6 Peasants made 0.1 s apart | all, newest first |
| `goldorder` | `HarvestGold(0, 7)` | the 5 starting Peasants at work, A..F made 0.02 s apart in a line west of the hall | F, then E, both when F stood farthest (s1) and when it stood nearest (s2) |
| `woodorder` | `HarvestGold(0, 5)`, `HarvestWood(0, 2)` | the same | F, then E, to trees, in both scenes |

Tests: `t_bot_newest_worker.c`. A computer's build order goes to its newest free worker as well
([where a computer builds](ai-build-site.md)).

## Not Done

- Expansion for all four races, a town founded by a Haunted Mine and the Night Elf expansion's entangle are in
  [expansion](player-ai-expansion.md).
- **`StopGathering` does not stop Acolytes or Wisps inside a mine**; it names the three Harvest moves.

## Tests And Checks

- `python3 tools/oww.py test wc3-engine 'wc3_ai_tree*'` covers the radius, ties, map placement order,
  startup and delayed passes, the cursor, dead slots and refills (`t_ai_tree_refill.c`, rows of 1.29.2).

- `python3 tools/oww.py test wc3-engine 'wc3_bot_harvest_races.*'` (`t_bot_harvest_races.c`): a Necropolis with a
  Haunted Mine, three Acolytes and Ghouls, a Tree of Life with an Entangled Mine and five Wisps, the natives through
  the script VM (`test_harvest_races.ai`), and a Town Hall with Peasants as before.
- `python3 tools/oww.py test wc3-engine 'wc3_bot_mine_owner.*'` (`t_bot_mine_owner.c`): a nearer gold drop-off of
  no town takes a mine, one drop-off list judged against each mine's own town, a mine out of a town's reach or behind
  its trees that is no town's, and `S_GoldMinesFor` against `S_GoldMineGoldFor` of every edict, a stale overlay parent
  included.
- `python3 tools/oww.py test wc3-engine 'wc3_home_army_wood.*'` (`t_home_army_wood.c`): Ghouls that leave their trees for
  an attacker, bring their lumber home before a wave, and fill up when a pass finds them with some.
- A real start with your own data: a Night Elf and an Undead computer on Lost Temple, fast-forwarded to 170 s of
  game time, then `players` for their gold and lumber ([scripted play](../../diagnostic-tools.md#scripted-play)).
  The slots come from an `+exec` file that starts with `lobby_start_local`, which needs no UDP port. With
  `+lobby_start` on the command line while another instance held port 27910, every slot stayed a human player and
  no script ran.

```sh
mkdir -p build/play && cd build/play
cat > start.cfg <<'CFG'
lobby_start_local "Maps/(4)LostTemple.w3m"
lobby_config 2 4 LostTemple
lobby_slot 0 1 0 1 1 0 0 1 100 Player
lobby_slot 1 1 1 2 4 0 1 1 100 NightElf
lobby_slot 2 1 2 2 3 0 2 1 100 Undead
lobby_slot 3 1 3 0 1 1 3 1 100 Open
map "Maps/(4)LostTemple.w3m"
CFG
printf 'wait 1600\nplayers\nunits uaco\nunits ewsp\nunits egol\n' > cmd
XDG_DATA_HOME="$PWD/home" ../bin/openwarcraft3 -data "$(cat ../../.wc3data)" -tft -com_fast_forward \
  +set vid_hidden 1 +set sv_cheats 1 +set com_cmdfile "$PWD/cmd" +exec "$PWD/start.cfg" +com_frame_limit 1700
```

  Measured on 1.29.2 data in a run at normal speed, 170 s in: the Night Elf (player 1, west start) has 925 gold and
  15 of 20 food with Wisps in its mine, the Undead (player 2, north start) 150 gold and 20 of 30 food with five
  Acolytes on the ring, a Crypt and Ghouls at the trees. Before, the Night Elf stood at 140 gold and 8 of 10 food
  and the Undead at 0 gold and 7 of 20 food, for good.
- To look at a computer's base, give yourself a unit beside it (`give unit hfoo <x> <y>`, then `camera move <x> <y>`
  and `screenshot`): an ally's base is black fog otherwise, also with the computers on your team.

## Night Elf Start Without An Entangled Mine

Fixed. At Lost Temple's north start (start -576, 6272; mine -1024, 6912) `MeleeStartingUnitsNightElf` asks for the
Tree of Life at (-651, 6464): 650 units from the mine toward the start, clamped to 3.5 cells around the mine.
`CreateUnitAtLoc` moved it to (-400, 6224), 929 units from the mine and out of `Aent`'s range, so `entangleinstant`
failed, the town's mine stayed the free `ngol` and a Night Elf computer there got lumber only. The tree's row authors
`foot` (its uprooted walk), and CreateUnit gave it the walking units' free-spot search; a rooted Ancient now keeps
the scripted point like every other structure ([unit spawn](unit-spawn-lifecycle.md)). The other three starts of
the map entangled before too, though their trees also stood up to 300 units off the script's point.
