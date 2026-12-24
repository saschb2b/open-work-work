# Warcraft III Food, Supply, And Upkeep

## Contract

Food is generic unit data, not a Farm special case. `UnitBalance.slk` fields `fused` / `fmade` (and their object-data aliases) populate `UnitBalance_t.foodUsed` / `foodMade`. The authoritative runtime aggregate remains the owning player's `PLAYERSTATE_RESOURCE_FOOD_USED` and `PLAYERSTATE_RESOURCE_FOOD_CAP`, but every live `edict_t` also owns the amount it has actually contributed through `edict.food.used` / `edict.food.made`.

Keep those two levels separate:

```text
UnitBalance foodUsed/foodMade
        -> per-edict accounted food
        -> owning player Food Used/Food Cap
```

Do not add or subtract the type value directly in lifecycle code. Use `G_SetUnitFoodUsed()` / `G_SetUnitFoodMade()` so repeated activation is idempotent and death, removal, and ownership changes can reverse exactly the amount previously accounted.

`G_ActivateUnitFood()` activates both values for an already active unit. Construction and training deliberately use narrower transitions because their two food values become active at different times.

## Lifecycle

`SetPlayerState` writes food used and cap without updating either food score.
When a unit changes either balance, `G_AdjustFoodStat` samples both peaks.
The comparison is unsigned even though JASS reads a signed integer. In
`tools/parity/probes/food-score.j` on 1.29.2, setting used to 10 then −3
left the peak at zero. Creating a Peasant raised it to −2, which survived
removal and a later balance of 6. Conversely, −4 replaced a peak of 11.
Food affordability still uses signed arithmetic.

Pre-placed live units are normalized through the same per-edict setters during `G_ClientBegin()`. Runtime CreateUnit-style creation, summons, figurines, and debug unit spawning activate food after the entity exists. Dead units do not contribute.

Construction is:

```text
placement accepted
    -> validate Food Used against current cap
    -> spawn foundation
    -> foundation owns its Food Used
    -> Food Made remains zero while construction is non-null
    -> completion assigns UnitBalance.foodMade to the building
```

This gives symmetric provider behavior:

```text
completed food provider -> +Food Made
provider death/removal  -> -the same Food Made
```

Destroying providers may therefore leave `Food Used > Food Cap`. Existing units and active training reservations remain alive/accounted; the over-cap state only prevents a new positive-food reservation from succeeding.

`unit_die()` and `G_FreeEdict()` clear the edict's accounted Food Used and Food Made immediately. Food is therefore released at the death transition rather than corpse decay. `G_SetUnitPlayer()` transfers any accounted contribution from the old owner to the new owner without re-reading type data, so Charm and `SetUnitOwner` preserve the exact runtime contribution.

Hero revival reactivates the revived hero's unit-data food contribution. Trigger/native revival (`ReviveHero`) is a forced lifecycle transition and may go over the cap, as in 1.29.2. An Altar's revival and a Tavern's awakening need the Hero's food free, and the Altar takes it as the revival queues: [Hero revival: Food](hero-revival.md#food).

## Training Queue Reservation

Lost Temple control (#1916, 1.29.2 and Open Work Work): start with a Town Hall, a Barracks, 5000 gold
and 0/12 food. Three immediate `hfoo` orders in one frame leave 4865, 4730 and 4595 gold, each at 2/12.
The panel shows the active Footman and two waiting. At 22 game seconds the first is out, the second is
training and one waits (4/12). Order 851976 at 24 seconds drops the waiting unit (4730 gold, 4/12).
Repeat at 26 seconds to cancel the active one (4865 gold, 2/12). Compare by game clock or completion
event because map loading and playback speed change the wall time of those frames.

With every other unit of the map removed, `python3 tools/oww.py parity quiet-queue` gives the same 28 rows in both games
(#1916). Three Footmen are ordered in one Barracks and eight in a second, in one frame. Ten are paid at once and the
eighth is refused, for a Barracks holds seven. Waiting Footmen hold no food: it is 4/12 while the first pair trains, 8/12
with the second and 12/12 with the third. Then the second Barracks' fourth Footman waits at 12/12, its gold still paid.
Neither Barracks loses life. The damaged one in the issue's picture came from the camp beside it (#2979).

The existing training queue stores hidden queued units as linked edicts through `edict.build`. Food reservation uses those same entities; no parallel queue structure is required.

Only the active head may reserve food. The reservation is attempted immediately when an empty queue receives its first item, and immediately when completion/cancellation promotes a waiting item to the head; the per-frame retry remains authoritative while a head is food-blocked:

```text
producer->build (active head)
        -> G_ReserveTrainingFood()
        -> Used + head.foodUsed <= Cap ?
              yes: head owns food.used and training advances
              no:  progress remains unchanged and the next tick retries

head->build (later queue item)
        -> food.used remains zero until it becomes the head
```

Immediate head reservation matters for command-time checks. Once item A becomes the active head, a second Train click must observe A's newly accounted Food Used; only later waiting items are omitted from the food total. Gold/lumber remain charged at queue insertion for every item.

`G_GetTrainCommandState()` also reports current gold, lumber, and food shortages, but that UI/order check is not the authoritative reservation. Supply can change while an item waits, so `ai_train_build()` re-checks at the active queue slot.

Resource shortages use `BUILD_COMMAND_UNAFFORDABLE`, not the prerequisite-only `BUILD_COMMAND_DISABLED` state. This keeps the train/build icon visible and clickable while still rejecting the order authoritatively. `SP_TrainUnit()` re-checks the state on click and sends the established Warcraft command key (`Nogold`, `Nolumber`, or `Nofood`/`Maxsupply`) through the dedicated command-error presentation. Requirement-disabled commands remain inert.

Completion does not charge Food Used again. The queue entity already owns the reservation and becomes the visible trained unit; completion only activates `foodMade` if the trained unit type provides supply. This is the ownership transfer:

```text
hidden queue edict with food.used=N
        -> reveal same edict
        -> visible unit still owns food.used=N
```

A food reservation failure emits the `Nofood` command error once when that item first becomes the active blocked head. The item records that notification state so the per-frame retry does not spam the player. When supply later becomes available, successful reservation clears the waiting state and refreshes the selected producer's queue panel.

The build-queue panel uses zero `starttime/endtime` as a server-authored sentinel for a food-blocked head. The client holds the production bar at zero and continues drawing all waiting queue icons. When the head eventually reserves food, the server rewrites the panel with normal timing, so the progress bar starts from that transition rather than pretending training continued while supply-blocked.

Queue icons are cancellation targets. The server receives `canceltrain <slot>`, unlinks that exact hidden training edict, refunds its configured gold/lumber cost, releases only food actually owned by `edict.food.used`, and frees the hidden entity. Cancelling an unreserved blocked head therefore cannot reduce some other unit's Food Used. If the head is cancelled, the next item becomes active and immediately attempts its own reservation.

Destroying or explicitly removing a producer runs the same queue-cancellation ownership path for every queued item: all paid gold/lumber is refunded, the active reservation (if any) is released, and hidden queue entities are freed. Producer destruction does not briefly activate later queue items while cancelling the queue.

## Stock Values

No text table of retail 1.29.2 sets `FoodCeiling`, `UpkeepUsage`, `UpkeepGoldTax` or `UpkeepLumberTax`:
`Units\MiscMetaData.slk` names them (`fcap`, `upku`, `upkg`, `upkw`, section `Misc`) and nothing else in the archives
has them (`mpqtool -data <dir> grep UpkeepUsage`). The game falls back to values in its executable, by game version, and
only a map's `war3mapMisc.txt` sets them. `G_InitFoodConstants()` (`games/warcraft-3/game/core/g_main.c`, called by
`InitConstants()`) does the same, each key by itself: a key the Misc tables have wins, a missing one takes the stock
value for `fs_expansion`.

| Constant | Reign of Chaos | The Frozen Throne | In `Warcraft III.exe` 1.29.2 (file offset) |
|---|---|---|---|
| `FoodCeiling` | 90 | 100 | `int[2]` at `0xa688e8`, read by the loader at `0x2f4a0`, which clamps a Misc value to 1..999 |
| `UpkeepUsage` | 40, 70 | 50, 80 | two `int[10]` at `0xa68898` and `0xa688c0`, padded with 10000; loader at `0x30060` |
| `UpkeepGoldTax` | 0, 0.30, 0.60 | the same | ten reals filled by the static initialiser at `0xf60` as 0, 30, 60, 60, ... over 100; loader at `0x2fe40` |
| `UpkeepLumberTax` | none | none | ten zeros, filled by the initialiser at `0x1100`; loader at `0x2ff50` |

The tables sit right before the key names in the file (`0xa68974`), and the loaders index them with the game version
clamped to 1. Open Work Work keeps two levels and three taxes rather than ten of each: food above the last level is the
last tier and `G_UpkeepRate()` clamps to the last tax, which is what retail's padding does. No lumber list means
100% lumber income.

What the data corroborates without the executable: `Scripts\common.ai` has `UPKEEP_TIER1 = 50` and
`UPKEEP_TIER2 = 80`; `GlobalStrings.fdf` has three general labels (`UPKEEP_NONE`, `UPKEEP_LOW`, `UPKEEP_HIGH`) and
`UI\TipStrings.txt` speaks of three levels; `Patch-TFT.txt` lists as a known issue that the AI Editor shows a food
limit of 90 "even though 100 (or more) is possible" and names lumber upkeep as something a map turns on through its
gameplay constants; 19
retail maps switch upkeep off with `UpkeepUsage=10000,...` ([gameplay constants](../../editor/gameplay-constants.md)).
The 30% and 60% taxes and the Reign of Chaos values are in no data file, only in the executable.

Before these stock values existed the constants read 0 and empty with retail data: no food limit (farms kept raising
the cap past 100) and 100% gold income at any army size. The engine tests did not show it because
`games/warcraft-3/game/tests/t_utils.c` sets 100, 50/80 and 0/0.30/0.60 by hand before every test;
`t_upkeep_defaults.c` runs `G_InitFoodConstants()` against a Misc cache of its own instead.

## Food Ceiling And Debug Override

`Misc.FoodCeiling` initializes `PLAYERSTATE_FOOD_CAP_CEILING`. Provider accounting keeps the complete raw `PLAYERSTATE_RESOURCE_FOOD_CAP`; validation and HUD presentation use `G_GetEffectiveFoodCap()`, which clamps that raw value to the positive ceiling. This preserves provider contributions above the ceiling so later provider death can subtract the correct amount.

Runtime CVar:

```sh
+set wc3_food_limits 0
```

With food limits disabled, positive-food production no longer fails because `Food Used + cost > effective cap`. Food Used is still reserved/accounted, so the resource bar and upkeep continue to describe the actual army. Gold, lumber, tech requirements, producer lists, and placement rules are unaffected. The default is `wc3_food_limits 1`.

## Upkeep

Upkeep is derived from authoritative Food Used, not Food Cap. `G_InitFoodConstants()` reads the Warcraft gameplay constants `Misc.UpkeepUsage`, `Misc.UpkeepGoldTax`, and `Misc.UpkeepLumberTax`; `war3mapMisc.txt` can therefore override the [stock values](#stock-values) through the existing misc-data load order. Tax values are fractions removed from income, so standard `0.00,0.30,0.60` gold tax produces 100%, 70%, and 40% income.

`G_SetUnitFoodUsed()` recomputes the rates whenever accounted food changes. Direct JASS `SetPlayerState(PLAYER_STATE_RESOURCE_FOOD_USED, ...)` does the same. Fresh player state initializes both upkeep-rate slots to 100 before the first food recomputation.

1.29.2 plays `UpkeepLevel` from `UISounds.slk` and shows the new tier below the day/night clock when Food Used crosses a threshold in either direction. A change to another player's economy has no cue on the local seat. Repeated values and changes within the same tier leave the existing notice's timing alone. Each crossing updates tax readback immediately. The presentation pass emits one cue and displays the final tier even when several crossings occur in one tick, including a return to the original tier.

The notice uses the localized, color-marked `UPKEEP_NONE`, `UPKEEP_LOW` and `UPKEEP_HIGH` strings. It replaces the prior notice, stays opaque for about ten seconds, and fades over the following three seconds. The resource bar and the ordinary message stack have their own presentation. A new chat or scripted message can appear while the notice is still visible.

Its letters begin 0.053 below the top of the screen and stand on 0.070, right under the clock, in 1.29.2 and here
(`tools/parity/probes/input-upkeep-notice.j` with its `.txt`, every tier in both games). The
[game timer](time-of-day.md#game-timer), which 1.29.2 has not, hangs at the same place and starts below the notice
until that has faded.

JASS upkeep states expose the tax percentage, so the Frozen Throne probe read gold 0 at 50 food, 30 at 51 and 80,
and 60 at 81 and 100. Lumber read 0 in all stock tiers. Explicit writes read back until Food Used changes. The
income and HUD slots store the percentage kept. In 1.29.2, setting gold tax to 70 and lumber tax to 60 yielded
3 gold and 4 lumber per 10 gathered. Upkeep state limits also compare tax percentages. Their saved baselines
store the same income percentages as the slots and convert at comparison time.

Stored resources are never retroactively changed when the upkeep tier changes.

### What Upkeep takes

Measured in 1.29.2 on Lost Temple ([#2139](https://github.com/saschb2b/open-work-work/issues/2139)), each kind of gain in
a window of its own: `tools/parity/probes/upkeep-gains.j` at Low and High Upkeep and `insane-income.j` with a user and
three computers of different levels.

| Gain | Upkeep | Counted as gathered |
|---|---|---|
| Gold and lumber that a worker, Acolyte, Wisp or Ghoul brings | taxed | yes |
| A bounty | taxed: 60 gold gave 42 at Low and 24 at High | no |
| Transmute and Pillage | taxed | no |
| An item sold to a shop | taxed: Boots of Speed gave 87 of 125 gold at Low | no |
| Gold Coins, a Bundle of Lumber, `SetPlayerState`, `AdjustPlayerStateBJ` | all of it | no, but [see below](#counters-of-gathered-gold) |
| The refund of a cancelled order | all of it | no |

1.29.2 keeps gold and lumber in tenths. Five gains of 58.8 gold came in as 58, 59, 59, 59 and 59, and `SetPlayerState`
clears the tenths. Ours keeps them in `playerScript_t.tenths`.

**An Insane computer gathers twice as much.** A Peasant's trip gave it 20 gold or 20 lumber, an Acolyte 20 gold at each
beat, a Ghoul 40 lumber, a Wisp 20 gold or 10 lumber. Its Gold Mine lost the ordinary 10 each time, and one with 5 gold
left gave 10. Upkeep comes off the doubled amount. Its other gains are ordinary, and so is everything an Easy or Normal
computer or a user gets. That is all the engine does for the level. What else Insane does differently is in Blizzard's
[scripts](player-ai.md). Our own [Master](master-computer.md#why-two-levels) gathers what an Insane computer gathers,
our Hard computer what everybody else does.

### Counters of gathered gold

| Counter | Grows by |
|---|---|
| `PLAYER_STATE_GOLD_GATHERED`, `PLAYER_SCORE_GOLD_MINED_UPKEEP` | what upkeep leaves |
| `PLAYER_SCORE_GOLD_MINED_TOTAL` | the gathered gold, for an Insane computer twice the ordinary |
| `PLAYER_SCORE_GOLD_LOST_UPKEEP` | the difference |

A script that writes `PLAYER_STATE_GOLD_GATHERED` moves both mined counters by the same change, so the 100 gold of
`AdjustPlayerStateBJ`, which adds them to that state too, are in both. The lumber counters take the gathered lumber and
what upkeep took of it.

### In the engine

`units/g_income.c` credits every taxed gain: `G_CreditResourceIncome()` what was gathered, `G_CreditTaxedGain()` a bounty,
Transmute, Pillage and a sale. Both add tenths and return the whole number that came in. The `+N` over what was gathered
is that number, the others show [the full amount or nothing](resource-gain-text.md#which-number-it-shows). Coins, refunds
and gifts go through `G_AddResource()`. Until #2139 a bounty and a sale came in full, Transmute's and Pillage's gold
counted as mined, the tenths were dropped and an Insane computer gathered like everybody. Tests: `t_income.c`,
`wc3_combat.bounty_pays_upkeep_and_clamps_to_resource_cap`,
`wc3_spell.transmute_pays_upkeep_and_the_bounty_twice`, `wc3_spell.pillage_pays_upkeep_and_is_not_mined`,
`wc3_drop_item_pawn.a_sold_item_pays_upkeep` and
`wc3_goldmine_retail.an_insane_computers_mine_loses_the_ordinary_gold`.

## HUD And JASS

The resource bar displays `FoodUsed/FoodCap` when cap is nonzero and only `FoodUsed` when cap is zero. Supply text turns red when `FoodUsed > FoodCap` and the cap is nonzero; with no food provided the lone `FoodUsed` stays white. Retail 1.29.2 drew a white `2` for one Footman on a probe map with no food buildings (`(2)BootyBay.w3m` with its melee triggers replaced by one `CreateUnit`, run on a private Wine prefix and Xvfb `-fbdir` display as in [retail camera tracing](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display)); before, every map without supply showed it red. Test: `wc3_food_no_cap_colour.*`. The upkeep tier is still derived by `G_GetPlayerUpkeepTier()` from the active `UpkeepUsage` constants; HUD code does not maintain a second threshold table. `ResourceBarUpkeepText` resolves `UPKEEP_NONE`, `UPKEEP_LOW`, or `UPKEEP_HIGH` from `GlobalStrings.fdf` when present and retains the existing English labels only as a missing-data fallback. The text is drawn white and the string colours itself: retail's labels carry their codes (`"|Cff00ff00No Upkeep"`, `|Cffffff00`, `|Cffff0000`) and `ResourceBar.fdf` gives the text no `FontColor`. A map's `war3mapSkin.txt` label without a code is white, as DotA v6.83c's `UPKEEP_NONE=v6.83c` is in 1.29.2; ours tinted it green by tier before. Test: `wc3_upkeep_text_colour.*`.

Gold, lumber, supply, and upkeep hover help use the retail global-string identifiers `RESOURCE_UBERTIP_GOLD`, `RESOURCE_UBERTIP_LUMBER`, `RESOURCE_UBERTIP_SUPPLY`, and `RESOURCE_UBERTIP_UPKEEP`. `UI_LoadHudConsole()` explicitly loads `GlobalStrings.fdf` before the four stable named value frames from `ResourceBar.fdf` are serialized. Retail `ResourceBar.fdf` leaves the resource icon textures unnamed, so Open Work Work does not invent icon-frame names or hard-coded replacement hit rectangles. The named value frames retain FDF-owned geometry and are the authoritative passive hover targets.

The resource tooltip heading is live player state, not just the static Ubertip body. Gold, lumber, and food use the externalized `COLON_GOLD`, `COLON_LUMBER`, and `COLON_FOOD` labels followed by a literal `{value}` marker in the server-authored tooltip. The client expands that marker from the hovered frame's `Stat` binding through the same `SCR_GetStringValue()` path used to draw the visible bar. This is intentional: a console layout can have been serialized before the newest playerstate snapshot arrives, so baking the server's then-current Gold/Lumber/Food value into the tooltip can leave a stale `0` while the bar itself correctly displays a newer value. Food therefore also shares the exact `FoodUsed/FoodCap`/ceiling formatter used by the visible text. Upkeep uses `COLON_UPKEEP` plus the current localized `UPKEEP_*` label, followed by `COLON_GOLD_INCOME_RATE` and the current `PLAYERSTATE_GOLD_UPKEEP_RATE`. The console refresh cache includes both upkeep-rate player states so an upkeep-rate change refreshes the server-authored Upkeep heading.

Upkeep string layout is version-aware. If `RESOURCE_UBERTIP_UPKEEP` already contains multiple numeric tier ranges, Open Work Work treats that as a complete authored/localized legend and preserves it verbatim. Otherwise it prefers the split `RESOURCE_UBERTIP_UPKEEP_INFO` (`min-max`, localized tier label, income percent) or `RESOURCE_UBERTIP_UPKEEP_INFO_WOOD` (separate Gold/Lumber rates) format. If neither split key exists, Open Work Work still appends a fallback legend in the same row shape instead of leaving the player without an explanation of No/Low/High Upkeep. All generated rows come from the active `UpkeepUsage` thresholds, `FoodCeiling`, and the same tier-rate helpers used by `G_RecomputePlayerUpkeep()`; an unbounded final tier is shown with `N+ Food` rather than silently omitted. The `_WOOD` shape is selected when gameplay data actually taxes lumber. Thus `war3mapMisc.txt` threshold/tax overrides and generated upkeep legend rows share one source of truth.

The console layer always serializes the ordinary `FT_TOOLTIPTEXT` presentation frame because resource help must work even when no unit is selected and no command-card layer exists. Client layout hover treats any frame with non-empty `uiFrame_t.tooltip` as hoverable without making it clickable. Tooltip selection is generic across frame types, while drawing is restricted to the layer/window that owns the hovered frame so the same tooltip is not painted once per HUD layer.

The generic passive-hover contract and ownership rules are documented in [UI authoring](../../ui-authoring.md).

The JASS rawcode natives `GetFoodMade(unitId)` and `GetFoodUsed(unitId)` read generic `UnitBalance` object data. Unit-instance `GetUnitFoodMade` / `GetUnitFoodUsed` continue to expose the unit type's configured values; the internal `edict.food` fields are bookkeeping, not a new JASS handle contract.

## Known Gaps

- Queue cancellation now covers ordinary trained-unit entries and producer death/removal. Research/upgrade queues and altar-specific Hero revival are separate production systems and still need their own cancellation/cost lifecycles.
- Food-block feedback now resolves `Nofood`/`Maxsupply` through `Units\CommandStrings.txt` and the active race skin, using the dedicated replacing command-error HUD layer without entering Message Log history.
- `G_PlayerStateSlot` maps states 0 through 15 to `ps.stats` and state 16 directly to `WC3_PLAYER_SCORE_LUMBER_TOTAL`
  for JASS reads, writes and trigger limits. Only gold needs a second increment in `ps.stats`. Slot 16 carries the HUD clock.
- Retail clamps a `FoodCeiling` read from Misc data to 1..999 and reads ten entries of each upkeep list whenever the key exists (missing entries become 0). Open Work Work takes the Misc values as written: a `FoodCeiling=0` still means no limit, and a short list keeps its length.
- `war3map.w3u` unit-object overrides remain subject to the existing normalized object-data merge limitations documented elsewhere.
- Classic data sets that embed multiple numeric tier ranges directly inside `RESOURCE_UBERTIP_UPKEEP` remain authored text. Data sets without an embedded table get generated rows from the active upkeep constants, using split `RESOURCE_UBERTIP_UPKEEP_INFO[_WOOD]` strings when available and a compact fallback row format otherwise.

## Verification

The focused engine tests are:

```sh
make test-wc3-engine WC3_PATTERN='wc3_food.*'
make test-wc3-engine WC3_PATTERN='wc3_upkeep_defaults.*'
make test-wc3-engine WC3_PATTERN='wc3_building.*'
make test-wc3-engine WC3_PATTERN='wc3_movement.trained_unit_*'
make test-wc3-engine WC3_PATTERN='wc3_combat.hero_revive'
```

Also run the existing gold/lumber movement tests because upkeep is applied at their deposit boundary:

```sh
make test-wc3-engine WC3_PATTERN='wc3_movement.gold_*'
make test-wc3-engine WC3_PATTERN='wc3_movement.lumber_*'
```

Manual HUD verification should also cover hovering all four resource values with no unit selected, then with a command card visible, to confirm exactly one tooltip backdrop is drawn and moving onto a command button transfers tooltip ownership cleanly. Confirm the Gold/Lumber/Food headings contain the current amounts and continue changing after the HUD layout was first sent, and that the Upkeep heading contains the current Gold income rate. Verify both upkeep-data shapes: an archive exposing `RESOURCE_UBERTIP_UPKEEP_INFO` should use the authored row format, while an archive with only a prose `RESOURCE_UBERTIP_UPKEEP` body should still receive the generated No/Low/High tier legend. Also verify an archive/language with the `UPKEEP_*` global strings so the upkeep label is externalized rather than falling back to English.

These commands are verification guidance only; do not replace the test fixture archives with local Warcraft data.
