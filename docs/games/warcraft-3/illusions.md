# Illusions

Mirror Image (`AOmi`) and Item Illusions (`AIil`, Wand of Illusion) make illusions through one function,
`illusion_spawn` in `games/warcraft-3/game/skills/s_mirror_image.c`. Mirror Image copies its caster around it; the
wand copies its target unit beside that unit, for the caster's player.

## What an illusion is

| Property | Where |
|---|---|
| `AI_ILLUSION` in `aiflags`; `owner` is the caster | `illusion_spawn` |
| Copies the class, Hero level and skills, life, mana, colour and facing of the unit it copies; holds no items | `illusion_spawn` |
| Copies held attack, defense, attack-speed and move-speed bonuses when `MiscGame.txt` / `war3mapMisc.txt` sets `IllusionsGetAttackBonus`, `IllusionsGetDefenseBonus`, `IllusionsGetAttackSpeedBonus` or `IllusionsGetMoveSpeedBonus` (1 in retail melee `MiscGame.txt`, 0 in `Custom_V1`) | `illusion_copy_bonuses` |
| No food, experience or bounty, no Hero revival | `m_unit.c` reads `AI_ILLUSION` (`unit_award_bounty`, `G_GrantKillXP`, `hero_become_revivable`) |
| Dies when its timed life (`BTLF`, the row's `Dur`) runs out | the BTLF expiry in `unit_updatestatuses` |
| Carries the row's `BuffID` (stock `BOmi`, `BIil`) for as long as `Dur`, with `source_ability` set to the casting rawcode | `S_SpellApplyTimedStatusFromAbility` |
| Damage factors are two modifiers on that buff | see below |
| Dispelling that buff destroys the illusion, whoever owns it | `illusion_dispelled` |

## Damage factors

The two columns hold factors, though the editor names them percent: 0 is no damage, 1 normal, 2 double.

| Ability | Damage dealt | Damage taken | Stock 1.29.2 |
|---|---|---|---|
| Mirror Image `AOmi` | DataB | DataC | 0 and 2 |
| Item Illusions `AIil` | DataA | DataB | 0 and 2 |

- Dealt goes on the buff as `WC3_STATUS_MOD_DAMAGE_DEALT_PERCENT` (factor − 1, `WC3_STATUS_MOD_ADD`).
  `T_DamageInternal` (`s_attack.c`), which every damage passes, multiplies what the attacker deals by `1 + total`:
  the primary hit after the additive percent auras and Bash, and splash that enters through `T_Damage`. An illusion
  with factor 0 deals nothing whatever its auras give, and the hit's on-hit effects after the damage do not run.
  Script damage (`UnitDamageTarget`) with an illusion as its source is scaled the same way; retail has not been
  measured for that case.
- Taken goes on the buff as `WC3_STATUS_MOD_DAMAGE_TAKEN_PERCENT` (factor − 1), the channel Berserk also uses.
  `T_DamageInternal` applies it to every damage the illusion takes: attacks, spells and script damage.
- A row without a `BuffID` cannot carry the factors: `illusion_spawn` logs `has no BuffID, its illusion deals and
  takes normal damage`.

## Dispel

A dispel (`S_DispelUnitMagic`, Purge, Abolish Magic) removes the buff with `STATUS_REMOVE_DISPEL`. The status's
procedure is the casting ability's (`CAbilityMirrorImage`, `CAbilityItemIllusion`), whose `A_STATUS_REMOVE` calls
`illusion_dispelled`: it sets the illusion's BTLF to expire now, so the illusion dies through the timed-life path
at the next status update. It does not kill inside the removal callback, which is still walking the unit's
statuses. A buff that simply expires does nothing more; BTLF, with the same duration, is the clock.

Hostile dispels also deal their summoned damage (Dispel Magic DataB) to illusions, as to other summons.

## Not modelled

- Mirror Image's shuffle: the caster stays in place and the images appear around it.
- Effects that run before the damage lands (Bash's stun roll, `A_ATTACK_LANDED` listeners) still run for an
  illusion's hit.
- `UnitPauseTimedLife` on an illusion stops BTLF but not the buff, which then expires and takes the damage factors
  with it.

## Tests

`games/warcraft-3/game/tests/t_illusion.c`: stock `AIil` (0 dealt, 2 taken), a non-stock `AIil` alias (0.5 and 3,
5 s timer), a non-stock `AOmi` alias (2 images, 0.25 and 1.5), dispel against the copied unit, and bounty.
`games/warcraft-3/game/tests/t_misc_agi_illusions.c`: `IllusionsGet*Bonus` flags and hero `AgiMoveBonus`.
