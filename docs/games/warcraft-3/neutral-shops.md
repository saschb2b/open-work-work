# Warcraft III Neutral Shops And Mercenary Camps

## Contract

Open Work Work's neutral-shop path is data-driven from unit/item tables rather than shop-specific rawcodes. A live unit with a non-empty
`UnitProfile.sellItems` (`Sellitems` / `usei`) or `UnitProfile.makeItems` (`Makeitems` / `umki`) is an item shop; a live unit with a non-empty `UnitProfile.sellUnits` (`Sellunits` /
`useu`) is a unit shop. Neutral Passive shops are public; owned/racial shops require ordinary `G_UnitCanControl()` authority or mutual `ALLIANCE_PASSIVE` on a shop that serves customers (`Aneu`, `Ane2` or `Aall`, `G_ShopServesCustomers`), with item tech requirements evaluated against the shop owner's tech tree. Shops under construction and uprooted Ancients of Wonders are unusable until completed and rooted. Enemy
shops are not made usable merely because they carry merchandise. A Neutral
Passive shop remains a neutral world selection: this does **not** grant the selecting player ordinary `G_UnitCanControl()` authority
over the building.

The supported purchase flows are:

```text
selected neutral item shop
    -> resolve nearby inventory patron for local player
    -> build item buttons from Sellitems
    -> validate stock/resources/inventory
    -> SP_SpawnAtLocation(item)
    -> G_PickupItem(patron, item)

selected neutral unit shop
    -> resolve nearby Aneu-eligible patron for local player
    -> build unit buttons from Sellunits, including Tavern Heroes
    -> validate stock/resources/food
    -> SP_SpawnAtLocationNoBirth(unit)
    -> find deterministic legal building exit
    -> activate food for the purchasing player
```

`Sellunits` support in this path intentionally excludes Heroes. Taverns share the same object-data field but require separate Hero
availability, tier/limit, and neutral-Hero purchase rules; treating those as ordinary mercenaries would be incorrect.

Pawn/sell-back reuses inventory drag target mode. Dropping a pawnable carried item on an item shop removes the item and refunds
its owner using `Misc.PawnItemRate` once the carrier is within a handoff's reach (`GiveItemRange` plus both radii); from
farther away the carrier walks there first. A script's `UnitDropItemTarget` onto the shop is the same sale.

### Team shops owned by a computer player

Custom maps give each team's shops to a computer player allied with the team and put `Aneu` (or a custom copy of
it) on them, not `Aall`. Battle Tanks AI Evolution: players 10 and 11 own every Fahrzeug Fabrik (tanks, `Sellunits`)
and weapon shop (`Sellitems`), each with `A016`/`A03K`, custom `Aneu` rows with DataA 384/500 and DataB 3. The map
plays in 1.29.2, so retail lets the allies buy there; until this was read, `G_CanUseShop` gave allies only `Aall`
shops and selecting one of these showed an empty command card. An enemy of the owner is still refused: whether
retail serves enemies from a player-owned `Aneu` shop is not measured (`BZ_COMPAT_GUESS`).

**Everyone sees the merchandise** ([#1875](https://github.com/saschb2b/open-work-work/issues/1875)). 1.29.2 lists an
open shop's stock on the card of whoever selects it: `tools/parity/probes/shop-card-owner.j` (Lost Temple) shows the
same twelve cells with counts for Goblin Merchants of `Player(1)` (an enemy), `Player(15)` (an empty slot since 1.29's
24 players, not Neutral Passive) and Neutral Passive, though `GetPlayerAlliance(..., ALLIANCE_PASSIVE)` is false both
ways for the first two. `G_ShopShowsMerchandise` (`units/g_stock.c`, declared in `units/stock.h`) gates the card,
its buttons and its restock refresh; `G_CanUseShop` still gates buying and the patron. The card used to follow
`G_CanUseShop`, so input-hud.j's `Player(15)` merchant had an empty card. A unit under the black mask cannot be
selected in 1.29.2; the probe turns fog and mask off.

**DataB is a flag set.** `UI\UnitEditorData.txt [interactionFlags]` lists bits 0 (Any Unit w/Inventory), 1 (Any
Non-Building) and 2 (Any); retail's own Ane2 row uses 16, also any unit. A unit qualifies through any flag that is
set; a map's 3 (inventory or non-building) was read as one unknown value before, and its `Sellunits` found no buyer.
Whether retail requires every set flag instead of any is not measured; a Hero satisfies both.

`games/warcraft-3/game/tests/t_shop_allied_aneu.c` covers both with the map's values.

## Data Flow

| Behavior | Source |
| --- | --- |
| Item merchandise list | `UnitProfile.sellItems` (`Sellitems` / `usei`) and `UnitProfile.makeItems` (`Makeitems` / `umki`) |
| Unit merchandise list | `UnitProfile.sellUnits` (`Sellunits` / `useu`), including Tavern Heroes |
| Shop item-slot capacity for run-time stock | `SetAllItemTypeSlots` / `SetItemTypeSlots`, stored in `edict.stock.item_slots` |
| Shop unit-slot capacity for run-time stock | `SetAllUnitTypeSlots` / `SetUnitTypeSlots`, stored in `edict.stock.unit_slots` |
| Item gold/lumber price | `ItemData.goldcost`, `ItemData.lumbercost` |
| Unit gold/lumber/food price | `UnitBalance.goldCost`, `lumberCost`, `foodUsed` |
| Item maximum / replenish / start | `ItemData.stockMax`, `stockRegen`, `stockStart` |
| Unit maximum / replenish / start | `UnitBalance.stockMax`, `stockRegen`, `stockStart` |
| Pawn permission | `Apit` marker on the shop plus `ItemData.pawnable` |
| Pawn refund factor | `Misc.PawnItemRate` |
| Pawn range | the walk ends at `Misc.GiveItemRange` (150) plus both collision radii; the sale itself checks `Misc.PawnItemRange` (300) plus both |
| Neutral-shop activation range | Aneu/Aall `DataA`; 450 world-unit fallback for minimal/custom data |

A zero `stockStart` begins at `stockMax`. For `Sellitems`, a positive start delay begins at zero stock; the first copy becomes available when the delay expires, and further copies replenish every `stockRegen` until `stockMax`. Racial `Makeitems` merchandise skips `stockStart` and starts at `stockMax` upon completion so newly built racial shops immediately stock Town Portals and potions. Item and unit runtime stock are separate arrays on the shop
edict and are shared between players, so one player's purchase changes what every player sees.

**When a shop sells and restocks (#1767, #2329).** 1.29.2 was measured with a buyer polling every 0.1 s
(`tools/parity/probes/shop-restock.j`):
- A Goblin Merchant refuses purchases through age 2.0 s and first sells at the 2.1 s poll. The shop's own creation
  time starts this clock (`SHOP_OPEN_DELAY` in `units/stock.h`). A real Circlet click during opening has no error
  overlay. The dimmed button shows one in stock and the Nearby Patron requirement without a cooldown sweep.
  At opening the nearby buyer becomes the patron and their inventory and indicator appear automatically.
- A Tavern and a Mercenary Camp also refused purchases through age 2.0 s and first sold at the 2.1 s poll.
  A Lost Temple object-data control set only `usst=0` on their Pandaren Brewmaster and Forest Troll Berserker wares.
  These are map overrides of wares with positive authored delays.
- A positive `stockStart` is not shifted by that hold: a Mercenary Camp's `nfsp` (`stockStart` 120) sold at 120.1 s.
- A stock timer matures after its moment, not at it. Dust of Appearance (`stockRegen` 60) sold again 60.1 s after each
  sale; this matches a retail timer started at the sale firing after a script timer that was already due at the same moment.
- A restock counts from the sale, not from game-start beats.

Unit merchandise balance values resolve through the map-local `war3map.w3u` `UnitBalance` overlay before stock is initialized. This
includes `usma` (Stock Maximum), `usrg` (Stock Replenish Interval), `usst` (Stock Start Delay), and ordinary balance fields such as
unit cost/food when the map modifies them. Original-unit edits are also the inheritance source for custom unit IDs.

Item merchandise values use the matching map-local `war3map.w3t` `ItemData` overlay. `isto` (Stock Maximum), `istr` (Stock
Replenish Interval), `isst` (Stock Start Delay), price/model and other registered ItemData fields therefore override the base SLK row
before merchant stock is initialized. Original-item edits are the inheritance source for custom item IDs.

Stock updates are lazy: command-card queries and purchase attempts advance expired timers. No per-frame shop thinker is needed. The
stock fields are inline numeric `edict_t` state and are represented by `stock_fields` in `g_save.c`; save format 29 preserves item and
unit counts, each entry's effective maximum, plus absolute restock deadlines, while `level.stock` preserves the global item/unit slot
defaults. No `F_EDICT` pointer fixups are required.

## Patron Selection

Warsmash's `CAbilityNeutralBuilding` retains one selected interaction unit per player and periodically reacquires it. Open Work Work's
current implementation resolves the patron deterministically when UI/purchase state is requested and attaches the authored Aneu target
arrow above the focused shop's eligible patron. The effect is removed or retargeted when the focused shop/patron changes. It reads Aneu/Aall `DataA` for
activation radius and `DataB` for the authored interaction type (inventory unit, non-building, or any unit), then chooses the nearest
eligible living **unit the local player can control**, including units with explicit shared-control authority, with entity number as a stable tie-break. Item shops without Aneu/Aall preserve their older
inventory-carrier rule; `Sellunits` has no safe interaction fallback and therefore requires valid Aneu/Aall `DataB` data.

### How far a shop serves

`DataA` is measured from the middle of the shop to the edge of the unit (`G_ShopPatronInRange`). In 1.29.2 an Arcane Vault
(`DataA` 600) sold to Paladins (collision 32) who stood 580, 600, 610, 625 and 630 from its middle and not to those at 634,
640 and farther (`tools/parity/probes/shop-reach.j`, a computer's Heroes who
[buy by themselves](ai-item-rules.md#what-a-hero-buys)). The program agrees: the shop watches a circle of `DataA` round its own
place (0xb42cdc). Ours added the size of the building, so an Arcane Vault served 144 farther and a Goblin Merchant likewise.

Item purchase still requires inventory capacity even when Aneu is more permissive, except for items used up when acquired: a
tome, rune or ability-less quest powerup (`G_ItemTypeUsedOnAcquire`, the same rule as world pickup, asked by item type because
the item does not exist yet) can be bought with a full inventory, and `G_PickupItem` uses it at once. Unit purchase does not incorrectly require an
inventory. The selected item shop's inventory panel borrows the resolved inventory patron's display while the shop remains the selected
world entity.

On Lost Temple (TFT 1.29.2, 1024×768), select an open Goblin Merchant, create a Paladin 224 units away,
give him six Circlets of Nobility, then move him out of range. The cover gives way to empty slots, then six
icons, then the cover again without reselection. The command card and inventory are separate layers.
`G_UpdateShopPatronEffect` compares the resolved buyer and spawn time per view on the existing patron poll.
The explicit Select User choice is stored separately. `G_RefreshInventoryUI` marks every view borrowing the
carrier's bags so a pickup also updates the panel when the buyer stays the same.

The neutral interaction ability's `DataC1` exposes the authored `Anei` Select User command. Selecting it leaves the
shop selected and asks for a controlled, eligible unit in its interaction radius. A refused target leaves the cursor
in targeting mode. The owning machine's live view keeps a valid explicit choice for the arrow, card, and purchase
checks. Two machines sharing one player can choose different patrons and still spend from that player's shared balance.
A selection or map change clears the live choice, and loading starts with fresh views.

In the 1.29.2 Merchant control for #2053, moving the chosen Archmage outside the activation radius cleared the
marker and blocked purchases with no charge despite the Paladin remaining nearby. Returning the Archmage made the
automatic Paladin the purchaser again. Other reacquisition sequences while that unit remains outside the radius
are unmeasured.

## Command Card And Purchase

`Get_Commands_f()` has a narrow neutral-shop exception to its normal control gate. `G_GetShopButtons()` combines authored `Sellitems`
and `Makeitems` plus supported `Sellunits` entries into the 12-slot command card, each at its `Buttonpos`
([a shop's card](command-card-layout.md#a-shops-card)). Item art/text/cost formatting continues to use ItemFunc/ItemStrings
and `ItemData`; unit art/text/cost formatting reuses the normal unit command-button path and `UnitBalance`.

Finite item and unit stock shows its count in the [count box](unit-shortcuts.md#count-box), even when it is zero. At an
eligible Goblin Merchant, Mercenary Camp, or Tavern, depleted finite-stock wares sit under their restock sweep while
remaining clickable so clicks/hotkeys report `"Out of stock."`. In-stock items, sold units, and Tavern Awaken buttons
stay lit and clickable when the buyer lacks gold, lumber, food, or inventory space, so the order handler reports the
specific refusal and plays the race cue. Without an eligible patron, item, unit, and Awaken buttons disable with the
localized `REQUIRESTOOLTIP` / `REQUIRESNEARPATRON` (`Requires: - Nearby Patron`) block and suppress the price line while
keeping stock badges visible. Locked items and Tavern Heroes remain disabled and inert.

[How an open shop looks](shop-looks.md) has the measured icon, count, sweep and tooltip of each state. It also says why
the customer's items beside an open shop are there to look at only.

### Live patron refresh and unaffordable unit buttons (Measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`#2807`, `#2812`) with a 1024×768 fullscreen probe map carrying Mercenary Camps (`nmer`,
`Ane2` with `DataC1=0`, `nftb` at `usst=0`, `nfsp` at `usst=120`), a Tavern (`ntav`, `Ane2,Avul,Aawa`, `Nalc` at `usst=0`
with a dissipated dead Paladin), and a custom Goblin Merchant copy (`n000`, `Ane2,Avul,Apit` without Select Hero):

- **Live command-card refresh without reselection (`#2807`).** Walking a Hero into or out of activation range while a
  shop stays selected immediately enables or disables merchandise and Tavern Awaken buttons and switches tooltips between
  `Requires: - Nearby Patron` and costs, even when the shop carries no `Select Hero`/`Select Unit` command (`Ane2`,
  `DataC1=0`). Multi-selecting two Mercenary Camps and moving a Hero into range of only the non-main peer likewise
  enables the command card immediately without reselecting. `G_UpdateShopPatronEffect` (`units/g_stock.c`) tracks
  per-subgroup `item_patron_mask` and `unit_patron_mask` bits on `shopView_t` alongside `can_select_user` so entering,
  leaving, dying/reviving, or changing owner immediately calls `G_InvalidateCommands`.
- **Unaffordable and finite 0-stock sold units stay clickable (`#2812`).** At an eligible Mercenary Camp, `nftb` stays
  lit and clickable with low gold (50), low lumber (0), or low food (5/0), displaying `"Not enough gold."`, `"Not enough
  lumber."`, and `"Build more Farms to continue unit production."` on click. Restocking `nfsp` (0 of finite stock) shows
  its enabled icon under the restock sweep with a `0` badge, stays clickable and displays `"Out of stock"`. Tavern Awaken (`Aawa`)
  likewise stays lit and clickable at 0 gold/lumber (displaying `"Not enough gold."`) and disables with `Requires: - Nearby
  Patron` when no patron is nearby. As a negative control, a tier/Altar-locked Tavern Hero (`Nalc`) remains dimmed and
  ignores clicks. `G_GetShopUnitButtons` (`units/g_stock.c`) and `G_GetAwakenButtons` (`skills/s_awaken.c`) share
  `G_ShopPatronRequirement` and leave resource/food/finite-stock refusals to `G_ShopPurchaseUnitEx` and `G_AwakenHero`.

A shop button click is handled before the ordinary `G_UnitCanControl()` check. The authoritative path first verifies that the selected
shop actually carries the raw object ID, then dispatches to item or unit purchase. Item purchase revalidates patron, stock, inventory
space (not needed for powerups), gold and lumber. Unit purchase revalidates patron, stock, gold, lumber and food before spawning anything.

Merchandise uses the unit profile's `Sellitems` and `Makeitems` lists, including bot shopping. Outside Neutral Passive shops, each item's `ItemFunc.txt` `Requires` list is checked against the shop's owner when building its button, when selecting bot purchases, and again at purchase. A requirement category with `DependencyOr` is satisfied when any listed unit type is present; for example, retail `phea` requires `TWN2`, whose `ItemFunc.txt` `DependencyOr` lists `hkee`, `ostr`, `etoa`, and `unp1`. Moonstone and Lesser Clarity Potion have no such requirement and remain available without a Tree of Ages. Malformed requirement entries are logged and fail closed. These checks are independent from `stockStart`/`stockRegen`: unlocking a tier does not recreate or reset the shop's stock state.

Map-created item stock IDs inherit command-button art lookup from the item ID they were based on. The button command retains the map-created ID so JASS sale triggers can still distinguish the offered choice.

A successful mercenary or Tavern Hero hire is immediate rather than a training queue. The new unit is created directly for the
purchasing player without a Birth presentation, moved to the same deterministic legal producer-exit search used by trained units,
then has food activated. Tavern Heroes receive normal level-one Hero progression and a runtime name selected from their authored
`Propernames` list, using the same selector as altar-trained Heroes. Gold/lumber and shared stock are deducted only after
spawn/placement succeeds. Before spawn, Tavern Hero admission uses the same authored `Requires`, `Requires1`/`Requires2` hall-tier
checks and player-wide three-Hero limit as Altar recruitment. `DependencyOr` aliases such as `TALT`, `TWN2`, and `TWN3` resolve
against the player's completed race buildings. Locked Tavern Heroes remain visible but disabled, and the purchase path rechecks
eligibility. Failures leave resources and stock unchanged. Hero hires do not increment mercenary-hired score. Each rebuild of
the Tavern's buttons runs these tier checks against every unit the player owns. A map whose buildings upgrade into one another
must not make that slow; see [requirement counting](building-construction/melee-visibility.md) for how cyclic `Upgrade` lists are handled.

**A sale moves neither the buyer's camera nor its selection** (1.29.2, measured for #1699 by
`tools/parity/probes/tavern-hire-view.j`). After a Tavern Hero hire, the same hire moved to the start location by its SELL
trigger (Footman Frenzy's `Hero Is Sold`), a Mercenary Camp hire, and a hire while the Tavern itself is selected, the
local player's selection and camera target stay as they were for the 3 s logged. A map that wants the Hero selected or the
camera at the base has to do it in its own trigger. Ours does the same. Three things the probe found on the way:

- Neutral Passive is player 27 in 1.29.2, so a SELL trigger registered for players 0 to 15 never fires for a Tavern or a
  camp; loop to `bj_MAX_PLAYER_SLOTS`, as `TriggerRegisterAnyUnitEventBJ` does.
- A Tavern (`Ane2,Avul,Aawa`) and a camp carry no `Asud`, so `AddUnitToStock` does nothing on them; their Heroes open at
  `stockStart` 135 s, past a 120 s retail run, so the probe imports a `war3map.w3u` that sets `usst` to 0.
- 1.29.2 runs a unit sale's SELL triggers, actions included, inside `IssueNeutralImmediateOrderById` (and
  `IssueImmediateOrderById` on an owned shop): the trigger's row comes before the row logging the order's result. Ours
  does too (#1774): `G_ShopSell` drains the queue with `G_RunEventsNow` after a sale, so a script reads the sold unit
  where its trigger put it. An item sale's `SELL_ITEM` triggers and a sale clicked in the UI still run on the frame's
  event pass; their timing is not measured. Test: `t_sell_trigger_inside.c`.
- A sold unit leaves the shop on the training exit rule ([where a trained or sold unit leaves](unit-exit-spot.md)).
  To isolate #1775, log the Footman's position in `Tv_View` with the stock delay import above.
  Pause the Footman immediately after creation and all three Tavern exits match at x = 1296, 1392
  and 1392. Leave it free and the approaches already differ 0.3 s after sale a. Retail has moved
  to (1629.728,-1102.354) while the engine still reads (1648,-1104). Move the first hire
  away inside SELL as for b and retail still has that same first step. At 0.5 s it has
  reached x = 1576 instead of 1586. The hire affects the detour around its square during
  the Footman's chase. The buyer now clears the exit row in both games.

### Multi-selected shops (Measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`#2758`) using probe maps with custom player-owned unit shops (`Sellunits` with `Ane2`, with `Asud`, and with neither), stock racial item shops (`hvlt`, `Makeitems`), player-owned Goblin Merchants (`ngme`, `Sellitems`), and real fullscreen 1024×768 XTest command-card clicks plus `ForceUIKey`:

- **All eligible shops in the focused subgroup sell on one click.** Selecting three player-owned unit shops (`Sellunits`, with or without `Ane2`/`Asud`) or three item shops (`Makeitems`/`Sellitems`) and clicking a merchandise button once buys one unit or item from each eligible shop in selection order.
- **Mixed shop types stay scoped to the focused subgroup.** Selecting two `n005` and two `n002` shops that both sell the same unit, with `n005` focused, sells only from the two `n005` shops.
- **Partial stock and partial patron range stay clickable.** When the main selected shop has zero stock or no nearby patron while peers in the focused subgroup still have stock and a patron, retail keeps the button enabled, displays `max(stock)` across the subgroup (verified `2` for stocks `0, 1, 2`), and skips the ineligible shop silently on click.
- **Partial resource exhaustion suppresses errors; zero success reports once.** With gold sufficient for one of two stocked shops, one sells and no `"Not enough gold."` overlay appears. When zero shops can buy (`gold=50` with stocks `0, 1, 2`), retail displays `"Not enough gold."` once (preferring the stocked shop's refusal over the empty main shop's `"Out of stock."`).

`units/shop_group.c` (`G_ShopButtonCommand`, `G_ShopSubgroupStock`, `G_ShopSelectedSubgroup`) implements this subgroup dispatch, card aggregation, and restock refresh (`G_UpdateSelectedShopStock`). `games/warcraft-3/game/tests/t_multi_shop_commands.c` covers each case.

### Shop audio (Measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`#2792`) with `tools/oww.py retail --audio` (48 kHz stereo WAV captures with music/ambience muted, camera distance 1000, shop and patron placed on opposite sides of the camera to separate 2D centered audio from 3D shop vs. patron audio, plus `PreloadGenEnd` asset traces across Neutral Passive `ngme`, `nmer`, `ntav`, `nmrk`, `ngad`, `ngol`, player race shops `hvlt`/`ovln`/`eden`/`utom`, allied `hvlt`, and enemy `ngme`):

- **Selecting a Neutral Passive shop or building.** Neutral Passive shops carrying customer/merchandise rules (`ngme`, `nmer`, `ntav`, `nmrk`, `ngad`) speak their authored `UnitAckSounds.slk` `What` line (`MerchantWhat`, `MercenaryWhat`, `CantinaWhat`, `MarketplaceWhat`, `AmmoDumpWhat`) to the selecting player only while that player has an eligible patron in range; without a patron they play 2D `InterfaceClick` (`MouseClick1.wav`). Non-customer Neutral Passive buildings (such as `ngol` Gold Mine) speak `GoldMineWhat` even when isolated. Owned race shops speak their own `What` line (`ArcaneVaultWhat`, `VoodooLoungeWhat`, `AncientOfWonderWhat`, `TombOfRelicsWhat`), while foreign/enemy shops play `InterfaceClick`. Implemented by `G_PlayNeutralBuildingSelectSound` (`units/g_stock.c`).
- **Buying items (ordinary, charged, powerups, full inventory).** Clicking or pressing the hotkey of a shop merchandise button plays one 2D `InterfaceClick` for the buying player, even when buying from multiple selected shops in one click (`shop_group.c`); scripted `IssueNeutralImmediateOrderById` purchases are silent. Retail does **not** play `ItemGet` (`PickUpItem.wav`) on shop item purchases (only on world ground pickups), so `G_ShopPurchaseItemEx` calls `G_PickupItemEx(..., false)`. Powerups/tomes (`tstr`, `gold`) still play their ability `Effectsound` (`PowerupSound`, `ReceiveGold`) as a 3D world sound at the patron's position, including when the patron's inventory is full. Full-inventory ordinary item clicks play `InterfaceClick` plus the race `InventoryFull` refusal cue rather than dropping on the ground.
- **Hiring mercenaries, Tavern Heroes, and Tavern Awaken.** Clicking a `Sellunits` or Tavern `Awaken` button plays one 2D `InterfaceClick`, and the hired/awakened unit plays its `UnitAckSounds.slk` `Ready` voice line (`ForestTrollReady`, `HeroGoblinAlchemistReady`, `HeroArchMageReady`) to the purchasing player only (silent to other players watching the shop; `Awaken.mdx`'s `SNDXAHRV` still plays `ReviveHuman.wav` in 3D). Multi-selected unit shops (`3x nmer` clicked once) play one `InterfaceClick` and one `Ready` voice rather than overlapping N voices (`SHOP_BUY_READY_SOUND` passed only on the first sale in `G_ShopButtonCommand`).
- **Pawning / selling an item.** Pawning plays the shop's `Apit` (or custom `Apit`-based) ability `Effectsound` (`ReceiveGold`, `Abilities\Spells\Items\ResourceItems\ReceiveGold.wav` in both ROC and TFT `CommonAbilityFunc.txt`) as a **3D world sound at the selling carrier's position** (audible to other players viewing the location), unconditionally even when the refund is 0 gold or lumber-only, and never plays `ItemDrop` (`HeroDropItem1.wav`).
- **Refusals.** Out-of-stock, low gold/lumber/food, and full-inventory clicks play one `InterfaceClick` plus the single refusal cue (`InterfaceError`, `NoGold*`, `NoLumber*`, `NoFood*`, `InventoryFull*`) once per subgroup click.

## Tavern Awaken

A shop that carries `Aawa` (the Tavern: `Ane2,Avul,Aawa`) also sells a dead Hero's instant return. `G_GetShopButtons`
appends `G_GetAwakenButtons` after the item and unit merchandise: one `awaken:<entity>` button per dead Hero of the
viewing player, disabled only without a nearby customer (localized `Nearby Patron`), while low gold/lumber/food stays
lit and clickable so `G_AwakenHero` reports the refusal. The click is routed in `CLIENTCOMMAND(Button)` beside
the merchandise, before the control gate, to `G_AwakenHero` (`skills/s_awaken.c`). It uses the unit shop's customer
(`G_FindUnitShopPatron`), no stock, no food check and no hero token, and publishes the Hero's revive events instead of
a sale event. Price, returning life and mana, and the choices retail's data leaves open are in
[Hero revival](hero-revival.md#tavern-awakening).

## JASS Stock Overrides

Warcraft campaign scripts can override neutral item and unit stock at runtime. Open Work Work registers `AddItemToStock`,
`AddItemToAllStock`, `RemoveItemFromStock`, `RemoveItemFromAllStock`, and the corresponding four unit-stock natives. Add natives use
their explicit `currentStock` and `stockMax` immediately, intentionally bypassing an authored `stockStart` delay for that runtime
entry. If current stock is below the supplied maximum, the item's or unit's authored `stockRegen` controls later replenishment.

Per-shop item forms require Warcraft `Asid` (Sell Items Dynamic); unit forms require `Asud` (Sell Units Dynamic). The all-shop forms
apply to currently live sellers carrying the corresponding ability. Runtime-added item/unit types participate in the same shared
command-card, purchase, save/load, and replenishment paths as authored merchandise. Removing stock removes only the merchandise entry;
it does not affect items already purchased or mercenaries already hired. `SetAllItemTypeSlots` / `SetItemTypeSlots` and their unit
counterparts still bound how many runtime entries each shop can carry. They do not shorten the authored lists:
1.29.2 showed all of a Tavern's 12 `Sellunits` and a Goblin Merchant's 12 `Sellitems` under `InitBlizzard`'s 11
slots and after the slots went down to 4 ([a shop's card](command-card-layout.md#a-shops-card)).

## Pawn / Sell Back

`ItemDrag` already owns right-click inventory drag target mode. Its entity callback recognizes neutral item shops and
issues `G_OrderPawnItem`, and so does the `UnitDropItemTarget` native before it tries a handoff. A sale succeeds only when:

- the dragged item is still carried by a local-player-controlled inventory unit;
- the target shop carries the `Apit` purchase-item marker ability;
- the item's effective pawnable flag is true, from `ItemData.pawnable` or `SetItemPawnable`;
- carrier and shop are within `Misc.PawnItemRange` plus collision radii (`G_ShopPawnReach`; 300 in 1.29.2, twice the
  `GiveItemRange` of a handoff between units).

The order's own reach is a handoff's, `GiveItemRange` plus the carrier's collision and the shop's authored `ucol`
(`G_PawnWalkReach`; a building's edict collision is its pathing core, about 190 for a 12x12 shop). 1.29.2 measured it
(`tools/parity/probes/drop-item-pawn.j`, #1715): `UnitDropItemTarget` answered true, and Paladins (collision 32) 306, 400
and 900 from a Goblin Merchant (collision 50) walked in and sold 226 to 231 from its centre, from the south, west, east
and south-west alike. Only a Hero 45 degrees off, which caught on the merchant's footprint corner, sold from 262. The
engine sold at once inside `PawnItemRange` plus radii until then, and the native tried only a handoff and answered false.

From within that reach an aligned carrier sells during the call. From outside it the carrier
takes the sale as an order: it walks toward the shop with the approach move of a unit handoff (`G_PawnItemThink`,
`orders->item_drop` holding the item), checks the first three conditions again every tick (`G_ShopCanPawnItem`) and sells
when the sale think finds the carrier in reach. Any other order
replaces the sale; an item that stopped being pawnable, a shop that died or a blocked path ends it with the item kept. A
carrier that cannot move (`AI_IMMOBILE`) sells only from where it stands. The gold goes to the carrier's owner.

`S_MoveToPawnRange` checks the carrier's footprint along the line to the handoff circle. When that line is
clear, the walker aims at the handoff and still avoids idle units. A blocked line keeps the normal route to
the shop. Routing every walk to the blocked centre sent even the south walker sideways. The walk shares the
point item's first movement update and turn timing. A timer ordering a sale before the entity pass gets no
movement on that frame. In `drop-item-pawn.j` the south and crowded west pawn callbacks moved from 1.40
and 7.60 s to 1.30 and 3.70 s (1.29 and 3.63 s in 1.29.2).

On a clear line, cap the final stride at the first 30 ms movement update that reaches the handoff circle.
Spending the remaining frame there put the west Hero 211 units from the shop and the further south-west
Hero 204 away. The crowded west callback moves to 3.60 s. See `t_pawn_approach.c` and `t_pawn_stop.c`.

For the corner control in #2259, put a Goblin Merchant at player 0's start on Lost Temple and
place Paladins at all four (±216,±216) offsets, facing north. Drop Circlets at 1.00 s.
Retail sold at absolute offsets (185,185) at 1.20 s from the south and 1.29 from the north.
The southern pair now match. The northern pair sell at (183,183) at 1.30 s. The original
north-east shop displaces the south-east start to (144,-176), already inside handoff range.

The Merchant's `12x12Simple.tga` has an 8×8 blocked centre. The Paladin's three-cell
square touches it at (191.75,191.75) and (-191,-155), where aligned carriers sold without
moving. At (-192,192) and (193,-165) they walked. `G_FootprintTouches` tests those cells.
`move_contact_share` caps the stride at the update after contact and the inventory checks
the committed location after avoidance. The original nearer south-west callback now matches
1.20 s at (-185,-185). See `t_pawn_corner.c`.

In `drop-item-pawn.j`, move h2 away before creating h6 and skip h2's order. Both games
start h6 at (-283,-283) and sell at (-184,-184), at 1.53 s in retail and 1.50 here.
With h2 present, h6 starts at (-272,-304). Retail pauses near (-255,-302) and passes
south of h2 along y = -271. A carrier used to plan with zero radius while h2 was still
walking and slide through the occupied rows once it stopped. The carrier now rechecks
the lane behind a moving seller and waits if its next step overlaps the seller's cells.
The detour keeps its first waypoint as the radial handoff point shifts, until the direct
line is clear. See `t_pawn_queue.c`. The second sale moved from 1.90 to 2.10 s against
2.16 in retail. The exact tracks still differ. The six sales h2, h0, h4, h5, h6 and h7
now fall within one 100 ms server tick of retail.

The diagonal stop also occurs alone. Remove neutral hostiles and send one north-facing Paladin at a
time to the same merchant with a Circlet. From offsets (-216,-216) and (-283,-283), retail pays at
(-185.676,-185.051) and (-184.792,-184.596). The Hero stays there after the callback. In a separate
test, face the shop before issuing the order and inspect the inventory during the call. At 45 degrees
the item leaves immediately at distance 232 and stays at 234, just as on the axes. Keep this initial
reach separate from the walking stop when investigating #2259.

1.29.2 exposes `dropitem` while the pawn order is active, including inside the sale callbacks. The order itself
emits no issued-order event. The sale runs player pawn, unit pawn, player drop and unit drop callbacks before
the item leaves its inventory and the bank changes. During pawn, `GetSoldItem` is the carried item,
`GetSellingUnit` is its carrier and `GetBuyingUnit` is the shop. During drop, `GetManipulatedItem` is the same item
with its charges and inventory slot still intact. A callback can sell another item in place and then read its
original event context again. Open Work Work rejects a recursive sale of the item already being sold. 1.29.2
paid it twice in the measured recursive case.
[#2248](https://github.com/saschb2b/open-work-work/issues/2248)

`tools/parity/probes/shop-cardinal.j` places Paladins 210 units from the Lost Temple merchant at 1.00 s.
The aligned sale finishes in the call. From 45, 90 and 180 degrees off, the call returns with `dropitem`
and the pawn event follows at 1.05, 1.11 and 1.17 in 1.29.2. With the four starting facings changed to
11.37, 191.49, 101.6 and 281.8 degrees, only the first sells in the call. This brackets the same
0.2-radian window as a swing. The first movement update after turning into it permits the sale.
The engine dispatches on the containing simulation tick (1.10, 1.20 and 1.20), so callback times,
drawn facing and the order of sales within a tick can still differ. The walk still hands off on entry.

The refund is `floor(authored cost * PawnItemRate)` (scaled by `charges / uses` on charged items) independently for gold and lumber:
1.29.2 paid 87 for a Circlet of Nobility (175) and 16 for a Healing Salve (100) at 1 of 3 charges. The removed item
is not inserted into the shop's authored merchandise or stock. [Upkeep](food-and-upkeep.md#what-upkeep-takes) taxes the
refund (87 of 125 gold for Boots of Speed at Low Upkeep), while the [text](resource-gain-text.md#which-number-it-shows)
that rises from the seller says `+125`. Ours paid it in full and showed nothing until #2139.

A walking sale checks reach again after each movement step. In the Lost Temple probe the old native southern
approach reached 204 units on the 1.45 s sample still carrying its item, then paid at 1.55 s. The 900-unit
west approach now pays at 3.60 s against 3.63 s in retail. [#2259](https://github.com/saschb2b/open-work-work/issues/2259)

Carried items use the localized item profile `Name`, with a map's item name override taking precedence (#2059).
The inventory tooltip shows a gold icon and the shared pawn quote, then the grey `ITEM_PAWN_TOOLTIP` line from
`GlobalStrings.fdf` above the item's description (#2060). The short tooltip retains the gold and hint.
Retail's Claws of Attack +6 and Boots of Speed show
62 and 125 gold on `input-tips.j` stage 5. Items with pawnability turned off keep their title and description.
`SetItemPawnable` refreshes the selected carrier's tooltip when the flag changes.

## Known Gaps

- Open Work Work bounds patron reacquisition to the selected-shop refresh (every 150 ms), rather than running independent
  Aneu acquisition on all neutral shops when the UI is closed.
- A sale is not a Shift-queued order, and a sale made from within range does not interrupt what the carrier was doing; retail's
  behavior for either has not been measured.
- Shared hero availability across separate Taverns and retail-specific duplicate-hero restrictions beyond the configured per-type limits still need validation.
- What a bought powerup does is the item lifecycle's job (`G_PickupItem`); the shop only skips the free-slot check for it.
- Item `Requires` / `DependencyOr` processing currently uses completed unit-type counts; other requirement categories and amount semantics need separate evidence before expanding the contract.

## Verification

`games/warcraft-3/game/tests/t_items.c` covers:

- nearby inventory-unit item-shop patron resolution;
- item purchase cost deduction and authoritative inventory handoff;
- a Hero with a full inventory buys a stock-shaped `tstr` tome (button enabled, gold spent, Strength gained) while an ordinary item
  stays blocked (`wc3_items.full_inventory_hero_buys_tome_but_not_ordinary_item`);
- Ancient of Wonders `Makeitems` merchandise, ItemFunc `Requires` / `DependencyOr` button gating, and authoritative locked-purchase rejection;
- malformed requirement rejection;
- out-of-range item purchase rejection with unchanged resources;
- shared item stock exhaustion and `stockRegen` replenishment;
- runtime `AddItemToStock` current/max overrides, replenishment, removal, and all-shop native registration;
- map-local `war3map.w3t` ItemData stock overrides and custom-item inheritance;
- non-inventory mercenary patron resolution;
- immediate mercenary ownership, resource deduction, and food activation;
- Tavern Hero stock inclusion, tier and three-Hero admission, per-type hero maximum, unit-sale JASS context, disabled requirement presentation, instant Hero spawn/progression and proper-name selection, resource/food deduction, and exclusion from mercenary score;
- unit `stockStart` / `stockRegen` / `stockMax` command availability;
- runtime `AddUnitToStock` current/max overrides, replenishment, removal, and all-shop native registration;
- map-local `war3map.w3u` UnitBalance stock overrides and custom-unit inheritance;
- failed mercenary food validation preserving stock/resources;
- pawnable item removal and `PawnItemRate` refund.

`games/warcraft-3/game/tests/t_item_ranges.c` covers the pawn reach (stock 300 and non-stock values, radii included), the sale
order from outside it (walk, sale on entering the reach, revalidation on the way, replacement by another order, an immobile
carrier), and the drop, give and pickup reaches each reading its own Misc key.

`games/warcraft-3/game/tests/t_multi_shop_commands.c` covers multi-selected `Sellunits` and `Makeitems`/`Sellitems` shops (focused subgroup scoping, partial stock/patron availability, `max(stock)` badge, partial vs. zero resource/inventory error handling, and non-main peer restock refresh).

`games/warcraft-3/game/tests/t_shop_command_buttons.c` covers live patron-transition command-card refreshes (single and multi-selected shops without `Select Hero`/`Select Unit`, patron movement, death/revival, and ownership changes) plus clickable unaffordable/finite-0-stock unit-shop and Tavern Awaken buttons, localized `Nearby Patron` tooltips, and disabled tier-locked Tavern Heroes.

`games/warcraft-3/game/tests/t_shop_sound_feedback.c` covers Neutral Passive shop/building selection greetings (with vs. without patron, mobile shops, owned vs. enemy controls), shop item purchase `InterfaceClick` without spurious `ItemGet`, powerup 3D `Effectsound`, world pickup `ItemGet`, mercenary/Tavern Hero/Awaken owner-only `Ready` sounds, 3D carrier-positioned `Apit` pawn `ReceiveGold` (including 0-gold and custom `Apit` overrides), and multi-selected shop non-spam guarantees.

`games/warcraft-3/game/tests/t_bot.c` also verifies that Hero item policy buys unlocked merchandise from `Makeitems` and skips a
higher-priority item whose `Requires` gate is unsatisfied. `games/warcraft-3/game/tests/t_game.c` additionally round-trips both item and
unit shop stock/timer state through the save schema. The
test fixture's `spro`, `moon`, `plcl`, `phea`, `oven`, and `nmer` rows carry explicit price/food/stock metadata; its `phea` ItemFunc row requires `TWN2`, with the retail four-race `TWN2.DependencyOr` list in ItemFunc. The focused gameplay suite is
`+dedicated 1 +test 'wc3_items.*'`; save changes must also run the save tests and the full suite required by `CONTRIBUTING.md`.

## Merge hardening (November 2026)

Neutral patron arrows use the existing `SVF_OWNER_ONLY` snapshot gate, with `s.player` set to the viewer; their target refresh is bounded at 150 ms while the shop is selected. Tavern recruitment checks per-type `SetPlayerTechMaxAllowed` limits as well as hero-tier prerequisites. Successful unit sales publish both unit and player-unit sale events, with the new unit captured per queued event for `GetSoldUnit()` rather than using a mutable global.
