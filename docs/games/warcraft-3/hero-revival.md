# Hero revival

Open Work Work models Altar-style Hero revival as production of an existing Hero
entity, not as training a replacement unit. A Tavern brings the same entity back at
once for a higher price ([Tavern awakening](#tavern-awakening)).

## Capability

Revival capability is data-driven from the unit profile `Revive` (`urev`)
field. Any building whose normalized profile has a non-zero `Revive` value can
offer eligible dead Heroes owned by the same player. No Altar rawcode is
special-cased. A map can make any building a revive building: World Editor stores
the bool as an int (`urev=1` in `war3map.w3u`), which `ApplyMapObjectTypedField`
(`g_metadata.c`) turns into the text `"1"` the txt files hold
([object data the game skips](custom-map-compatibility.md#object-data-the-game-skips)).
Footmen Frenzy 9.0 AI does this to its Barracks and their upgrades.

## Hero death state

Heroes keep their authoritative edict after death. When the death animation
finishes, `DissipateTime` is used for the Hero corpse/dissipation timer. At the
end of that timer the Hero is hidden and marked `revival.awaiting` instead of
being freed. While the `Dissipate` presentation runs, its temporary render alpha
falls linearly from fully opaque to transparent across `DissipateTime`. This
multiplies the Hero's authored/JASS vertex alpha only in the client datagram; it
does not mutate persistent `vertex_color` state. The dissipating Hero is drawn
additive, as 1.29.2 does ([ghost draw](ghost-draw.md)). `EVENT_PLAYER_HERO_REVIVABLE`
and `EVENT_UNIT_HERO_REVIVABLE` are published at the final transition.

A dead Hero remains counted by `G_GetPlayerTechCountValue()`. This preserves
Hero/techtree limits while the Hero is dead. The same edict is not interactable as a
living unit during this period: `unit_die()` clears its selection mask and sets
`EF_NOT_SELECTABLE`, and `G_ReviveHero()` clears that flag when the Hero returns to its
living stand state. The shared death-animation, selection, and corpse-ordering contract is
documented in [WC3 Economy And Unit Presentation](economy-and-unit-presentation.md#unit-death-and-corpse-interaction).

## Command card and identity

A `Revive=true` building enumerates eligible dead Hero *instances*. Each button
uses the Hero unit's art and carries a `revive:<entity-number>` server command,
so multiple Heroes of the same type remain distinct. Queueing one Hero sets its
`reviving` flag immediately, which removes it from every other eligible
building's command card.

The art is the Hero's profile `Art` (`G_BuildHeroReturnButton`, `hud_unit.c`), the
field its train button reads, so a map's custom Hero gets the art it copied from its
base unit; a Hero with no Art gets no button, and stderr says so. The button's number
box holds the Hero's level.

Each dead Hero keeps one [slot](command-card-layout.md#a-dead-heros-cell), which names
its cell on every Altar and Tavern. The revive buttons take their cells after a
building's research and training and before its upgrades, its abilities and, usually,
Set Rally Point ([card order](command-card-layout.md#card-order)). A full card so drops
an ability or the rally point and keeps the Heroes, as in 1.29.2. They used to come last
and got no cell on Footmen Frenzy's Barracks, whose own buttons fill the card (#3239).

## Cost and time

The implementation reads the authoritative Misc gameplay constants:

```text
ReviveBaseFactor
ReviveLevelFactor
ReviveBaseLumberFactor
ReviveLumberLevelFactor
ReviveMaxFactor
ReviveTimeFactor
ReviveMaxTimeFactor
```

Gold uses the Hero's `goldCost`; lumber independently uses `lumberCost`. Cost
factors grow by Hero level and are capped by `ReviveMaxFactor`. Revival time is
the Hero's normal `buildTime * level * ReviveTimeFactor`, capped by
`ReviveMaxTimeFactor`. At an Altar, round each level-scaled price and duration
down to a multiple of five before the absolute caps. A positive duration below
five seconds takes one second. Apply the player's time handicap after that.

Run `python3 tools/oww.py parity tools/parity/probes/revive-levels.j --record --timeout 210`.
Four Paladins die at 1 s. At 10 s, after dissipation, each has its own Altar
and enough food. Each order reserves 5 food and costs no lumber. Both 1.29.2
runs gave these finish events on the map clock (#1808, #2067).

| Level | Gold | Retail finish (s) | Native finish (s) |
|---|---:|---:|---:|
| 1 | 170 | 45.003 | 45.000 |
| 2 | 210 | 80.004 | 80.000 |
| 5 | 340 | 120.002 | 120.000 |
| 10 | 550 | 120.002 | 120.000 |

With levels 1–4 and `ReviveTimeFactor=0.14`, the 55 s Paladin took 5, 15, 20
and 30 s. Rounding before multiplying by level would give 5, 10, 15 and 20.
With `ReviveTimeFactor=0.04` the times were 1, 1, 5 and 5 s. Gold and lumber
caps of 183 and 28 stayed exact in that control.

`ai_train_build` skips the order frame and uses `G_ProductionDue` to absorb
float accumulation error. The two errors used to cancel at 110 s. A Hero
already exists when queued, so its spawn time cannot date the order.
`level.revival_starts` tracks all orders in the current frame outside the
save. The Hero's saved `revival.progress` still counts elapsed seconds.

A [hero token](hero-tokens.md) pays for training or hiring a Hero, never for
reviving one.

Gold and lumber are charged when the Hero is inserted into the producer's
existing linked production queue. The Hero itself is the queue identity; a
separate `revival.queue_next` pointer avoids reusing its normal `build` field.
`revival.producer` identifies the queue that owns the Hero, while
`revival.player` records the player actually charged so cancellation cannot
refund a later owner after either entity changes ownership.

## Completion and cancellation

Only the queue head progresses. On completion the normal deterministic producer
exit search (`SP_FindUnitExitPosition`) finds a legal point beside the Altar,
then `G_ReviveHero()` restores the same Hero object. The scripted revive helper
also clears hidden/revival state and applies both mana terms:

```text
max mana * HeroReviveManaFactor
+ initial mana * HeroReviveManaStart
```

`G_ReviveHero()` returns false unless the edict is an in-use, dead Hero outside
Soul Trap; it returns true after restoring the Hero. JASS `ReviveHero` and
`ReviveHeroLoc` return that result, so a living Hero or ordinary unit is not
reported as revived. Orc08's `Trig_Grom_Dead` can therefore revive Grom from
its actual Player 1 death event when the Soul Gem was not used.

After a successful scripted revival, the player’s `EVENT_PLAYER_HERO_REVIVE_FINISH` listener runs before
the native returns. `GetRevivingUnit()` identifies the same live Hero. A refused attempt emits nothing.
The Altar and Tavern publish their own events outside the script wrappers.

The finish event is published after the Hero is alive and positioned. An active
revival exposes the existing command-card Cancel action; cancellation refunds
`Misc.ReviveRefundRate` (1.0 in 1.29.2, so all of it) of the gold/lumber charged, rounded down per resource
([Cancel refund rates](building-construction/cancel-refund-rates.md)), clears `reviving`, and leaves the Hero awaiting
revival. Destroying a producer cancels/refunds all Hero revivals in its mixed
production chain and then cancels ordinary trainees. Removing a queued Hero,
scripted revival, and ownership transfer detach it through the same cancellation
path before the edict or owner state changes.

## Tavern awakening

Awaken (`Aawa`, "Revive Hero Instantly") is the Tavern's revival: `Units\UnitAbilities.slk` gives `ntav`
`Ane2,Avul,Aawa`. It lives in `games/warcraft-3/game/skills/s_awaken.c` and differs from the Altar in three ways:
it is bought, not queued; it has its own price; the Hero returns weaker. No building rawcode is special-cased: any
building the shop card serves that carries `Aawa` offers it.

| What | Altar (`Revive=1`) | Tavern (`Aawa`) |
| --- | --- | --- |
| Command button | `revive:<entity>`, the Hero's `Revivetip` | `awaken:<entity>`, the Hero's `Awakentip` |
| Price factors | `ReviveBaseFactor`, `ReviveLevelFactor`, `ReviveBaseLumberFactor`, `ReviveLumberLevelFactor`, `ReviveMaxFactor` | `AwakenBaseFactor`, `AwakenLevelFactor`, `AwakenBaseLumberFactor`, `AwakenLumberLevelFactor`, `AwakenMaxFactor` |
| Price caps | `HeroMaxReviveCostGold`, `HeroMaxReviveCostLumber`, `HeroMaxReviveTime` | `HeroMaxAwakenCostGold`, `HeroMaxAwakenCostLumber` |
| Time | `ReviveTimeFactor`, `ReviveMaxTimeFactor` | none: alive in the same frame |
| Returning life and mana | `HeroReviveLifeFactor`, `HeroReviveManaFactor`, `HeroReviveManaStart` | `HeroAwakenLifeFactor`, `HeroAwakenManaFactor`, `HeroAwakenManaStart` |

Both prices come from one helper, `HeroReviveValues` in `s_train.c`, indexed by `heroReturn_t`
(`HERO_RETURN_REVIVE`, `HERO_RETURN_AWAKEN`): `cost * (base + perLevel * (level - 1))`, the factor held at the
maximum factor, as the comment block above `ReviveBaseFactor` in `Units\MiscGame.txt` gives it. The Awaken price is
then held at the two `HeroMaxAwakenCost*` keys. With 1.29.2's values (`.80`, `.20` for gold and for lumber, `8.0`,
`1400`, `350`) a level 5 Paladin (425 gold, 100 lumber) costs `425 * 1.6 = 680` gold and `160` lumber; the Altar
asks `425 * 0.8 = 340` gold and no lumber. A missing Awaken key is logged (`Hero revival: missing Misc.<key>`) and
the Hero is not offered. `G_ReviveHeroAs(hero, x, y, kind)` restores the same edict as `G_ReviveHero` with the
life and mana keys of its kind: 1.29.2's `HeroAwakenLifeFactor=0.5`, `HeroAwakenManaStart=0` and
`HeroAwakenManaFactor=0.0` give half life and no mana.

The Altar's price and time are then held at its absolute caps, "// Max revival cost of a hero" in
`Units\MiscGame.txt` (World Editor: "Hero Maximum Revive Cost - Gold / Lumber / Time"): `HeroMaxReviveCostGold=700`,
`HeroMaxReviveCostLumber=0`, `HeroMaxReviveTime=150` seconds. No stock Hero reaches them (a level 10 Paladin costs
550 gold and takes 110 seconds), but a map's dearer or slower Hero does: one of 900 gold and 100 seconds at level 10
is charged 700 instead of 1170 and revives in 150 seconds instead of 200. Unlike the Awaken caps, data without these
keys gets the 1.29.2 values (`HeroReviveCap`), not an unpriced Hero. Choices the data does not settle:

- **The lumber cap is literal**, as the Awaken caps are: 1.29.2's 0 holds a revival's lumber at none, which its zero
  lumber factors give anyway. A map that raises `ReviveBaseLumberFactor` must raise `HeroMaxReviveCostLumber` too.
- **The time cap applies before the owner's handicap** (`SetPlayerHandicapReviveTime`), as `ReviveMaxTimeFactor` does.

Tests: `wc3_refund_rates.*` (`t_refund_rates.c`).

`G_GetAwakenButtons` adds one button per offered Hero to the shop card, after the merchandise
(`G_GetShopButtons`); the client's `button awaken:<entity>` reaches `G_AwakenHero` before the control gate in
`CLIENTCOMMAND(Button)`, because the Tavern is not the player's. `G_AwakenHero` checks everything again, finds the
Hero a place with the producer exit search (`SP_FindUnitExitPosition`), revives it, takes the gold and lumber, and
plays `Aawa`'s `Targetart` (`Units\CommonAbilityFunc.txt`) on it. Nothing is queued, so nothing can be cancelled or
refunded, and no save state was added. `UI_FormatTooltipLevel` prices a `revive:` or `awaken:` button through
`G_HeroReturnCommandCost`, so both cards now show the gold and lumber in the tooltip.

Which Heroes are offered, and to whom (`G_HeroCanBeAwakenedAt`): a Hero of the asking player that is dead, has
finished dissipating (`revival.awaiting`) and is not in an Altar's queue.

Choices the data does not settle:

- **A customer is required**, as for hiring: a unit of the player inside `Ane2`'s radius
  (`G_FindUnitShopPatron`). Without one the button is greyed with "No eligible purchaser is nearby." Whether retail
  asks for one is not in the data; the Tavern's whole card is a neutral-building card, so it follows the card's rule.
- **A Hero an Altar is reviving is not offered.** Queueing at an Altar already takes the Hero off every other
  Altar's card; the Tavern follows that rule. Cancel the Altar's revival (a full refund at the stock
  `ReviveRefundRate`) to awaken instead.
- **Events:** `EVENT_PLAYER_HERO_REVIVE_START` and `..._FINISH` (and the unit forms) are both published, the
  Tavern as source, with the Hero already alive, so a script that counts revivals in progress stays balanced. No
  sale event is published: no unit is sold.
- **A cap of 0 means free**, read as written ("Max awaken (tavern) cost of a hero").

Not done: a building that carries `Aawa` but sells no units: the customer rule is the unit shop's, so such a
building offers nothing.

Tests: `games/warcraft-3/game/tests/t_tavern_awaken.c` (`tools/oww.py test wc3-engine 'wc3_tavern_awaken.*'`).

## Revive and awaken orders

Map scripts and AI scripts bring a Hero back through orders, which 1.29.2 answers so
(`tools/parity/probes/revive-food.j`, issue #692):

| Order | 1.29.2 and here |
|---|---|
| `IssueTargetOrderById(altar, 852039, hero)`, `revive` | true: queued, charged and `EVENT_PLAYER_HERO_REVIVE_START` fired as by the button (`G_QueueHeroRevive`, from `G_IssueUnitTargetOrder`) |
| `IssueNeutralTargetOrderById(player, tavern, 852466, hero)`, `awaken` | true: the Hero stands at once, through a customer of the player in range (`G_AwakenHero`, from `NeutralTargetOrder` in `api_player.h`) |
| `IssueImmediateOrderById(altar, 'Hpal' or 852039)`, `IssueNeutralImmediateOrderById(player, tavern, 852466)` | false |

Both are refused without food for the Hero ([Food](#food)). Both used to be refused. The neutral native's third
argument, named `unitId` in common.j, sits in the order-id column of `api_rawcode.h`: the VM byte-swapped 852466 as a
rawcode before, and a unit rawcode still converts there.

Tests: `tools/oww.py test wc3-engine 'wc3_revive_orders.*'`; the table's checker is `tests/test_jass_rawcodes.py`
(`ORDER_SLOTS`).

## Food

A dead Hero holds no food (`unit_die` clears it). Bringing it back needs the Hero's `fused` free, measured in 1.29.2
with `tools/parity/probes/revive-food.j` (Paladin, 5 food, a Town Hall's 12):

| At | Altar revive | Tavern awaken | `ReviveHero` (trigger action) |
| --- | --- | --- | --- |
| 12 of 12 | refused, nothing charged, no queue | refused, nothing charged | the Hero stands: 17 of 12 |
| 6 of 12 | queued: food 11 at once, 170 gold | the Hero stands: 11 of 12 | |

- **The Altar takes the food as the revival queues**, not when the Hero stands: `G_QueueHeroRevive` reserves it
  with `G_ReserveTrainingFood`, as a trained unit's queue entry does, and shows the training's food error
  (`G_FoodCommandErrorKey`). `G_CancelHeroRevive` gives it back with the gold; completion's `G_ActivateUnitFood`
  finds it already taken.
- **The Tavern checks** `G_PlayerHasFoodFor` in `G_AwakenHero`, and greys its button with "Not enough food.", as a
  hire does.
- **A Hero set to use no food** (`SetUnitUseFood` false before it died) is refused at the cap all the same: 1.29.2
  checks the type's food.
- `ReviveHero` and the other script revivals (`G_ReviveHero`) check nothing and may go over the cap.

Tests: `games/warcraft-3/game/tests/t_revive_food.c` (`tools/oww.py test wc3-engine 'wc3_revive_food.*'`).

## Computer players

A computer player's script has no revive call. Its request for a Hero type (`SetProduce`) of which the player owns a
dead Hero is the revival: `G_BotProduce` passes that Hero to `G_QueueHeroRevive` at one of the player's finished
Altars, so price, queue and refund are the ones above, and no second Hero of the type is trained while the first
waits. It never awakens a Hero at a Tavern, as 1.29.2's computers do not (measured: a computer without an Altar left
its Paladin dead beside a Tavern in its base for 324 s with 2000 gold and more). See [Hero Revival And New Heroes](player-ai.md#hero-revival-and-new-heroes) for the retail evidence and the
counts the scripts read.

## Remaining gaps

- Exact proper-Hero-name formatting is not yet represented by the current command-button wire format.
- `gameCommandButton_t` has no cost fields: the tooltip's gold and lumber are formatted from the button's command
  (`G_HeroReturnCommandCost`), as for every other command button.
- Altar Rally is applied after revive-finish events through the shared producer `G_ApplyRallyOrder`; see [rally-points.md](rally-points.md).
