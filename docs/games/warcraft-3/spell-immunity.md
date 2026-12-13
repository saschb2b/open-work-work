# Spell immunity and spell targeting

Which spells a spell-immune unit (Spell Breaker's `Amim`, Avatar's `BHav`, a spell-immunity item) and a unit under
Divine Shield (`BHds`) can be targeted by, as measured in 1.29.2, and where the engine decides it.

## The rule

A spell-immune unit refuses every spell except:

- non-magical abilities and Level 6 Hero ultimates, on anyone (1.29.2's `MiscGame.txt`: Devour, Taunt, Cleaving
  Attack, Ensnare and Web while `EnsnareIsMagic` and `WebIsMagic` are 0, Doom, Death and Decay, Earthquake, Locust
  Swarm, Mass Teleport, Whirlwind, Inferno, Tornado);
- an ally's heals: Heal, Holy Light, Rejuvenation and Healing Wave. They are taken and land: Holy Light gave a Spell
  Breaker its 200 life, Heal and Rejuvenation put their buffs on it;
- an area spell aimed at it (`dispel` on the unit is a point for Dispel Magic).

Friendly buffs (Inner Fire, Bloodlust, Frost Armor, Unholy Frenzy, Invisibility), Abolish Magic and Purge are
refused, from an ally as from an enemy, and so are enemy spells.

## Measured in 1.29.2

Probe maps `ds.j`, `ds2.j`, `ds5.j` and `ds6.j` (in the spells workers' notes, run as in
[pathing footprint](pathing-footprint.md#measured-in-1292)): each spell from a fresh caster of player 0 (ally) or
player 1 (enemy) by `IssueTargetOrder` at 1 s on a hurt target; the targets were a Paladin under Divine Shield (cast
at 0.1 s), a Mountain King under Avatar, a Spell Breaker, a Paladin who drank a Potion of Invulnerability, a Footman
made invulnerable by `SetUnitInvulnerable` and a bare Footman or Paladin. 1 means the order was taken.

| Spell | Divine Shield | Avatar | Spell Breaker | Potion | `SetUnitInvulnerable` | Bare |
|---|---|---|---|---|---|---|
| Ally Heal, Holy Light, Rejuvenation, Healing Wave | 1 | 1 | 1 | 1 | 1 | 1 |
| Ally or enemy Dispel Magic aimed at the unit | 1 | 1 | 1 | 1 | 1 | 1 |
| Ally or enemy Abolish Magic (`autodispel`) | 0 | 0 | 0 | 1 | 1 | 1 |
| Ally Inner Fire, Bloodlust, Frost Armor, Unholy Frenzy, Invisibility | 0 | 0 | 0 | | 0 | 1 |
| Ally or enemy Purge | 0 | 0 | 0 | | | 1 |
| Enemy Death Coil | 0 | 0 | 0 | 0 | 0 | 1 |
| Enemy Slow, Storm Bolt, Frost Nova, Curse, Faerie Fire, Hex, Ensnare | 0 | | 0 (Slow) | | 0 | 1 |

A blank cell was not probed. Divine Shield answered as spell immunity in every row; plain invulnerability (the potion,
`SetUnitInvulnerable`) did not refuse Abolish Magic. Mind a probe's autocasts: a Priest's autocast Heal on a target
makes a second `heal` order on it return false while the buff lasts, which first read as a Divine Shield refusal.

## The engine

`S_SpellAllowsAreaTarget` (`games/warcraft-3/game/skills/s_spell.c`) refuses a target for which `S_UnitSpellImmune`
holds unless `spell_pierces_immunity` lets the ability through: the `MiscGame.txt` list on anyone and the four heals
on a friend (`S_SpellIsFriend`). A Channel with the Universal Spell option skips the check. `S_SpellAllowsTarget`
(unit-target orders) and every area effect go through it; auras have their own check (`aura_allows_target` in
`s_hero_passives.c`). Before issue #717 the heals were refused on a spell-immune ally.

Still different: Divine Shield is not spell immunity in the engine, so Abolish Magic is taken on it
([#660](https://github.com/saschb2b/open-work-work/issues/660)).

Tests: `games/warcraft-3/game/tests/t_spell_immune_heals.c`.
