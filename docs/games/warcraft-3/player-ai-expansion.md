# Computer Player Expansion

How a computer player of any race takes a second gold mine: the expansion natives of `common.ai`, which mine they name,
the towns a mine founds and the Night Elf entangle. The town model is in
[player AI](player-ai.md#towns-outlive-their-halls), the gathering natives in [gathering](player-ai-gathering.md).

## Contract

1.29.2's scripts expand through one path, `common.ai`'s `StartExpansion(qty, hall)`, reached from
`BasicExpansion(build_it, unitid)` (`SetBuildExpa(TownCount(unitid)+1, unitid)`) by `OneBuildLoop`:

```
if TownCount(hall) >= qty then return true
set town = GetNextExpansion()          // -1: no site
if GetUnitGoldCost(hall) > total_gold then return false
if GetExpansionFoe() != null then return true
set peon = GetExpansionPeon()
if peon != null then return SetExpansion(peon, hall)
```

| Script | Expansion call | What follows at the new town |
|---|---|---|
| `human.ai`, `orc.ai` | `BasicExpansion(.., TOWN_HALL / GREAT_HALL)` | `GuardSecondary(1, ..)` towers |
| `undead.ai` | `BasicExpansion(c_mines < 2, UNDEAD_MINE)`: the Haunted Gold Mine `ugol` first | `undead_mine(1)` (`SecondaryTown(1, 1, UNDEAD_MINE)` behind `TownHasMine(1)`), `MeleeTownHall(1, NECROPOLIS_1)` (`TownHasMine(1) and not TownHasHall(1)`), `harvest_gold(1)` = `HarvestGold(1, 5)` behind `TownHasMine(1)` |
| `elf.ai` | `BasicExpansion(c_mines < 2, TREE_LIFE)` | `HarvestGold(T+1, 5)`; no script asks for the Entangled Gold Mine `egol` |

`c_mines` is `GetMinesOwned()`, `c_gold_owned` `GetGoldOwned()`. Read them with
`build/bin/mpqtool -data "<data>" cat 'Scripts\common.ai'` (and `undead.ai`, `elf.ai`). In 1.29.2's
`Units\UnitData.slk` only `ugol` is `isBuildOn` and only `ngol` `canBuildOn`; `egol` is the `UnitID` of the Tree of
Life's Entangle Gold Mine (`Aent`).

## Which Mine It Takes

Read in the code of 1.29.2's `Warcraft III.exe` (image base 0x400000, 0xab5130 and 0xac78d0) and recorded on Plunder Isle
with `ai-next-expansion.j` and `ai-expansion-ally.j` in `tools/parity/probes/`
([#3392](https://github.com/saschb2b/open-work-work/issues/3392)). 56 of 58 rows agree. The two others start an AI for a
third player on that map for two, which 1.29.2 never runs and ours does.

`GetNextExpansion` numbers the map's Gold Mines from 0 in the order they were made. One that is less than 2240 on foot from
an older one has that one's number, and their gold counts together (0xac7550). A mine is out when

- it holds 600 gold or less (0xac7a46),
- a hall or a Haunted Mine of the computer or of a player it is passive to stands within 1200 of it, also while it is
  being built,
- a finished hall of the computer works it, or one of another computer that answers its calls for help: the mine with the
  shortest way on foot from that hall, up to 2560 (0xac7450, 0xac7390),
- it is over 20000 from the [computer's home](player-ai-captain-walk.md#its-home-without-setcaptainhome).

Of the others it takes one that it can walk to and where no enemy player has a unit or a building within 1500, else one
that an enemy player holds in that way, else one that nobody can walk to. Creeps hold no mine. Among mines of one kind the
[way on foot](player-ai-enemy-targets.md#the-way-on-foot) from that home decides, and among those without a way the
distance as the crow flies.

The answer stands for ten seconds, also when it is -1 for none, unless the mine is gone or down to 600 gold. The other
natives speak of the same mine:

- `GetExpansionX` and `GetExpansionY`: its place, or -1 and -1.
- `GetExpansionFoe` (0xac77e0): of the units within 1500 that the computer is not passive to and that can be hit, creeps
  too, the one with the shortest way on foot from the mine.
- `GetExpansionPeon` (0xabe630): the worker with the shortest way to it. Nobody when there is no way, and the script goes
  on with its list.

| A is the nearest mine, B the next one | 1.29.2 names |
|---|---|
| A is shut in by path blockers | B |
| only A and B have gold, both are shut in | A |
| an enemy's unit 1400 from A; 1600 | B; A |
| only A and B have gold, with an enemy at each; and A is shut in, without one | A and its enemy; B and its enemy |
| a creep at A | A and the creep |
| two creeps at A, 704 and 1120 from it, the nearer one shut in | A and the other creep |
| A holds 600; 601 | B; A |
| an ally's Town Hall 792 from A; 1218 | B; A |
| his Haunted Mine 680 from A; his Barracks 716 | B; A |
| the computer's own second Town Hall 1218 from A; 1984 | B; B |
| only A has gold, and an enemy's Town Hall stands there | A and the hall |
| the nearest mine gets its gold back 2.5 s after the first question | B until 11 s, then A |

Ours took the free mine nearest as the crow flies and called every mine with somebody's hall taken. On Twisted Meadows two
computers sent their armies at the Red Drakes beside corner mines that nobody can walk to, and stood there for 16 minutes
until the end of the game.

## What The Engine Does

The choice, the worker and the order are in `games/warcraft-3/game/ai/g_bot_expansion.c`, the towns in `ai/g_bot.c`. The
natives in `api/api_ai.h` call these.

- **`G_BotExpansionMine`** is the choice above, kept in `botExpansion_t` and [saved](save-load.md). A Gold Mine under a
  Haunted or an Entangled one counts as that player's.
- **`GetExpansionPeon`** (`G_BotExpansionPeon`): a worker gathers gold by any race's ability class (`S_HarvestGathers`:
  `Ahar`, `Aaha`, `Awha`), builds something and stands in the open (not inside a mine, not hidden cargo, not building or
  training). It was an `Ahar` worker, so Acolytes and Wisps never were. `BZ_COMPAT_GUESS`: of those that can walk there it
  is the nearest as the crow flies, for 1.29.2's shortest way.
- **`SetExpansion(peon, id)`**: a building made on a mine (`UnitData` `isBuildOn`, the Haunted Gold Mine) is ordered
  on the mine's centre, as the player's Haunt order and `IssueBuildOrderByIdLocBJ` place it. Any other hall goes to
  the 64-unit grid site nearest the mine, of two as near the lower x ([where the hall goes](ai-expansion-site.md)):
  one that takes returned gold at least 768 from it, as placement allows; a Necropolis or a Tree of Life a step out,
  beside the mine, so a Tree of Life stands in its Entangle range. The worker and the mine
  must share a walkable region (`CM_StaticRegionForRadius`, the routing's static components), and a site is taken
  only in that region and facing the mine (`bexp_faces_mine`): stepping from the mine's centre toward the site, the
  first open ground within twice the distance of the mine's nearest open ground is the mine's face on that side, and
  the line from there to the site must be walkable. So the hall stands on the mine's side of any trees or cliffs; the
  worker walks there by its own routing. `BZ_COMPAT_GUESS`: the lower-y tie, the 18-step limit and the factor 2
  (`BEXP_FACE_REACH`).
- **A false from `SetExpansion` stops the whole build loop.** `common.ai`'s `StartExpansion` ends with
  `return SetExpansion(peon, hall)`, and `OneBuildLoop` returns on a false, so nothing the script asks after its
  `BasicExpansion` line (the House its food asks for, the Keep, the army) is asked again while it fails. The line
  used to start at the worker, in the main base: on Lost Temple no site near the expansion was on a straight walkable
  line from there, `SetExpansion` failed every 2 s once the expansion's creeps were dead (`GetExpansionFoe` null), and
  the Human computer sat at 49 of 54 food with 7000 gold from minute 10 on (#585). A line from the pathable point
  nearest the mine failed too: Lost Temple's expansions have trees close on two sides and open ground on the others,
  the mine's footprint put that point in the strip between the mine and the trees, and every line from there to a
  site where a Town Hall fits crossed the mine or the trees (41 of 54 food, 5000 gold, minute 20). The walkable region
  and the site's own line to the mine replace both. To see the trees around a mine without a game, read
  `war3map.wpm` (the map's pathing cells, 32 units each, flag `0x02` unwalkable) and the trees' positions in
  `war3map.doo` out of the map with `build/bin/mpqtool -mpq <map> cat <file>`.
- **A finished Haunted or Entangled mine founds a town** when no town's site is within the build search's reach of
  it (`G_BotTowns`): town 1 of an Undead expansion has a mine and no hall, `TownHasMine(1)` is true, `TownHasHall(1)`
  false, `GetMinesOwned` counts it and `MeleeTownHall(1, NECROPOLIS_1)` builds the Necropolis there; the finished
  Necropolis then takes the town over as a rebuilt hall does.
- **`SetProduce` of an `isBuildOn` id** (`G_BotBuildOnTownMine`) orders the worker nearest the town's free mine to
  build it on the mine; a town whose mine is already its own overlay asks nothing. The ring search other buildings
  use never reaches a mine's centre.
- **`HarvestGold` at a town whose mine is free has the town's hall entangle it** (`S_EntangleGoldMine`, the
  player's Entangle order with its checks: rooted, in range, one mine per tree; silent and without effect for a hall
  without `Aent`). Wisps gather at no other mine, and `elf.ai` never asks for `egol`. `BZ_COMPAT_GUESS`: when 1.29.2
  entangles an AI expansion is unknown.

Not done: `SetProduce(1, 'egol', town)` builds nothing (no worker builds `egol`; no retail script asks for it).

## Tests And Checks

- `python3 tools/oww.py test wc3-engine 'wc3_bot_expansion.*'` (`games/warcraft-3/game/tests/t_bot_expansion.c`): the
  choice of the mine, case by case as recorded, the ten seconds, the foe and the worker. On the code before #3392 72 of 89
  assertions passed.
- `python3 tools/oww.py test wc3-engine 'wc3_bot_expansion_races.*'` (`games/warcraft-3/game/tests/t_bot_expansion_races.c`):
  an Undead base with a Haunted main mine, a free mine 2048 units away and Acolytes and a Ghoul; the expansion
  natives, `SetExpansion(acolyte, 'ugol')` on the mine, the town the Haunted Mine founds, `GetMinesOwned` 2,
  `SetProduce(1, 'unpl', 1)` at it, the Necropolis taking the town and `HarvestGold(1, 2)` sending Acolytes there;
  `SetProduce` of `ugol` at a Necropolis town; the Night Elf case with `etol`, the entangle and Wisps boarding.
  Before the fix 20 of 49 assertions passed.
- `wc3_bot.expansion_*` (`t_bot.c`) cover the Human sequence and the script path; their main hall now has a mine of
  its own, which is no expansion.
- A real game, recipe in [gathering](player-ai-gathering.md#tests-and-checks) with four slots: Lost Temple, TFT, a
  Human (west), an Undead (north) and a Night Elf (east) computer, fast-forwarded 20 and 30 minutes with `players`
  and `units <id>` every 5 minutes. The `lobby_slot` rows gave every slot team 0, yet the computers fought each
  other (`WC3 AI[n]: MEGA TARGET!!!` in the log), so the run is a free-for-all.

```sh
cd build/play   # start.cfg as in gathering, with these slots:
# lobby_config 4 4 LostTemple
# lobby_slot 1 1 1 2 1 0 1 1 100 Human
# lobby_slot 2 1 2 2 3 0 2 1 100 Undead
# lobby_slot 3 1 3 2 4 0 3 1 100 NightElf
: > cmd; for t in 9000 3000 3000 3000; do printf "wait $t\nplayers\nunits ugol\nunits unpl\nunits etol\nunits egol\nunits uaco\n" >> cmd; done
XDG_DATA_HOME="$PWD/home" ../bin/openwarcraft3 -data "$(cat ../../.wc3data)" -tft -com_fast_forward \
  +set vid_hidden 1 +set sv_cheats 1 +set com_cmdfile "$PWD/cmd" +exec "$PWD/start.cfg" +com_frame_limit 18100
```

  Measured on 1.29.2 data (2026-12-07). Before: in 20 minutes no computer took a second mine; the Night Elf sat at
  8174 gold. After, in three runs: the Undead haunted the free mine at (4480, 6912), nearest its main hall, between
  minutes 15 and 18, and an Acolyte gathered there by minute 19.5; in the 30-minute run it lost that mine by minute
  25, before a Necropolis stood there. The Night Elf computer now runs `common.ai`'s `needs exp` / `attack exp`
  (clearing the expansion's guards, `GetExpansionFoe`), which never ran before, but planted no second Tree of Life
  in 20 minutes: its build order stalled at 30 food with 5000 gold and more, as it did before this change (two
  builder bugs, not the expansion natives: [A Builder Inside A Mine](player-ai-setproduce.md#a-builder-inside-a-mine)). The Human
  computer never reached its `BasicExpansion` line: it had no Keep at minute 20 and 19 gold from minute 15 on, in
  the baseline as well. On later `dev` it reached it and stalled there instead, at 49 of 54 food with gold piling
  up: `SetExpansion` failed every pass (above).
- **The build loop held by `SetExpansion`.** `python3 tools/oww.py test wc3-engine 'wc3_bot_human_keep.*'`
  (`games/warcraft-3/game/tests/t_bot_human_keep.c`): a Human base with a tree line between its Peasant and the
  expansion and a way round; `SetExpansion` sends the Peasant to a site by the mine, refuses a mine walled in on
  every side, and finds the open side of a mine backed by trees whose nearest open ground is a strip behind it (the
  Town Hall has its 16 by 16 cell footprint there, so a site where it does not fit is refused). In a game, a build with
  `WC3_TRACE_AI=1` traces `expansion_ordered` (worker, hall, site) and `expansion_no_site` (worker, hall, mine: the
  stall, every 2 s). With the fix the Human computer ordered its second Town Hall at minute 18.5 on the open
  side of the south-west mine, 544 units north of it, and stood at 51 of 66 food with its Keep at minute 20; no
  `expansion_no_site` came. When creeps still guard the expansion, `GetExpansionFoe` answers them and `StartExpansion`
  waits without calling `SetExpansion`: in one game a Rock Golem stood there to minute 20, because the attack waves
  went for the expansion's creeps once, at minute 5, and not again (#584).
