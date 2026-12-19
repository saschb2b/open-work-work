# How an open shop looks

What a selected shop's wares and its customer's items show, and what a click on them does, photographed in 1.29.2 at
1024x768 for #2941. The rules of buying and selling are in [Neutral Shops And Mercenary Camps](neutral-shops.md).

The scene is `tools/parity/probes/input-shop-bag.j` with the scripts `input-shop-bag.txt` (clicks on the customer's
items), `input-shop-wares.txt`, `input-shop-units.txt` and `input-shop-hall.txt`:

```
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-shop-bag.j tools/parity/probes/input-shop-wares.txt --side both
```

## How a ware looks

The first row that fits decides:

| Ware | Icon | Count | Sweep | Tooltip under the name | Click |
|---|---|---|---|---|---|
| Item whose `Requires` its owner lacks, at any stock | `DIS` art | none | none | "Requires:" and one line for each requirement, no price | nothing |
| Tavern Hero whose `Requires` the player lacks | `DIS` art | kept, also 0 | kept | the same list, no price | nothing |
| Stock 0, a customer near | enabled art at 0.38 to 0.41 of its brightness | 0, grey | yes | price, then "Coming soon" in grey | "Out of stock." |
| Stock 0, nobody near | `DIS` art under the sweep | 0, grey | yes | price, then "Coming soon" | nothing |
| In stock, nobody near | `DIS` art | yes | none | "Requires: - Nearby Patron" | nothing |
| In stock, a customer near | enabled art | yes | none | price | buys, or says why not |

- Counts sit in the gold [count box](unit-shortcuts.md#count-box).
- A requirement is listed by its own name, an alias's included: a Human reads "Keep or Stronghold or Tree of Ages or
  Halls of the Dead" for `TWN2` and "An Altar" for `TALT`. We named the one building of the player's race.
- "Coming soon" is `GlobalStrings.fdf`'s `COOLDOWNSTOCKTOOLTIP`.
- **A Neutral Passive shop asks for no building.** A player without a hall bought the Scroll of Town Portal (`TWN2`) and
  the Scroll of Healing (`unp2`) from a Goblin Merchant once their 440 s stock delay was over (gold 1000, 650, 400).
  At the player's own Arcane Vault an item that requires `TWN2` is locked. `G_ShopItemUnlocked` (`units/g_stock.c`)
  decides it for the card, the purchase and the bots. Tavern Heroes do keep their requirements.
- `AddItemToStock` and `RemoveItemFromStock` changed nothing on a Goblin Merchant made by the same script, at once or 1 s
  later, so `input-shop-hall.txt` waits out the stock delay.

Not measured: a ware at stock 0 that never restocks. It keeps the `DIS` icon.

`G_ShopWareButton` (`units/g_stock.c`) builds the states and `UI_SetCommandButtonImage` (`hud/hud_commands.c`) picks the
icon.

## The customer's items beside an open shop

With a shop selected the inventory shows the items of the customer, the unit under the marker. 1.29.2 lets the player
look at them and nothing else: each item has its `DIS` icon at full brightness with its charges in the count box, and
the tooltip is the bare name. A right click followed by a click on the shop, the ground or another slot does nothing,
and a left click uses nothing. That holds at a Goblin Merchant and at the player's or an ally's Arcane Vault. To sell,
use or drop an item, select the Hero.

**Owner decision (2026-12-19): we keep 1.29.2's rule.** Selling straight from the open shop was considered as a
convenience and turned down.

An enemy's or ally's selected Hero shows the same dimmed icons, with the description but no sale price.

## Tests

`t_shop_panel_look.c` covers the table's item rows, the neutral shop and the customer's items. `t_shop_stock_badges.c`
covers the count box, `t_shop_command_buttons.c` the unit shops and the change when a customer comes or goes.
