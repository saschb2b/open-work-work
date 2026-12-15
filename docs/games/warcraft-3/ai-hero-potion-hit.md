# When a computer Hero drinks its healing potion

A computer player's Hero drinks a healing potion (ability class `AIhe`: Potion of Healing, Potion of Greater
Healing, Health Stone) in the frame an enemy's weapon hit lands on it, once it misses the potion's whole heal. It
reads a Scroll of Healing (`AIha`) the same way, and drinks a Potion of Restoration (`AIre`) on a hit under 100
life. A unit of the computer's that is no Hero but has an inventory does the same. It is part of
[Heroes use their items](player-ai.md#heroes-use-their-items) (#580).

## Measured in 1.29.2

Four probes (`pot1.j` to `pot4.j` in `build/retail`, not committed) ran on a two-player map through
`tools/oww.py retail`. Player 2 was a computer under `StartMeleeAI` with a Town Hall and three Peasants. It had eight
Paladins of 1000 life, with no skill points and three Potions of Healing (250) each. The probes logged every item
use, issued order, attack and damage event.

| Probe | Situation | When the potion went |
|---|---|---|
| pot4 | A Footman (or a Rifleman 400 away) attacks the Paladin, its life held at 500 each second | 24 of 24 drinks fell in the frame of an enemy hit: the first on the first hit, 0.2-0.7 s after the enemy appeared; each next on the first hit after the 20 s cooldown (16 of 16). A hit 0.03 s before the cooldown ended was passed over |
| pot1 | The same with Footmen only, no damage logged | 24 drinks, the first 0.55-0.77 s after the enemy appeared, the next 0.6-1.8 s after each cooldown ended |
| pot4 | The same, damage event logged | The damage event of the hit already read the potion's life (750, 751): the potion lands before the hit's damage |
| pot2 | Life set to 500 with no enemy near, a Footman sent at it 3 s later | Kept for those 3 s, then drunk on the Footman's first hit |
| pot2 | A paused enemy 350 away that the Paladin attacked, life 500 | Kept for 30 s |
| pot2 | `UnitDamageTarget` from the attacking Footman (attack true) down to 500 | Not on that damage: 0.35-0.45 s later, when the Footman's own next hit was due |
| pot3 | One `UnitDamageTarget` from a paused enemy, then `SetWidgetLife` 500 after 0.5 to 9 s | Kept for 25 s |
| pot5 | Scroll of Healing (150), life held at 500, a Footman attacking (two Paladins) | Read in the frame of the first hit, before its damage (650 at the damage event) |
| pot5 | Scroll of Healing, life 500, the Paladin attacking a paused enemy | Kept for 40 s |
| pot5 | Scroll of Healing, the Paladin at full life, an enemy Footman hitting one of its two Footmen at 200 of 420 beside it | Kept for 40 s |
| pot5 | Potion of Restoration (500), life held at 90, a Footman attacking (two Paladins) | Drunk in the frame of the first hit, before its damage (590 at the damage event) |
| pot5 | Potion of Restoration, life 90, attacking a paused enemy; or quiet with no enemy | Kept for 40 s |
| pot6, pot7 | Computer Peasants given AInv by `UnitAddAbility` (1000 life): a Potion of Healing at 500 (twice), a Scroll of Healing at 500, a Potion of Restoration at 90, a Footman attacking | Each used in the frame of the first hit, before its damage (750, 650, 590 at the damage event), as the Heroes did |
| pot7 | Such Peasants: a potion at 500 attacking a paused enemy, a potion at 500 quiet, Restoration at 90 quiet | Kept for 40 s |

The drinks fit no time grid. The item pickup is on the AI's 1 s tick at x.008 s
([flee and item pickup](player-ai.md#flee-and-item-pickup-measured)), and the healing potion is not. Right after
each drink the Paladin issued 851974, the nameless order a computer's unit gets when an order ends. While held at
500 the Paladins also stepped back and came again every second or two ([when a unit steps back](ai-unit-flee.md)),
and a drink came during either leg.

## How the engine does it

`T_DamageInternal` (`skills/s_attack.c`) calls `G_BotUnitHit` (`ai/g_bot.c`) for primary hits, splash and cleave.
In the seated TFT trials for #1652, a Paladin near 405/1000 life gained 250 before the damage callback for
both Demolisher splash and Pit Lord Cleave aimed at a different unit. These paths used to call generic
`T_Damage`, losing the hit source. `HIT_AREA` preserves it without enabling primary effects such as Pillage
or changing the event's attack flag. `t_bot_secondary_hit.c` also checks that a hit crossing the missing-life
threshold leaves the potion available for the next hit. The call comes before the
damage event and the damage. A computer unit with a running script checks its carried items from newest pickup
to oldest. Each use changes the life and cooldowns used to evaluate the next item (`G_BotRestoreValue`
with `hit`):

| Row | Classes | When, on the hit | Worth |
|---|---|---|---|
| `BOT_ITEM_HIT` | `AIhe` healing potions, `AIha` Scroll of Healing | the Hero misses the row's whole `DataA` (`G_BotRestoreGain`); the Scroll counts the Hero only | that `DataA` |
| `BOT_ITEM_LAST` | `AIre` Potion of Restoration | under `BOT_HERO_LAST_LIFE` (100) hit points, whatever it gives | the life the Hero misses |

The once-a-second item scan (`G_BotUpdateHeroItems`) no longer uses these. A hostile `UnitDamageTarget`
also checks the pack before damage. `S_ScriptDamageTarget` carries this distinction through mitigation without
changing the attack flag, point damage or weapon bonuses. See `t_bot_script_hit.c`.

The #1652 seated TFT control equipped eight full-life Paladins (800 maximum) before wounding them at 2 s.
At 4.3 s a paused hostile Footman dealt 32 normal damage to each of five victims at 403–514 life, including
one with the attack flag clear. A sixth at 514 took 11 raw damage. In all six cases the damage callback saw
250 extra life and an empty slot. The full-life target of 350 raw damage and a quiet control at 403 kept
their potions. This distinguishes damage **to an already wounded unit** from pot2 and pot3, where the wound
came from the hit or a later life change. Retail delivered the item-use event before the damage callback.
The engine still delivers that notification afterward, although the callback sees the correct life and pack.

For #1652, two Potions of Healing with the same cooldown group gave priority to the last acquired even when its
visible slot was moved. This held with reversed creation order, transfer between carriers, and reacquisition of the
same dropped item. Acquiring Restoration last could spend it and Healing before the first damage. Acquiring Healing
last could raise life over 100 and leave Restoration in the pack. The retail save/load control kept all ten inventory
and first-hit results. Since #2664, `wc3_bot_save.loaded_computer_drinks_only_with_saved_ai` checks the
checkpoint without restarting the script. A saved running AI drinks on the next hit and a stopped one stays idle.

The raw inventory save record stores a bounded list of slot indices, newest first. Moving an item remaps its slot in
that list. Empty slots are skipped until something is acquired into them. Before using anything, the hit path captures
the current item identities and checks ownership, slot capacity, and current eligibility at each attempt.

Until #580's measurement the engine used all three on that scan, with the Hero in combat or an enemy within 800.
So it used them while the Hero only attacked, and up to 1 s after a hit.

Tests `games/warcraft-3/game/tests/t_bot_items_heal_hit.c` and `t_bot_hit_item_priority.c`.

## Non-Hero Clarity

The #1654 seated probe gave a custom Priest a three-slot, usable inventory derived from `AInv`. The user-owned
Priest accepted a Clarity Potion and drank it on command. The computer Priest and Archmage drank theirs at
2.300 s without a hit. In a separate run, the Priest kept its potion with 180 mana missing, then drank it
after a script lowered its mana to miss 220. Its Potion of Healing on a separate unit went on the first
weapon hit, as did the potion on a Peasant with an authored inventory.

`G_BotUpdateHeroItems` considers Clarity (`AIpr`) and Lesser Clarity (`AIpl`) for usable inventories during its existing
item pass. `G_BotRestoreValue` uses the authored mana amount, existing cooldown, and active regeneration checks.
`t_bot_nonhero_restore_scan.c` covers the scan, manual use, a transport-only inventory and the hit-only potion control.

In the seated TFT follow-up, give quiet computer Peasants `AInv`, 500 maximum mana and one potion each.
At 4.3 seconds Lesser Clarity remained at 99 missing and had gone at 100 and 101, with mana increasing.
Regular Clarity stayed at 160 missing and went at 220. The test uses a custom 110 mana amount for Lesser
Clarity to distinguish the ability row from the shared cooldown group. Scan timing remains unmodified.

For Healing Salve, the #1654 seated TFT control separated computer Peasants by 1500 units, gave them
`AInv` and three charges each, and logged the target order, use, charges and life. With 220 maximum life,
170.1 stayed untreated and 170.0 and 169.9 were treated. Adding `AIlf` raised maximum life to 370.
At 200.1 the carrier kept the Salve and at 200.0 it used one charge. The probe reset life every 0.01 s
until use so passive regeneration would not carry a unit across the boundary between passes.

`ai/g_bot_salve.c` accepts a partial deficit at 50 or more life missing and at most 200 left.
Each player gets one order every two seconds. By 22.3 s the same eleven
Peasants had used one charge in both engines. Retail treated 169.9 before 170.0, while the engine
used entity order. The earlier Priest at 80 missing kept the Salve and at 130 missing used it.

The larger-pool control below used 1000 maximum life. Hold a Peasant and a Paladin at 600 each
and another pair at 600.1. Only the first pair spent charges, at 2.301 and 4.301 s. In isolation
Mountain Kings and Paladins starting at 970 and 950 kept their charges through 16.4 s. The old
95% observation did not establish the target. A full-life carrier can treat another unit.
With a Footman 100 away, both self and friend trials starting at 500, 550 and 590 qualified,
while 600 with passive regeneration and 610 did not. The test substitutes 370 for the stock 400.

Place a wounded unit due north of each full Peasant, one pair per lane 1200 apart. At 400/1000
life Footmen received treatment at 631 but not 632, Peasants at 616 but not 617. The search
uses `S_SpellInArea` with radius 600. The order can walk into the separate 500 cast range.
Tests in `bot_salve_recipient.inc` check charges and the recipient's recovery.

## Regeneration on the scan and on a hit

For #1651, #1652 and #1654, use a two-player TFT map with Player 1 seated as a computer.
Start an idle melee AI at 0.300 s and check its lumber marker (4321) before damage. Space the
groups 1200 apart. Give each Paladin or Peasant with `AInv` one item at full life and mana,
verify the rawcode in slot zero, then lower life or mana from 1000 and 500. Record use events,
the slot inside the damage callback and recovery separately. Run through
`python3 tools/oww.py retail MAP --result items.txt --timeout 65`.

In quiet, both carriers used Scroll of Regeneration at 2.300 s with two Footmen, all at 400 life.
With just one Footman they kept it through 6.400 s. With two at 790 and the carrier at 790 they
also kept it. All three must qualify. Peasants used all four Replenishment potions and both
scrolls with large deficits (three wounded Footmen for the scrolls). Minor Replenishment went
with only 25 mana missing and stayed at 24. With full mana it went starting at 895 life and
stayed at 905. Missing 50 life and 15 mana together did not qualify.

In separate groups without friends, issue a Footman attack at 0.800 s or deal 5 hostile damage
with `UnitDamageTarget` then. Both carriers made the same decisions in both runs. The use event
preceded the first damage callback, which read an empty slot. The retained items worked on
manual use at 9.400 s in the scripted run.

| Item | Spent on first hit | Kept on first hit |
|---|---|---|
| Scroll of Regeneration | 760 starting life | 780 |
| Minor Replenishment | 880 life or 470 mana | 910 life or 480 mana |
| Replenishment scroll (rej5) | 400 life or zero mana | |
| Clarity and Lesser Clarity | zero mana | |

`G_BotRestoreValue` uses the carrier's pre-damage deficit on a hit, even for an area item.
Only the quiet area scan counts recipients. The normal item order still applies the effect
to nearby friends. Tests in `bot_replenishment.inc` use the authored Priest inventory too.

## Not settled

- **Other damage.** The #1652 probes saw Healing before Storm Bolt. Spell damage remains on
  [#1652](https://github.com/saschb2b/open-work-work/issues/1652), along with buff and mana items.
- **Salve selection.** Where several units qualify, the engine uses entity order. The measurements
  above establish eligibility and the shared pass, leaving tie-breaking uncertain.
- **Script-added Peasant inventory.** An authored inventory works in both engines. In retail a stock Peasant
  given `AInv` through `UnitAddAbility` reads six usable slots. The earlier Footman, Knight, Priest and Rifleman
  controls read zero because their [authored Backpack already owns the inventory](inventory-and-items.md#inventory-capability-and-capacity).
