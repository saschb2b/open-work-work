# Illusions

Mirror Image (`AOmi`) and Item Illusions (`AIil`, Wand of Illusion) make illusions through one function,
`illusion_spawn` in `games/warcraft-3/game/skills/s_mirror_image.c`. Mirror Image copies its caster around it; the
wand copies its target unit [beside the point ahead of that unit](summon-spots.md), for the caster's player.

## What an illusion is

| Property | Where |
|---|---|
| `AI_ILLUSION` in `aiflags`; `owner` is the caster | `illusion_spawn` |
| Copies the class, Hero level and skills, life, mana, colour and facing of the unit it copies; holds no items | `illusion_spawn` |
| `GetUnitLevel` reads the unit type's level (5 on a level-10 Blademaster's image). The copied Hero level still drives stats. | `api_unit.h`, #1792 |
| Copies held attack, defense, attack-speed and move-speed bonuses when `MiscGame.txt` / `war3mapMisc.txt` sets `IllusionsGetAttackBonus`, `IllusionsGetDefenseBonus`, `IllusionsGetAttackSpeedBonus` or `IllusionsGetMoveSpeedBonus` (1 in retail melee `MiscGame.txt`, 0 in `Custom_V1`) | `illusion_copy_bonuses` |
| No food, experience or bounty, no Hero revival | `m_unit.c` reads `AI_ILLUSION` (`unit_award_bounty`, `G_GrantKillXP`, `hero_become_revivable`) |
| Dies when timed life runs out. The image is visible in the death callback and hidden at the next poll. | `unit_updatestatuses` calls `S_ExpireTimedLife` |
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
  Each landed primary hit still raises one zero `EVENT_UNIT_DAMAGED` from the image. Dispatch it at the
  factor check before returning. The 1.29.2 Mirror Image round in `hero-effects-orc.j` recorded 60 in 60 seconds
  (#1788). `wc3_image_events.*` checks the source, count and unchanged life.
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

## Mirror Image timing

Measured with `build/retail/mirror.j` (not committed; three Blademasters at levels 1 to 3, ordered by script from
standing, issue #1376) and `tools/parity/probes/image-spots.j`
([#3080](https://github.com/saschb2b/open-work-work/issues/3080)). Times are from the order:

| When | 1.29.2 | Engine |
|---|---|---|
| End of the `castpt` (0.3 s) | `EFFECT` and `ENDCAST`, no `FINISH`; no current order from then on; the Blademaster hidden | same, from `spell_cast_after` (an effect that ended its caster's order cut the cast) |
| `DataD` (0.5 s) after the effect | an illusion for every spot, the Blademaster's own included, hidden at its place; each enters its regions now, in the circle's order | same, `mirror_image_make` |
| That plus the missile's flight | each image shown and its `SUMMON`: 51 to 93 away at 0.81 s, 142 and 152 away at 0.92 and 0.99 s | each image at `DataD` + distance / `Missilespeed` (profile, 1000), on the first frame past it |
| About 0.68 s after the effect | the Blademaster shown at its spot (176 to 179 away), issued `stop`, then a `SUMMON` naming no unit; the illusion that held the spot is gone without an event | the Blademaster's own missile lands the same way: shown, unpaused, issued `stop` (over at once), then that `SUMMON` (player-unit form); the illusion is freed |

`CAbilityMirrorImage` sends one `mirror_image_think` thinker per spot, each with its place in its channel's `origin` and
its number in `phase`; the Blademaster's names him (`goalentity`). At `freetime` (`DataD`) the first of them makes the
illusions, hidden and paused, and each thinker gets its own: as `goalentity`, or for the Blademaster's as the channel's
`target`. Then the thinker turns into a fixed-point projectile (`MOVETYPE_FLYMISSILE`, `AI_PROJECTILE_FIXED_TARGET`)
with the profile's `Missileart`, flying from the hidden hero at `Missilespeed`; `mirror_image_missile_move`'s endfunc
lands it on arrival. While the Blademaster's flies, the Blademaster is hidden (`RF_HIDDEN`) and paused. A row without
`Missilespeed` lands at `DataD`; one with neither lands everything at the effect. Before, an image was made as its
missile landed, so a script saw it enter and be summoned in one.

### While it is hidden

What 1.29.2 lets happen to the Blademaster from the effect until its own missile lands, about 0.7 s in a stock game
([#3342](https://github.com/saschb2b/open-work-work/issues/3342)). Measured with
`tools/parity/probes/input-mirror-select.j` (the player) and `mirror-hidden.j` (a script) on a map whose `DataD` is 4 s:

| What | 1.29.2 |
|---|---|
| Selected by its player, alone or with others | stays selected, no selection event |
| Selected by another player | leaves that selection for good, no event |
| Its panel and card | name, level, damage and items, "Invulnerable" for its armor, no command button |
| A control group's key, a box, F1 | do not select it |
| A script's `SelectUnit` | raises the selected event 0.2 s later, selects nothing |
| Its player's right-click, Shift right-click, H, W and S | nothing, no event |
| S with a Footman that leads the selection | the stop event of both |
| A click on a potion in its bag | nothing |
| A right-click on it, then a click on the ground | "Unable to drop this item.", the potion stays |
| A script's move, smart, attack, holdposition, windwalk, mirrorimage, `UnitUseItem` | false, no event |
| A script's stop | true with its event, changes nothing |
| `SetUnitPosition` | a stop with its event, then the move; it still lands round the place of the cast |
| `UnitDamageTarget`, `UnitDamagePoint`, an enemy's Storm Bolt | true, true and refused; no damage |
| `SetWidgetLife` | works; the images copy the life it has when they are made |
| Life and mana | do not regenerate |
| `IsUnitPaused` | false, unless a script paused it |
| `KillUnit` | the body shows up at its spot when the missile lands, the images come with the life it had before |

`S_MirrorImageHides` answers whether a unit is in this state: hidden, paused by the engine, and with its own missile
under way. The rest asks it: `G_SelectionLastsInside`, `G_ScriptSelectUnit`, `G_CollectCommandButtons`,
`S_SpellOrdersLocked` (`S_MirrorImageTakesStop` raises the stop's event), `G_InventoryCanDropItems`,
`S_UnitInvulnerable`, `G_HealthRegenRate`, `G_RunManaRegen` and `api_unit_paused`. Before, each cast dropped the
Blademaster from the selection, its orders were taken and carried out once it had landed, a script could hurt it, and
one that was killed stayed hidden and paused.

Tests: `wc3_mirror_image_hidden.*`. Only in 1.29.2, not in ours: `IsUnitSelected` answers true right after such
a `SelectUnit`, F1 raises the selected event though it selects nothing, `IsUnitSelected` stays true for the other player
whose panel and ring are gone, and a range enumeration finds the hidden body of one that was killed. Not measured:
whether 1.29.2 refuses the potion at the right-click, as ours does, or at the click on the ground, and a script's
`UnitDropItemPoint`, which ours refuses like its other orders.

### Spots

Measured with `tools/parity/probes/image-circle.j` (45 casts: 3 ranks, 9 facings, 5 places in the pathing cell;
[#3349](https://github.com/saschb2b/open-work-work/issues/3349)) and, for a `DataA` of 7, with `mirror3.j` (not
committed, #1483). The N spots of the images and the hero lie evenly on a circle of 128 round a centre 32 west and
64 south of where the hero stood, whatever its facing. The first is at the hero's facing + 90 degrees, the others follow
clockwise, and 1.29.2 makes the illusions in that order. Each spot is the middle of the 32-unit cell it falls in,
counted from the world's edge; on the edge of two cells it is the one towards the hero. A hero at (0, 0) got:

| Facing | 1 image | 2 images | 3 images |
|---|---|---|---|
| 0 | (-16, 48) (-16, -176) | (-16, 48) (80, -112) (-144, -112) | (-16, 48) (112, -48) (-16, -176) (-144, -48) |
| 45 | (-112, 16) (48, -144) | (-112, 16) (80, -16) (-80, -176) | (-112, 16) (48, 16) (48, -144) (-112, -144) |
| 90 | (-144, -48) (112, -48) | (-144, -48) (16, 48) (16, -176) | (-144, -48) (-16, 48) (80, -48) (-16, -176) |

A spot due 96 east falls on such an edge as well, and there 1.29.2's own rounding decides: it came out at 80 in four
casts and at 112 in three, ours is always 80. The hero takes a random one of the spots. `mirror_image_spot` computes
them, and each illusion stands on the free place nearest its own (`G_FindUnitUnstuckPosition`). Before, the circle began
at its top whatever the facing, so a Blademaster facing north had its first image ahead of it, not on its left.

### When the Blademaster goes

`RemoveUnit` on the Blademaster takes its images along (`image-spots.j`,
[#3350](https://github.com/saschb2b/open-work-work/issues/3350)): each dies within the call, its death event naming no
killer, is hidden at once and is gone 2.0 s later (`S_MirrorImagesGo`, `G_SpendUnit`). `KillUnit` on it leaves them to
fight on, and so does either on the bearer of a Wand of Illusion or on the unit the wand copied. Before, the images of
a removed Blademaster stayed for the rest of their time.

## Not modelled

- Mirror Image's spots past 8 (a `DataA` above 7) follow the same circle unmeasured, up to 16.
- Mirror Image's landing times are `DataD` plus the straight flight, to the 100 ms frame: a missile takes its first
  step on the frame it leaves (`SV_Physics_Toss` from `mirror_image_think`), so the spot 72 away lands at `DataD`
  as in 1.29.2, and the farther ones 0.1 s later, where 1.29.2 spread them over 0.60 to 0.71 s.
- Effects that run before the damage lands (Bash's stun roll, `A_ATTACK_LANDED` listeners) still run for an
  illusion's hit.
- `UnitPauseTimedLife` on an illusion stops BTLF but not the buff, which then expires and takes the damage factors
  with it.

## Tests

`games/warcraft-3/game/tests/t_illusion.c`: stock `AIil` (0 dealt, 2 taken), a non-stock `AIil` alias (0.5 and 3,
5 s timer), a non-stock `AOmi` alias (2 images, 0.25 and 1.5), dispel against the copied unit, and bounty.
`games/warcraft-3/game/tests/t_misc_agi_illusions.c`: `IllusionsGet*Bonus` flags and hero `AgiMoveBonus`.
`games/warcraft-3/game/tests/t_mirror_image_timing.c` and `t_mirror_image_hidden.c`: the landing, and the
Blademaster until then.
