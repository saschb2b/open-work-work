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

`T_DamageInternal` (`skills/s_attack.c`) calls `G_BotUnitHit` (`g_bot.c`) for a weapon's primary hit, a sword's
or a missile's impact (`g_phys.c` reaches it through `S_ResolveAttackHitWithArrow`). The call comes before the
damage event and the damage. For a unit with an inventory, Hero or not, of a computer player whose script runs,
hit by an enemy unit, it uses the
carried item that gives back the most, its cooldown group ready (`G_BotRestoreValue` with `hit`):

| Row | Classes | When, on the hit | Worth |
|---|---|---|---|
| `BOT_ITEM_HIT` | `AIhe` healing potions, `AIha` Scroll of Healing | the Hero misses the row's whole `DataA` (`G_BotRestoreGain`); the Scroll counts the Hero only | that `DataA` |
| `BOT_ITEM_LAST` | `AIre` Potion of Restoration | under `BOT_HERO_LAST_LIFE` (100) hit points, whatever it gives | the life the Hero misses |

The once-a-second item scan (`G_BotUpdateHeroItems`) no longer uses these. A script's damage (`T_DamageTyped`,
`T_DamageEx`) is no weapon hit.

Until #580's measurement the engine used all three on that scan, with the Hero in combat or an enemy within 800.
So it used them while the Hero only attacked, and up to 1 s after a hit.

Test: `games/warcraft-3/game/tests/t_bot_items_heal_hit.c`.

## Non-Hero Clarity

The #1654 seated probe gave a custom Priest a three-slot, usable inventory derived from `AInv`. The user-owned
Priest accepted a Clarity Potion and drank it on command. The computer Priest and Archmage drank theirs at
2.300 s without a hit. In a separate run, the Priest kept its potion with 180 mana missing, then drank it
after a script lowered its mana to miss 220. Its Potion of Healing on a separate unit went on the first
weapon hit, as did the potion on a Peasant with an authored inventory.

`G_BotUpdateHeroItems` now considers Clarity (`AIpr`) for units with a usable inventory during its existing
item pass. `G_BotRestoreValue` uses the authored mana amount, existing cooldown, and active regeneration checks.
`t_bot_nonhero_restore_scan.c` covers the scan, manual use, a transport-only inventory and the hit-only potion control.

## Not settled

- **Which item first.** Two items on one hit (a healing potion and a Potion of Restoration under 100 life) were
  not measured together; the engine takes the one worth more.
- **Spell damage.** Whether an enemy spell's damage (Storm Bolt, Shockwave) sets the potion off as a weapon hit does
  is not measured; the engine counts weapon hits only.
- **Splash and cleave.** A unit hit by splash or cleave rather than the aimed attack is not measured; the engine
  counts the aimed unit's hit only.
- **Non-Hero Salve selection and cadence.** In the #1654 probe, an authored Peasant used Salve with 56 or 80 life
  missing at 2.301 s. An authored Priest used it with 130 life missing at 4.301 s and kept it with 80 missing
  through 12.3 s despite successful manual use. Other scan items and cases remain on
  [#1654](https://github.com/saschb2b/open-work-work/issues/1654).
- **Script-added Peasant inventory.** An authored inventory works in both engines. In retail a stock Peasant
  given `AInv` through `UnitAddAbility` reads six usable slots. The earlier Footman, Knight, Priest and Rifleman
  control read zero. The stock Peasant mismatch is tracked in
  [#2530](https://github.com/saschb2b/open-work-work/issues/2530).
