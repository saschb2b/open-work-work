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

## Workers

`G_BotHarvest` picks the nearest free units to the town for which `S_HarvestGathers(unit, resource)` holds
(`s_harvest_lumber.c`), by ability class (`code` of the unit's ability, so a map's own `A0xx` on `Aaha` counts):

| Resource | Ability class |
|---|---|
| gold | `Ahar` with a gold capacity, `Aaha`, `Awha` |
| lumber | `Ahar` or `Ahrl` with a lumber capacity, `Awha` with valid data |

`S_HarvestGather(worker, target)` then starts the same move the player's Gather order starts: `wisp_harvest_start`
or `harvest_start` at a tree, `S_AcolyteHarvestOrder` or `S_CargoOrderBoard` at an overlay mine,
`harvest_gold_order` at a free Gold Mine. It answers false when no ability of the worker takes the target (an
Acolyte at a Gold Mine nobody has haunted); the worker stays reserved for that pass and idle.

1.29.2 counts only the workers its own passes sent (#1170). `bot->gatherers` remembers them across
`ClearHarvestAI`, by edict and spawn time; bot shutdown and a load clear it, and `RecycleGuardPosition` drops the
worker. A worker the map or a recycle ordered to the mine is assigned again at the next pass. Plunder Isle, custom
script `ClearHarvestAI` + `HarvestWood(0, 20)` every second: the starting Peasants, harvesting gold from their
creation orders, all went to trees at the first pass, and a recycled woodcutter took the two mine orders, then
851974 and `smart` on a tree at the next pass. With `HarvestGold(0, 20)` the recycled worker got a third 851974 and
`harvest`. A Peasant without cargo is ordered through `G_BotGatherer`: 851974, then `smart` on the tree or
`harvest` on the mine, which map triggers see. Other workers and a worker carrying resources keep the silent start
below; their published orders were not measured. Native passes run at whole seconds + 0.2 s, retail's at whole
seconds. `t_ai_recycled_wood.c` covers both resources, a map-ordered worker, shutdown, slot reuse and a load.

A member counts as already at work (`G_BotHarvesting`), and is reserved without a new order, when its move belongs to
`CAbilityGoldMine` or `CAbilityAcolyteHarvest` (gold), `CAbilityHarvest` or `CAbilityWispHarvest` (lumber), or when
it is a Wisp inside an overlay mine (`S_CargoTransportForUnit`, looked up only for hidden units) or walking to board
one (`CAbilityBattlestations` with the mine as `orders->resource_goal`). Giving such a Wisp a new order every pass
would pull it out of the mine every one to three seconds.

A unit in a captain's roster is never taken for harvesting and never counted as a harvester: the Ghouls
`SetAssaultGroup` claimed stay with the attack wave.

## Not Done

- Expansion for all four races, a town founded by a Haunted Mine and the Night Elf expansion's entangle are in
  [expansion](player-ai-expansion.md).
- **`StopGathering` does not stop Acolytes or Wisps inside a mine**; it names the three Harvest moves.

## Tests And Checks

- `python3 tools/oww.py test wc3-engine 'wc3_bot_harvest_races.*'` (`t_bot_harvest_races.c`): a Necropolis with a
  Haunted Mine, three Acolytes and Ghouls, a Tree of Life with an Entangled Mine and five Wisps, the natives through
  the script VM (`test_harvest_races.ai`), and a Town Hall with Peasants as before.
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
