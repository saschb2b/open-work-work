# When a computer's units use and buy items

What makes a computer's unit use an item it carries, and what its Heroes buy (#1575, #1651, #1652, #1653). The rules were
read in the program of 1.29.2 and checked in the game with two probes. Code: `ai/g_bot_items.c` (when an item is asked),
`ai/g_bot_item_rules.c` (what it asks), `ai/g_bot_shop.c` (shopping). Tests: `wc3_bot_item_notice.*`, `wc3_bot_items*`,
`wc3_bot_shop.*`. Runs made before the program was read: [measured item uses](ai-item-measurements.md) and
[healing potions](ai-hero-potion-hit.md).

## When an item is asked

1.29.2 has no pass over the packs. Each class of item waits for its own moments:

| Moment | What it is |
|---|---|
| hit | The carrier takes damage from anyone, before the damage is dealt |
| notice | An enemy strikes the carrier, or a friend whose call for help reaches the carrier, or the captain orders an attack on him. The rule gets the enemy and the friend in need |
| clock | Every 2 or 3 s since the item came into the pack |
| arrival | Every 0.5 s since the item came into the pack: an enemy who was out of reach at the last look and is in reach now. The first look finds all who are there |

- A computer's unit calls friends within 900 for help, at most every 0.5 s. Other units call within 600, every 3 s. The
  call also reaches friends who are busy.
- At a hit the notice comes first, then the items that wait for the hit. The newest pickup is asked first, and each item
  finds what the one before it has changed.
- Items of the other three moments go only while the carrier has no order, attacks or walks with its captain, and
  while the item is ready. Items that wait for a hit ask only for their cooldown.
- A computer gives one order at a target a second, an Easy one every three, an Insane one as many as it likes. A second
  item that wants a target within that time waits for its next occasion. Items without a target are not held up.
- Every unit with a usable inventory is asked, not only Heroes.
- No AI script has to run. Every unit of a slot that a computer plays is asked, on a map whose triggers lead it too: without its
  `StartMeleeAI` 45 of the 58 measured rooms ended alike. The rest needs a script's leave: shopping (`SetHeroesBuyItems`)
  and the staffs that take a unit home (`SetHeroesFlee`, `SetGroupsFlee`).

## What each item asks

| Class | Stock items | Moment | Asks |
|---|---|---|---|
| `AIhe`, `AIha` | Potions of Healing, Health Stone, Scroll of Healing | hit | the carrier misses all that one use gives (`DataA`) |
| `AIre` | Potion of Restoration | hit | the carrier has less than 100 life |
| `AIvi` | Potions of Invisibility | hit by an enemy | less than a third of its life or less than 200, and not seen through |
| `AIvu` | Potions of Invulnerability and Divinity | hit by an enemy | at most 100 life |
| `AIsa`, `AIsp` | Scroll and Potion of Speed | hit by an enemy | he is faster, and the carrier can strike him |
| `AIfs` | Book of the Dead, figurines | notice | three enemies within 500 of the friend in need, and no more friends than enemies there. Flyers count if a creature of the item can strike them |
| `AIda` | Scroll of Protection | notice | the one in need is a friend, never the carrier |
| `Aroa` | Scroll of the Beast | notice | the enemy has 200 life, and three of the carrier's side in reach fight and lack the roar |
| `Aami` | Anti-magic Potion | notice | the enemy is a Hero above level 2 with 50 mana |
| `AIct` | Moonstone | notice | a Night Elf computer, by day |
| `AIpv` | Vampiric Potion | notice, own | the carrier is hurt and strikes with a melee weapon |
| `Alsh` | Wand of Lightning Shield | notice | three ground enemies round the friend, or round the enemy, and no friend there but the bearer. Two enemies while the carrier has under 100 life |
| `Acyc` | Wand of the Wind | notice, arrival at its range + 100 | the enemy is no Hero and has more than 400 life |
| `AUin` | Inferno Stone | notice, arrival at its range | two enemies who stand still where the Infernal lands |
| `Aclf` | Horn of the Clouds | notice, arrival at its range + 50 | the enemy is a tower that shoots, and two friends are near the carrier |
| `AIco` | Rod of Command | notice | twice the enemy's gold plus his lumber is at least 350 |
| `ANpr`, `ANsa` | Staffs of Preservation and Sanctuary | notice | a Hero in need under a third of its life or under 200 if the script lets Heroes flee, another unit at 100 life if it lets groups flee |
| `Aste` | Wand of Mana Stealing | notice | the enemy has the mana the wand takes, and the carrier misses it |
| `AIdc` | Wand of Neutralization | notice | the friend has a curse, or the enemy has a good spell on him or was summoned |
| `AIrg` | Healing Salve, Clarity and Replenishment Potions, Scroll of Regeneration | notice, clock of 2 s | the unit misses all the life or all the mana, or it misses 50 life and has at most 200. A scroll needs three such units on its clock, a salve asks for one who is not attacking |
| `AIdi` | Wand of Negation | clock of 2 s | within 700: a summoned enemy, an enemy with only good spells, a friend with only curses |
| `Ahwd` | Healing Wards | clock of 3 s | a friend at 80% of its life or less without a ward, with an enemy found before him |
| `AIil` | Wand of Illusion | arrival at 1000 | an enemy Hero: the carrier doubles itself |
| `AIso` | Soul Gem | arrival at 800 | an enemy Hero: the carrier walks up to him |

Town Portals and the Staff of Teleportation have [rules of their own](ai-item-measurements.md#town-portal-and-staff).
Mana Potions, the Mana Stone and the Scrolls of Mana and Restoration only
[pay a heal](ai-item-measurements.md#mana-items-pay-a-heal). Dust of Appearance, Sentry Wards and every other item
without a row here have no rule in 1.29.2 either: a computer never uses them.

An item is known by the class of its ability (the `code` column of `AbilityData.slk`), so a map's own potion follows the
same rule with its own numbers.

## What a Hero buys

Nothing in the scripts names an item to buy. `SetHeroesBuyItems(true)` allows it and the engine has a fixed list. A Hero
buys the first thing it lacks and needs:

| Item | Needed when |
|---|---|
| `sreg` Scroll of Regeneration | three of its side within 600 miss 150 life, and none of them is attacking |
| `hslv` Healing Salve | one of them misses 300 |
| `stwp` Scroll of Town Portal | always |
| `ofir`, `oli2`, `oven`, `ocor` Orbs of Fire, Lightning, Venom and Corruption | the Hero attacks but cannot strike at the air |
| `rnec` Rod of Necromancy | the Hero is below level 3 |
| `phea` Potion of Healing | always |
| `pman` Potion of Mana | 100 mana is missing |
| `plcl` Lesser Clarity Potion | 100 mana is missing and at most 100 is left, out of a fight |

- A shop looks round every two seconds since it was made. A Hero found in its reach becomes its customer and buys at that
  moment, one thing. It buys nothing more until it has left and come back.
- A shop has one customer of each player. The look that finds the customer gone serves nobody. The next Hero buys at the look
  after it: the first left at 9.6 s and the second bought at 12.0 s.
- The reach goes [from the middle of the shop to the Hero's edge](neutral-shops.md#how-far-a-shop-serves).
- Requirements, gold, stock and a free slot count as for a player.
- A Hero that is a shop's customer before its script allows buying gets nothing there. That may be why four earlier runs, with
  a Hero beside a shop from the start, saw no purchase in 90 s (#1575).
- In 1.29.2 a Hero never bought a ware that a script had added with `AddItemToStock`. Ours buys it if it is on the list.

Ours bought whatever had the highest `ItemData.prio`, again at every look.

## How the engine does it

`T_DamageInternal` calls `G_BotUnitHit` before the damage event, for all damage but the ticks of a buff. `G_UnitCallForHelp`
and `G_BotCaptainStrike` call `G_BotItemsTold`. `G_BotItemsTick` asks the clocks and arrivals of all computers' units once a
frame. While an item watches it also keeps the places of all units of the last half second. A use goes through
`G_OrderUseItem`, the way of a player's click.

`item_t.taken` holds when an item came into its pack and `bot_t.aim_next` when the player may order at a target again.
Both are [saved](save-load.md). The places and the shops' customers are not: after a load nobody counts as new for
half a second, and a Hero who stands in a shop's reach counts as an old customer.

## Measured

`ai-item-rules.j` gives each rule a room of its own on a flat map, with an idle computer script. A row lists the uses and
purchases of one room with their times.

```
tools/oww.py parity ai-item-rules --ensure --timeout 400 --stock MAP --import Scripts/ai-item-rules.ai=tools/parity/probes/ai-item-rules.ai
tools/oww.py parity shop-reach --ensure --timeout 400 --stock MAP --import Scripts/ai-item-rules.ai=tools/parity/probes/ai-item-rules.ai
```

`MAP` is a flat map of 64 tiles whose Player 1 is a computer. A copy of `ai-item-rules.j` without its `StartMeleeAI` line showed
what a computer does without a script.

57 of the 58 rooms end as in 1.29.2, 25 did before. Clocks, arrivals and shops keep the time to a frame. What waits for a
strike follows the first strike, which falls up to 0.2 s apart. The Wand of Neutralization goes at the first strike after the
Slow has landed, the first or the second one.

## Not settled

- **A ward and who is met first.** In `ward-friend-first` a hurt Footman stands left of the Paladin and an enemy right of him.
  1.29.2 places no ward, so it met the Footman first. Ours meets the enemy first once the Footman has walked up to him:
  both stand in one [cell](group-member-order.md#which-unit-a-query-meets-first) then, where ours goes by age. 1.29.2 may put
  one who walks into a cell in front.
- **Read in the program only:** when a Hero buys Healing Salve and the Rod of Necromancy, Moonstone, Horn of the Clouds and Rod
  of Command.
- **A buff's ticks.** The program's handler of damage does not leave them out. Ours does not ask the items at one, and no run
  has shown what 1.29.2 does.
- **Two wards of an earlier run** that went down [while the last one's buff still ran](ai-item-measurements.md#healing-wards).
