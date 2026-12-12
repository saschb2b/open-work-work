# Computer Player Expansion

How a computer player of any race takes a second gold mine: the expansion natives of `common.ai`, the towns a mine
founds and the Night Elf entangle. The town model is in [player AI](player-ai.md#towns-outlive-their-halls), the
gathering natives in [gathering](player-ai-gathering.md).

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

## What The Engine Does

All in `games/warcraft-3/game/g_bot.c`; the natives in `api/api_ai.h` call these.

- **A free mine** (`G_BotFreeMine`) is a Gold Mine with gold that no Haunted or Entangled mine stands on:
  `!S_GoldMineIsOverlay(mine) && S_GoldMineGoldFor(player, mine) > 0`. `S_GoldMineCanHarvest`, used before, passed the
  Gold Mine hidden under every overlay, so an Undead or Night Elf computer's expansion was its own main mine.
- **A taken mine** (`G_BotMineTaken`): a town hall (TownHall classification) or a gold drop-off of any player,
  finished or not, stands within the build search's reach of it (1024 units on either axis) and has no other mine
  nearer. `BZ_COMPAT_GUESS`: how 1.29.2 tells a taken mine from a free one is unknown. Before, a mine was taken when
  the gold drop-off nearest to it on the whole map belonged to anyone, which on a real map is every mine: no
  computer player expanded, Human and Orc included (a 20-minute Lost Temple run, below).
- **`GetNextExpansion`** keeps the free, untaken mine nearest the player's main hall; the choice is dropped when the
  mine stops being free (haunted, entangled, mined out) or the accepted build order is gone.
- **`GetExpansionPeon`** (`G_BotExpansionWorker`) is the worker nearest the mine that gathers gold by any race's
  ability class (`S_HarvestGathers`: `Ahar`, `Aaha`, `Awha`), builds something and stands in the open (not inside a
  mine, not hidden cargo, not building or training). It was an `Ahar` worker, so Acolytes and Wisps never were.
- **`SetExpansion(peon, id)`**: a building made on a mine (`UnitData` `isBuildOn`, the Haunted Gold Mine) is ordered
  on the mine's centre, as the player's Haunt order and `IssueBuildOrderByIdLocBJ` place it; a hall that takes
  returned gold searches rings from just beyond the 512-unit mine clearance; any other hall (Necropolis, Tree of
  Life) from the first ring, beside the mine, so a Tree of Life stands in its Entangle range. A site is taken only
  on a walkable line from the pathable point nearest the mine (`CM_ClosestPathablePointForRadius`), so the hall stands
  on the mine's side of any trees or cliffs; the worker walks there by its own routing. `BZ_COMPAT_GUESS`: the ring
  order and the 24-ring limit.
- **A false from `SetExpansion` stops the whole build loop.** `common.ai`'s `StartExpansion` ends with
  `return SetExpansion(peon, hall)`, and `OneBuildLoop` returns on a false, so nothing the script asks after its
  `BasicExpansion` line (the House its food asks for, the Keep, the army) is asked again while it fails. The line
  used to start at the worker, in the main base: on Lost Temple no site near the expansion was on a straight walkable
  line from there, `SetExpansion` failed every 2 s once the expansion's creeps were dead (`GetExpansionFoe` null), and
  the Human computer sat at 49 of 54 food with 7000 gold from minute 10 on (#585).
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
  expansion and a way round; `SetExpansion` sends the Peasant to a site by the mine, and refuses a mine walled in on
  every side. In a game, a build with `WC3_TRACE_AI=1` traces `expansion_ordered` (worker, hall, site),
  `expansion_no_site` (worker, hall, mine: the stall, every 2 s) and `expansion_order_lost` (the order was dropped
  before the hall started). With the fix the same game's Human computer stood at 66 of 72 food with its Keep at
  minute 15. Its second Town Hall then waited on the expansion's creeps (`GetExpansionFoe` answered a Rock Golem to
  minute 20): its attack waves went for them once, at minute 5, and not again (#584).
