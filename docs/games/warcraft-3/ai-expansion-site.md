# Where a computer's expansion hall goes

Where 1.29.2 lets a Town Hall stand by a Gold Mine, and where its AI puts the hall of an expansion
(`StartExpansion`'s `SetExpansion(peon, hall)`), measured on Plunder Isle (#1605). The code is
`G_BotExpansionSites` in `games/warcraft-3/game/ai/g_bot_expansion_site.c`, used by `G_BotSetExpansion` in
`g_bot_expansion.c`, and `WC3_GOLD_MINE_MIN_DISTANCE` in `games/warcraft-3/common/ui_constants.h`. The tests are in
`games/warcraft-3/game/tests/t_bot_expansion_site.c`. The rest of expansion (which mine, which worker, the build
loop) is in [Computer Player Expansion](player-ai-expansion.md).

## The rule

1. **Too close to the gold mine.** A building that takes gold back (`Argl`, `Argd`, `Artn`) may not stand closer than
   768 to a Gold Mine's centre, centre to centre, Euclidean. Exactly 768 is allowed. The server's placement
   (`G_BuildTooCloseToGoldMine`, `g_building.c`) and the client's build cursor (`CL_GameBuildCursorBlocked`,
   `games/warcraft-3/common/world_w3.c`) read the one constant. It was 512, a guess.
2. **Sites.** Points of the 64-unit build grid round the mine (the hall's own grid, `G_SnapBuildingPoint`), out to 18
   steps (1152) each way. A hall that takes gold starts 768 out. One that takes none (Necropolis, Tree of Life)
   starts one step out, beside the mine, so a Tree of Life can entangle it.
3. **Order.** Nearest the mine first. Of two sites as near, the lower x, then the lower y.
4. **Taken.** The first site in the worker's walkable region that faces the mine (`bexp_faces_mine`) and that the
   build order accepts.

Before, `G_BotSetExpansion` scanned square rings of 32-unit cells from 544 out, x then y, and took the first site. On
Plunder Isle that was (-544,-544) off the mine where 1.29.2 took (-576,-512), and (384,544) where 1.29.2 took
(512,576).

## Measurements

The scenes run the stock `human.ai` with one line added after its opening, `call SetBuildExpa( 2, TOWN_HALL )`, so
the computer expands at once. Every creep is removed, so no mine is guarded. The computer has 50000 gold and lumber.
Each start location of Plunder Isle (`(3776,4928)` and `(-3520,-5632)`) was played on both engines.

| Mine | 1.29.2's hall, off the mine | OWW before | OWW after |
|---|---|---|---|
| (1920,2752) | (-576,-512) | (-576,-576) | (-576,-512) |
| (-1856,-2944) | (512,576) | (384,512) | (512,576) |

The placement rule comes from trigger build orders of a Town Hall (`IssueBuildOrderById` answers whether the
placement was accepted). The orders went to every 32-unit point out to 640 round both mines, and every 64-unit point
out to 896.

- Taken: (576,512) and (512,576), at 770.7. Also 768 straight off a mine made by trigger on each start location,
  wherever 832 on the same axis was open (5 of 5).
- Refused: (704,256) at 749.1, (640,384) at 746.4 and (512,512) at 724.1.
- A Manhattan rule (taken at 1088, as (576,512) is) does not fit: (-704,-384) was taken. Neither does a circle
  against the hall's footprint: (-704,-256) was refused where (-576,-512) was taken.

In both scenes trees blocked every site 768 straight off the mine, and the (768,64)-like ones, which are also 770.7
away. Of the eight (576,512)-like sites left, 1.29.2 took the lower x: (-576,-512) over (-512,-576), and (512,576)
over (576,512).

### What else the runs showed

- **Snap of an odd point.** 1.29.2 put a Town Hall ordered at (1376,2208) at (1344,2176), as OWW does. In the
  32-unit grids, every odd coordinate gave the answer of its neighbour toward zero. So an order at (-1472,-2400)
  goes to (-1472,-2368) in 1.29.2, and in OWW since #1645 ([build orders](create-structure-snap.md#build-orders));
  OWW floored it to (-1472,-2432) before. The AI's sites are on the grid, so this does not move them.
- **Terrain edges.** 1.29.2 refused one more 64-unit step at some terrain edges than OWW does. Examples are the
  column 192 west of mine (1920,2752) at 768 to 896 south of it, and the row 128 south of it (#1646).

### Not measured

- the lower-y tie (no measured pair shared an x);
- other races' halls (a Tree of Life by its mine);
- a mine off the 64-unit grid;
- why 1.29.2's terrain edges are stricter.

## Running the scenes

The probe kit is local (`build/probe/run.py`, see [measuring retail](../../retail-measurement.md#a-probe-map)):

- `buildaixa` and `buildaixb` are the expansion scenes on each start location.
- `expgrid` and `expgrid2` are the trigger-order grids round both mines; `expgrid3` is the axis test.

A native run of the same map writes its Preload log to `CustomMapData/<scene>.txt` under its `XDG_DATA_HOME`. A
build with `WC3_TRACE_AI=1` traces `expansion_ordered` with the site.
