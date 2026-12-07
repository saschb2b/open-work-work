# What A Computer Pays For Its Hero

`common.ai`'s `StartUnit` orders a unit only once the player can afford one, and it asks the price from
`GetUnitGoldCost(unitid)` and `GetUnitWoodCost(unitid)`. The engine answers the unit type's price from
`UnitBalance.slk`, for a Hero too: 425 gold and 100 lumber for a first Hero, although a melee player holds a hero
token that makes the first Hero free ([hero tokens](hero-tokens.md)), and although a dead Hero is revived for less
than its training price ([Hero Revival And New Heroes](player-ai.md#hero-revival-and-new-heroes)). So a computer
saves up the full price before it orders its free Hero, and keeps it afterwards; and it waits for the training
price before it revives a low-level Hero.

Whether retail's natives answer the same is not settled by its data, so the natives are unchanged. This page records
what the data says and what the delay costs in a whole game, for a comparison with a retail replay.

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

So no file says what the natives answer while a token is held or for a dead Hero. Answering "what this player would
be charged now" would be a guess, and the natives stay with the table price.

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
- If the natives answered 0 while a token is held, the Hero would be ordered at the first pass after the Altar is
  done, about 54 s, two minutes earlier, and the computer would have its Peasants and Footmen that much sooner. A
  retail replay of the same opening (the time of the first Hero, and the computer's gold when it appears) decides
  which one retail does.

Grep a run for `event=unit_queued` and `event=building_completed` with `player=1`; the `WC3_DEBUG_AI count ...
gold= lumber=` lines between them give the gold.

## Open

- What retail's `GetUnitGoldCost` and `GetUnitWoodCost` answer for a Hero while a token is held, and for a Hero the
  player owns dead. A retail replay of `human.ai` on `(2)PlunderIsle` settles the first: the Hero at about 54 s
  means the token is priced in, at 166 to 188 s it is not.
- If retail prices the token in, the change belongs in the two natives of `games/warcraft-3/game/api/api_ai.h`
  only, for the AI's own player, through `G_HeroTokenPays` (`g_building.c`) and the revival price of
  `G_QueueHeroRevive`; every other cost query keeps the table price.
