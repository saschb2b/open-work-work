# When a computer Hero drinks its healing potion

A computer player's Hero drinks a healing potion (ability class `AIhe`: Potion of Healing, Potion of Greater
Healing, Health Stone) in the frame an enemy's weapon hit lands on it, once it misses the potion's whole heal. It
is part of [Heroes use their items](player-ai.md#heroes-use-their-items) (#580).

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

The drinks fit no time grid. The item pickup is on the AI's 1 s tick at x.008 s
([flee and item pickup](player-ai.md#flee-and-item-pickup-measured)), and the healing potion is not. Right after
each drink the Paladin issued 851974, the nameless order a computer's unit gets when an order ends. While held at
500 the Paladins also stepped back and came again every second or two ([when a unit steps back](ai-unit-flee.md)),
and a drink came during either leg.

## How the engine does it

`T_DamageInternal` (`skills/s_attack.c`) calls `G_BotHeroHit` (`g_bot.c`) for a weapon's primary hit, a sword's
or a missile's impact (`g_phys.c` reaches it through `S_ResolveAttackHitWithArrow`). The call comes before the
damage event and the damage. For a computer player's Hero whose script runs, hit by an enemy unit, it uses the
carried item of a `BOT_ITEM_HIT` row (`bot_item_classes`: `AIhe` only) that gives back the most. The item must have
its cooldown group ready, and the Hero must miss its whole `DataA` (`G_BotRestoreGain`). The once-a-second item scan
(`G_BotUpdateHeroItems`) no longer drinks these. A script's damage (`T_DamageTyped`, `T_DamageEx`) is no weapon hit.

Until #580's measurement the engine drank the potion on that scan, with the Hero in combat or an enemy within 800.
So it drank while the Hero only attacked, and up to 1 s after a hit.

Test: `games/warcraft-3/game/tests/t_bot_items_heal_hit.c`.

## Not settled

- **Scroll of Healing** (`AIha`), which 1.29.2 read in a fight for the Hero alone, and the **Potion of
  Restoration** (`AIre`, under 100 life) are still used on the scan. Whether they too go on a hit is not
  measured (`/* TODO: */` in `bot_item_classes`).
- **Spell damage.** Whether an enemy spell's damage (Storm Bolt, Shockwave) sets the potion off as a weapon hit does
  is not measured; the engine counts weapon hits only.
- **Splash and cleave.** A unit hit by splash or cleave rather than the aimed attack is not measured; the engine
  counts the aimed unit's hit only.
