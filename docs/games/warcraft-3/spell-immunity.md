# Spell immunity and spell targeting

Which spells a spell-immune unit (Spell Breaker's `Amim`, Avatar's `BHav`, a spell-immunity item) and a unit under
Divine Shield (`BHds`) can be targeted by, as measured in 1.29.2, and where the engine decides it.

## The rule

A spell-immune unit refuses every spell except:

- non-magical abilities and Level 6 Hero ultimates, on anyone (1.29.2's `MiscGame.txt`: Devour, Taunt, Cleaving
  Attack, Ensnare and Web while `EnsnareIsMagic` and `WebIsMagic` are 0, Doom, Death and Decay, Earthquake, Locust
  Swarm, Mass Teleport, Whirlwind, Inferno, Tornado), and Stampede, whose beasts trampled a magic-immune Footman in all
  four areas of `tools/parity/probes/hero-effects-neutral2.j` (15 hits, 900 damage in area 0; #1826). Their damage
  goes through `S_SpellDamageUltimate`, since `S_SpellDamage` refuses an immune target;
- stock Dark Ranger Charm (`ANch`) and Alchemist Transmute (`ANtm`) on otherwise eligible targets. In 1.29.2,
  both orders take a neutral hostile Footman granted `ACmi`. Charm changes its owner and Transmute kills it
  on impact. The ordinary rules for hero, Resistant Skin, structure, and hidden targets still apply (#1822);
- an ally's heals: Heal, Holy Light, Rejuvenation and Healing Wave. They are taken and land: Holy Light gave a Spell
  Breaker its 200 life, Heal and Rejuvenation put their buffs on it;
- an area spell aimed at it (`dispel` on the unit is a point for Dispel Magic);
- a hold (`Acar`, `Abun`, `Aenc` and a map's abilities of those codes): going aboard is no spell. A Dryad walked up to a
  Transport Ship and stayed ashore (`wc3_transport_fetch.a_spell_immune_unit_goes_aboard`; not measured in 1.29.2).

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
| Ally Death Coil on an undead (Ghoul) | | | | | 1 | 1 |
| Enemy Holy Light on an undead (Ghoul) | | | | | 0 | 1 |
| Enemy Slow, Storm Bolt, Frost Nova, Curse, Faerie Fire, Hex, Ensnare | 0 | | 0 (Slow) | | 0 | 1 |

A blank cell was not probed. The two Ghoul rows come from probe `aq.j`, run through `tools/oww.py retail`: the
ally's Death Coil healed the invulnerable Ghoul from 50% to 100%. Divine Shield answered as spell immunity in every row; plain invulnerability (the potion,
`SetUnitInvulnerable`) did not refuse Abolish Magic. Mind a probe's autocasts: a Priest's autocast Heal on a target
makes a second `heal` order on it return false while the buff lasts, which first read as a Divine Shield refusal.

## The engine

`S_SpellAllowsAreaTarget` (`games/warcraft-3/game/skills/s_spell.c`) refuses a target for which `S_UnitSpellImmune`
holds unless `spell_pierces_immunity` lets the ability through. It uses the registered procedure for the
`MiscGame.txt` list and heals, and the measured hero rawcodes for Charm and Transmute. The four heals and Tranquility check
`S_SpellIsFriend`. A Channel with the Universal Spell option skips the check. `S_SpellAllowsTarget`
(unit-target orders) and every area effect go through it; auras have their own check (`aura_allows_target` in
`s_hero_passives.c`). Before issue #717 the heals were refused on a spell-immune ally.

Divine Shield's `BHds` grants `WC3_STATUS_STATE_INVULNERABLE | WC3_STATUS_STATE_MAGIC_IMMUNE` (the buff-to-state
table in `m_unit.c`), so `S_UnitSpellImmune` holds for a shielded unit and spell targeting answers as for an Avatar.
`UNIT_FLAG_INVULNERABLE`, which both Divine Shield and `SetUnitInvulnerable` set, stays invulnerability alone, as do
the potion's `Bvul` and Big Bad Voodoo's `BOvd`. Before issue #660 Abolish Magic and an enemy's Death Coil were taken
on a shielded unit. The readers of spell immunity outside targeting (magic attack damage, Feedback) already did
nothing to an invulnerable unit. Item area heals, whose `targs` admit invulnerable units,
now pass a shielded unit by, as they pass an Avatar; 1.29.2 was not probed for those. Tranquility heals a spell-immune
friend, as it does a Faerie Dragon in 1.29.2 (`tranquility-area.j`, #3129).

Death Coil and Holy Light carry `invu` in their `targs`, which `S_SpellAllowsAreaTarget` reads as "an invulnerable
unit may be the target", so their own validators keep it to the friendly branch: `death_coil_validate`
(`s_requested_abilities.c`) and Holy Light's `A_VALIDATE` (`s_holylight.c`) refuse an enemy for which
`S_UnitInvulnerable` holds, whatever made it so (script, potion, Divine Shield). Before issue #725 both enemy casts
were taken on a unit made invulnerable by script or potion. Test: `games/warcraft-3/game/tests/t_invulnerable_coil.c`.

Tests: `games/warcraft-3/game/tests/t_spell_immune_heals.c`, `games/warcraft-3/game/tests/t_divine_shield_targeting.c`.
