# What A Computer Pays For Its Hero

`common.ai`'s `StartUnit` orders a unit only once the player can afford one, and it asks the price from
`GetUnitGoldCost(unitid)` and `GetUnitWoodCost(unitid)`. The engine answers the unit type's price from
`UnitBalance.slk`, except **0 for a Hero while the AI's own player holds a hero token** ([hero tokens](hero-tokens.md)):
`BotUnitCost` in `games/warcraft-3/game/api/api_ai.h`, through `G_HeroTokenPays` (`g_building.c`), the same check
the payment makes. A Hero the player owns dead keeps its **training** price, although its revival costs less
([Hero Revival And New Heroes](player-ai.md#hero-revival-and-new-heroes)): retail does the same.

Both answers were measured in 1.29.2 ([below](#measured-in-1292)); the scripts and data do not settle them. Before,
the table price was answered for a token Hero too, and a computer saved 425 gold and 100 lumber for its free Hero,
training nothing meanwhile ([a whole game](#a-whole-game-measured)).

## Evidence (1.29.2)

Read with `build/bin/mpqtool -mpq "<data>/War3x.mpq" cat 'Scripts\common.ai'` (and `human.ai`, `orc.ai`,
`undead.ai`, `elf.ai`, `Blizzard.j`; `War3.mpq` holds the Reign of Chaos copies, which agree).

- **The natives.** `native GetUnitGoldCost takes integer unitid returns integer` and `GetUnitWoodCost` (lines 21
  and 22) take no player. The AI Editor names them "Gold Cost of Unit", "Gold cost of ~Unit Type"
  (`UI\TriggerStrings.txt`, the AI functions of `UI\AIEditorData.txt`) and gives them no hint text, unlike the
  natives around them (`GetGoldHint="The amount of gold currently owned by the AI player"`). Nothing describes a
  token or a revival.
- **Their callers.** `StartUnit` (line 1245) and `StartExpansion` (line 1325, a town hall) are the only callers in
  `common.ai`; no race script calls them. `StartUnit` treats a cost of 0 as "as many as needed"
  (`if gold_cost == 0 then set afford_gold = need_qty`). That branch is no sign of a token: `common.ai` names units
  whose table price is 0 gold, such as `SHADE` (`ushd`), `ELF_MINE` (`egol`), `SKEL_WARRIOR` and `ENT`, and
  `demo.ai`, an older copy of the same loop (`set_start`), has the same branch.
- **The Hero requests.** Each race's opening asks for the first Hero a few entries after its Altar, with workers
  behind it: `human.ai` `build_sequence` has `SetBuildUnit( 1, HUMAN_ALTAR )` after 6 Peasants and
  `SetBuildUnit( 1, hero_id )` between 9 and 11 Peasants; `orc.ai` between 10 and 11 Peons, `undead.ai` after the
  second Ziggurat and 3 Ghouls, `elf.ai` between 9 and 10 Wisps. Every later request is the "always rebuild heroes
  for defense" block, `SetBuildUnit( 1, hero_id )`. No script holds a gold threshold, a comment about the Hero's
  price or a timing note around it. Because `StartUnit` returns false on a Hero it cannot afford and `OneBuildLoop`
  then stops the pass, the workers behind the Hero wait as long as the Hero does, whatever the native answers. The
  scripts read the same under either answer.
- **`Blizzard.j`.** `bj_MELEE_STARTING_HERO_TOKENS = 1` under "Starting Hero Tokens (free heroes)", given by every
  `MeleeStartingUnits<Race>` with `SetPlayerState(whichPlayer, PLAYER_STATE_RESOURCE_HERO_TOKENS, ...)`; it says
  nothing about how the AI prices a Hero. `UI\WorldEditStrings.txt` calls the state "Available free Heroes".

So no file says what the natives answer while a token is held or for a dead Hero; a retail game does.

## Measured In 1.29.2

`Warcraft III.exe` 1.29.2 under GE-Proton's Wine in a private prefix on Xvfb, as in
[a scripted probe on a hidden display](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display), on a copy of
`Maps/(2)PlunderIsle.w3m` whose player 2 is a Normal computer and whose `main` replaces the melee triggers with
`MeleeStarting*` (no victory check) and a probe. The probe logs player 2's `EVENT_PLAYER_UNIT_TRAIN_START`,
`CONSTRUCT_START`/`FINISH`, `HERO_REVIVE_START`/`FINISH` with gold, lumber and `PLAYER_STATE_RESOURCE_HERO_TOKENS`
through `Preload` (each line kept in a JASS array and rewritten with `PreloadGenEnd` every 15 s). When the first Hero
finishes training it is killed 5 s later at level 1, and for 150 s a 0.05 s timer holds the computer's gold at 300
and lumber at 50 at most: over the level-1 revival price (425 x 0.4 = 170 gold, 0 lumber), under the training price.

| Script | Altar done | First Hero ordered | Gold, lumber, tokens then |
|---|---|---|---|
| `undead.ai` (Crypt Lord) | 95.0 | 96.1 | 210, 50, 1 to 0 |
| `human.ai` (Paladin) | 61.5 | 76.1 | 187, 1, 1 to 0 |

- **The token is priced in.** Both Heroes were ordered with far less than 425 gold and 100 lumber, `undead.ai`'s at
  the first build pass after its Altar. `human.ai`'s waited 15 s on the entry before it, its second Farm (80 gold,
  20 lumber): `StartUnit` stops the pass at an entry it cannot afford, and the Farm was ordered 4 s after the Hero.
  An answer of 0 is what lets `StartUnit` order without reserving anything (`if gold_cost == 0 then set afford_gold =
  need_qty`).
- **A dead Hero costs its training price.** The dead level-1 Crypt Lord stayed dead through the 150 s at 300 gold and
  50 lumber, the build loop stopped at it (nothing else was trained). Released, the computer reached 340 gold and 90
  lumber at 310 s (no revival), 440 and 150 at 320 s, and began the revival at 320.1 s, charged 170 gold and no
  lumber, the revival price. `human.ai`'s dead level-1 Paladin the same: unrevived from 136 to 286 s at 300 and 50,
  revived at 302.1 s for 170 gold once gold passed 425. So `GetUnitGoldCost` answers 425 and `GetUnitWoodCost` 100
  for it.
- The computer's race came from the lobby, not the map, until the map's flags had **fixed player settings** (`0x20`)
  and custom forces (`0x40`): the first run, without them, drew Undead for a slot set to Human. The w3i patch is
  `players[1].type = 2` (computer) and `race = 1` (Human) at the player record's first bytes, and the flags word after
  the camera bounds, margins and size; pack the members with `build/bin/mpqtool -mpq out.mpq pack ...`, put the
  original's 512-byte `HM3W` header in front, and write the probe script with `maptool -script ... -j probe.j -save`.
  The probe is `tools/parity/probes/ai-hero-cost.j`.

## A Whole Game, Measured

`human.ai` (Normal) on `(2)PlunderIsle`, 1.29.2 data, The Frozen Throne, the other player idle, three runs of the
trace build ([the recipe](player-ai-setproduce.md#tests-and-checks); `lobby_slot 1 1 1 2 1 0 1 1 100 Human` for the
computer, `+com_frame_limit 2100`). Times are game seconds; gold and lumber are the computer's at that moment.

| Run (Hero) | Ninth Peasant queued | Altar done | Gold reaches 425 | Hero ordered | Gold and lumber then |
|---|---|---|---|---|---|
| 1 (Paladin) | 48.2 | 53.3 | 110.2 (43 lumber) | 188.2 | 1273, 103 |
| 2 (Archmage) | 46.2 | 52.9 | 120.2 (53 lumber) | 166.2 | 875, 103 |
| 3 (Paladin) | 46.2 | 52.9 | 110.2 (33 lumber) | 168.2 | 1039, 103 |

- The Hero is ordered 113 to 135 s after its Altar is done, and in that time the computer trains nothing: the
  build order stands at the Hero with 9 Peasants, 2 Farms and a Barracks. The moment the Hero is ordered, the same
  pass orders the 10th and 11th Peasants and the first Footmen, and the next pass two seconds later the rest; most
  of the saved gold is spent within those two seconds.
- **Lumber, not gold, is what the wait ends on here.** 425 gold is there 57 to 67 s after the Altar; the 100 lumber
  comes 46 to 78 s after that. Four Peasants are on wood (`peon_assignment`: `HarvestGold(T,4)`, `HarvestWood(0,1)`,
  `HarvestGold(T,1)`, `HarvestWood(0,1)`, `HarvestWood(0,15)`) and brought in about 90 lumber from 68 s to the Hero.
  Whether that rate matches retail is not measured either.
- With the token priced in, the Hero is ordered at the first pass after its Altar (`wc3_bot_hero_cost.*`), as in
  retail's table above.

Grep a run for `event=unit_queued` and `event=building_completed` with `player=1`; the `WC3_DEBUG_AI count ...
gold= lumber=` lines between them give the gold.

## Tests

`python3 tools/oww.py test wc3-engine 'wc3_bot_hero_cost.*'` (`games/warcraft-3/game/tests/t_bot_hero_cost.c`, scripts
`Scripts/test_hero_cost*.ai`): with a token and 100 gold a script running `StartUnit`'s check orders the Paladin
(400 gold, 90 lumber in the fixture) and keeps its gold; without one it waits; the token prices only Heroes and only
for the AI's own player; a dead level-1 Paladin is asked at its training price.

## Open

- Revival needs no free food here; whether retail's does is not measured.
