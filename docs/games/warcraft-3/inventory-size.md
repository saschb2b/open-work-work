# Inventories Past Six Slots (Custom Maps)

Warcraft III 1.29.2 holds at most six items: the World Editor caps the inventory ability's `inv1` (Item Capacity) at
six and the console paints six bays. Open Work Work lets a **custom map** give one unit up to **12** slots (issue
#2141, roadmap #577). It is beyond retail and opt-in: a melee map refuses it, and a map that never asks plays with
retail's slots (owner decision 2026-12-14 on #577: 24-unit selection is a default everywhere, larger inventories are
opt-in for custom maps and never in melee).

## How a map asks

One native, declared in the shipped `Scripts\common.txt` (loaded after the data's `common.j`, so a map calls it
without declaring it):

```jass
native OwwSetUnitInventorySize takes unit whichUnit, integer slots returns integer
```

```jass
// an eight-slot Hero; call it again whenever the map's design grants more (a backpack upgrade, a quest reward)
call OwwSetUnitInventorySize(udg_Hero, 8)
```

| Call | Result |
| --- | --- |
| `slots` 1..12 on a unit with an inventory ability | the unit has `slots` slots; returns `slots` |
| `slots` 0 | back to the inventory ability's own count; returns it |
| `slots` above 12 or below 0 | clamped to 0..12, logged |
| a unit without an inventory ability (or one whose required upgrade is missing) | returns 0, nothing changes |
| on a melee map (`w3i` flag `melee_map`) | refused and logged; returns the unit's current count |
| fewer slots than the unit fills | the items in the lost slots drop at its feet, as `UnitRemoveItemFromSlot` drops them |

Why a per-unit native and not the Object Editor's `inv1` (the game-design call): the World Editor caps `inv1` at six,
so no existing map carries a larger value on purpose, and an `inv1` of 9 that 1.29.2 ignores must stay six here (the
`H009` fixture pins that). A native is the explicit opt-in, and maps grant inventory slots as rewards, per unit and
over time, which a per-type field cannot express. The slot count is a budget the map designs; the engine only makes
room for it.

## Where it lives

| What | Where |
| --- | --- |
| Storage: `inventory_t.slots[MAX_INVENTORY]` (12) and `inventory_t.size` (the script's count, 0 = unset) | `g_local.h` |
| `CLASSIC_INVENTORY` (6): the cap on an inventory ability's `inv1` and the RoC hero inventory | `g_local.h`, `G_InventoryAbilityCapacity` (`units/g_items.c`) |
| `G_InventoryCapacity`: the script's size while the unit has an inventory ability, else the ability's slots | `units/inventory_size.c` |
| `G_SetUnitInventorySize`, the native's body | `units/inventory_size.c`, native in `api/api_inventory_size.h` |

Every native and order reads `G_InventoryCapacity`, so `UnitInventorySize`, `UnitItemInSlot`, `UnitAddItem`,
`UnitAddItemToSlotById`, `UnitRemoveItemFromSlot`, `UnitDropItemPoint`, pickup, drag, use and the HUD's `inventory N`
and `itemdrag N` commands see slots 7 to 12 with no change of their own. Slot indices stay 0-based as in `common.j`.

`UnitDropItemSlot(unit, item, slot)` rearranges the unit's own inventory. The move takes effect during the call, an
occupied destination swaps the two items, and the same slot succeeds. Undroppable items can move between slots.
An index outside the unit's capacity, a ground item, or an item held by another carrier fails. The item stays
carried with its existing charges. The operation refreshes the inventory and neither issues an order nor publishes
pickup or drop events. [1.29.2 scope in #2020](https://github.com/saschb2b/open-work-work/issues/2020)

`IssueInstantPointOrder(hero, "dropitem", x, y, item)` and its ById form (852001) start the inventory's
point drop. The item stays carried until the unit reaches drop range. A second order before the first tick
replaces the first. Neither form sends an issued-order event. The player drop callback runs before the unit
drop callback, both read 852001, and the idle Hero then reads zero. The ordinary point order lacks the item
and fails. Instant Move and drops with a null, unit, ground item or undroppable item widget also failed.
Replay the Lost Temple controls with `python3 tools/oww.py parity tools/parity/probes/instant-point-drop.j --record`.

## The HUD

`HUD_InventorySlotRect` (`hud/hud_inventory_grid.c`) places every button; `WriteInventory` (`hud/hud_infopanel.c`)
draws and hit-tests there.

- Six slots or fewer: 1.29.2's two columns of three bays (0.033 buttons), slot fillers over the bays without capacity.
- Seven to twelve: three columns inside the same block, row by row as retail numbers slots; three rows for 7 to 9,
  four for 10 to 12. Buttons are 0.022 square (about 40 pixels at 1080p), 0.002 apart. The race's slot filler
  (`ConsoleInventoryNoCapacity`) covers the console's six painted bays, and each slot gets the transport slot's frame
  (`CargoBackdrop`) as its socket, so empty slots read as slots.
- The panel is game-authored layout (`svc_layout` frames); the client draws whatever rects it is sent. The wire format
  and `BZ_PROTOCOL_VERSION` are unchanged.
- Slots 7 to 12 have no key until a player binds one (`bind ALT+7 "cmd inventory 6"`). The number pad uses slots 1 to 6
  ([item keys](item-keys.md)), and the Hotkeys page [moves those](hotkey-editor.md#items-and-army).

## Saves and game caches

- Save version 260 (browser 120) carries the 12 slots and `size` ([save/load](save-load.md)); older saves are rejected,
  as every save version change is.
- The game cache file (`GAMECACHE_FILE_VERSION` 4, [campaign game cache](campaign-game-cache.md)) keeps the unit's
  `size` and all 12 slots (#2214): `StoreUnit` stores them, `RestoreUnit` sets the size before it puts the items back,
  so a custom campaign carries an eight-slot Hero between missions whole. A unit no script resized stores size 0 and
  comes back with its ability's six. A version-3 file (written before) still loads, as six slots and no size.
- Save version 262 (browser 122): the cache's stored unit grew, and a `gamecache` handle's bytes ride in the save.

## Tests

`tools/oww.py test wc3-engine 'wc3_inventory_size.*'` (and `--roc`): an unmodified map keeps six (`H009`'s `inv1` 9
included), an eight-slot Hero picks up, holds and drops items in slots 7 and 8, a melee map refuses the native,
clamping and the no-inventory case, shrinking drops, the save round trip, the HUD's buttons for
every slot and the grid's geometry. The retail six stays pinned in `wc3_items.*` (`CLASSIC_INVENTORY`).
The game cache: `tools/oww.py test wc3-engine 'wc3_gamecache_inventory.*'` (an eight-slot Hero through the cache file,
a retail-size Hero, a version-3 file).
