# Warcraft III Attack Damage

See [Unit Stat Modifiers](unit-stat-modifiers.md) for the shared ledger and
damage-entry contracts used by attack, armor, spell, and direct damage effects.

## Contract

Open Work Work keeps normal WC3 attack damage in three layers:

1. `unitAttack_t.damageBase` + dice describe the permanent displayed range.
2. `unitAttack_t.temporaryDamageBonus` is added after the dice roll and is shown as a green/red `+N/-N` suffix.
3. `G_AttackDamage()` applies the target-facing attack-type/defense-type multiplier and numeric armor.

The ordinary Attack 1 path is:

```text
unit object data
  -> permanent runtime attack mutations (`ratx`, `ratd`, Hero primary attribute)
  -> roll `damageBase + NdS`, add rounded source contributions, then temporaryDamageBonus
  -> attack-type x defense-type multiplier
  -> numeric armor
  -> `T_Damage`
```

Melee resolves the target-facing stages at the damage point. Missile attacks roll damage and snapshot the selected attack type at launch, then apply that type against the target's current defense and armor at impact. Thus in-flight target defense/armor changes affect the hit while a target morph or later attacker order cannot replace the launched attack slot. Before that normal impact path, a basic missile may be consumed or retargeted by the Defend projectile reaction. Spell missiles provide their own `currentmove/endfunc` and do not enter this physical-attack/Defend-missile branch.

`WPN_MBOUNCE` shares the ordinary physical missile launch path. Its weapon data alone can
chain hits after a successful primary impact. [Moon Glaive](moon-glaive.md) also supports
an extra researched bounce. Secondary hits currently resolve immediately at primary impact.

The [tower benchmark](tower-defense.md#tower-benchmark) compares all eight weapon types with
eleven attack effects in 1.29.2. A direct Corruption hit already takes the reduced armor.
A splash missile shows the same buff without the armor reduction. Orb of Fire on a splash
missile replaces the weapon rings with its own `Area` and `DataA`. For innate Fire, Frost,
Venom and Corruption orbs on bounce or missile line weapons, retail registered five starts
and no hits in six seconds on both Guard Tower and Archer copies. Innate Venom on normal
and instant weapons did the same. A held Orb of Venom also supplies a separate `Apo2` ability.

`WPN_ARTILLERY` shares the physical projectile launch path instead of falling through the melee resolver. The unit-level authored `minRange` is a real dead zone: nobody starts a shot at a target inside it and nobody steps back from one ([an attack that cannot hit](script-orders-at-targets.md#an-attack-that-cannot-hit)). At the attack damage point an artillery or `WPN_ALINE` unit target is converted to a fixed point at the target's release-time position with zero velocity lead (ignoring `MissileHoming`, measured in 1.29.2, see [missile flight](missile-flight.md#artillery-and-missile-splash-aiming-measured-in-1292)): the missile flies the 2D planar distance to that snapshot even if the original unit moves afterward, takes its first flight step at release, and interpolates moving splash victims to the sub-tick impact fraction. The projectile snapshots its attack type, splash bands, factors, and matching `splashTargs` mask at launch, so later orders or target selection cannot change impact behavior. Impact then applies those values around the fixed point. If the original unit target is still inside the blast, it retains the ordinary primary-hit pipeline; if it moved clear of the blast it takes no damage. Secondary victims (and all victims of Attack Ground, which has no primary unit) receive physical splash damage without duplicating primary-only orb/lifesteal/cleave behavior. `CmdAttackGround` uses the same point-target projectile/splash path and is exposed only for the implemented `WPN_ARTILLERY` and `WPN_ALINE` classes. Attack Ground approach/retreat steps consult Move-owned `S_UnitCanTranslate` (immobile, Cyclone, Roots, Ensnare, Purge pause) every tick: a locked unit holds its firing point without translating or cancelling, and still fires in-range points.

`WPN_MSPLASH` uses that same server-owned missile launch/presentation pipeline,
with the transformed Demon Hunter (`AEme`, `Edmm`) as the stock example.
The selected attack's `MissileHoming` flag determines its aim. Homing shots follow the target.
A non-homing shot stores its aim in `channel_t.origin` at release. For a moving unit,
`splash_aim` projects its current heading and speed to the first straight-line intercept.
The shot still lands there if the target stops, changes direction, dies or disappears.
The launch snapshots raw damage, attack type, three splash radii and
medium/small factors, and the authored `splashTargs` mask from the selected
Attack 1/2 profile. The transformed unit's own `Missileart`, `Missilespeed`,
and launch offset select projectile appearance, speed, and origin rather than
hardcoded Demon Hunter asset names; stock Demon Hunter missile art resolves to
`Abilities\Weapons\DemonHunterMissile\DemonHunterMissile.mdx`. Secondary
victims are those the weapon's [splash target list](#splash-target-lists) admits. The primary
victim uses the normal attack-hit pipeline once. A primary that moves clear of a non-homing
blast takes the outer-ring share. In the [Wintermaul probe](tower-defense.md) the two displaced
scouts took 1.5 and 2.25 damage when the full hits were 6 and 9. The original unit's spawn
time protects a reused slot. Only artillery supports Attack Ground. Ordinary single-target
missiles still home and projectile motion is straight even for a visual `Missilearc`.

Item Armor Bonus (`AIde`) on a unit contributes its own rank's DataA through `A_ARMOR_BONUS`.
The ability dispatcher counts each alias once, including abilities present at spawn.
Only inventory pickup and drop change the temporary armor ledger. In Element TD, removing
the creep's innate ability previously subtracted rank one from a ledger that had never received it.

Positive damage that leaves a unit with less than `UNIT_MIN_LIFE` (0.405014) is lethal, as for
`SetUnitState`. Check before the flee response and again after damage callbacks, which can
change the unit's life. An item or a destructable [dies under 0.401](widget-death-events.md#its-life).

`T_Damage()` ignores targets whose life is already zero, and `unit_die()` is a one-shot transition once `SVF_DEADMONSTER` is set. This matters for simultaneous or near-simultaneous missile impacts: only the first lethal hit may publish WC3 death events, so map-authored death/loot triggers cannot run twice for the same corpse.

### Splash target lists

`UnitWeapons.slk` `splashTargs1`/`splashTargs2` (object data `ua1p`/`ua2p`) say who a weapon's splash reaches. The
cell is target-list text like `targsN`, not a number, and it differs from `targsN` on most splash weapons:

| Unit | `targsN` | `splashTargsN` | Result |
|---|---|---|---|
| Mortar Team, Demolisher, Meat Wagon (`hmtm`, `ocat`, `umtw`) | `ground,debris,tree,wall,item,ward` | `ground,structure,debris,tree,wall` | cannot aim at a building, but the shell hurts the one beside the impact |
| Cannon Tower (`hctw`) | same | `ground,structure,debris,tree,wall,notself` | as above |
| Chimaera attack 2 (`echm`) | `ground,item,ward,structure,debris` | `ground,debris` | aims at buildings, splash hurts only ground units |
| Frost Wyrm (`ufro`) | `ground,structure,debris,item,ward` | `ground,air,structure,debris,enemy` | the ground attack's splash reaches air units, enemies only |
| Red Dragon (`nrwm`) | `ground,structure,debris,item,ward` | `ground,structure,debris` | names no side: its own units beside the target burn too |

`NormalizeWeaponTargetMasks` (`g_metadata.c`) parses the text into `UnitWeapon_t.areaTargets`: unit types as the
common.j `WC3_TARGET_FLAG_*` bits, the sides (`enemy`, `neutral`, `friend`, `allies`, `player`) as `WC3_SPLASH_FLAG_*`
above them. The projectile carries that mask in `artillery_t.area_targets`, and `artillery_splash_target_allowed`
(`s_attack.c`) is the one filter of both the artillery and the missile-splash ring and of the Impaling Bolt line:

- A victim needs a type the list names. A list with a side token needs one of its sides to fit; a list naming no side
  reaches every side, the attacker's own included (the siege weapons, the Chimaera, the dragons). Sides are the
  spell rule's (`S_SpellIsEnemy`, `S_SpellIsFriend`, a `kPlayerTypeNeutral` owner). Destructables have no side.
- The unit the attack was aimed at needs only a type from `targsN` or the list, whatever its side: a Mortar Team may
  attack a ward, which its splash list leaves out.
- The attacker never takes its own splash, so `notself` adds nothing. Whether retail lets a list without `notself`
  hurt the attacker (a Doom Guard `nbal` splashing at melee distance has `ground,structure,debris,air`) is not
  established; Warsmash's `CUnitAttackMissileSplash` excludes the source outright.
- A weapon with rings and no list (`_`: only the Hydra `nehy` among stock rows, and profiles built in code) keeps the
  earlier rule: its own `targsN` types, and enemies only around a homing missile. What retail does there is not
  established either.

Until this was parsed the column was read as an integer, every stock row came out 0 and fell into that last rule.
Tests that set `.areaTargets` numerically could not show it; `t_splash_targs.c` parses stock-shaped rows. To read
the retail column: `build/bin/mpqtool -data "<Warcraft III folder>" cat 'Units\UnitWeapons.slk'`.

### Defend projectile reaction

An active `Adef` target may react to a basic ranged attack before the ordinary
hit resolves. Data F is a 0..100 chance and is gated by
`Misc.DefendDeflection`. Piercing uses Data G as the successful-deflection
damage-taken factor; Magic/Spells uses Data H. A unit-source success retargets
the same missile edict to its original owner and sets
`projectile_reflected`, preventing a second return. A building-source success
consumes the missile rather than reflecting it into the structure. The flag and
projectile target/owner references cross save/load, so a return flight remains
semantically the same after loading.

Defend rolls Data F twice for an arrow (#1763). Once at the missile's impact (`defend_projectile_reaction`), and a
success sends the arrow back. Once more as a Piercing or Magic hit lands (`S_DefendDeflectsHit` from
`attack_hit_lands`, instant and melee hits too), and a success blocks the hit without a return. A deflected hit
deals its Data G/H share as non-attack damage. With the stock 0 it fires `EVENT_UNIT_DAMAGED` with 0 from the
attacker, and the victim answers as it would any hit (`T_DamageDeflected`). 1.29.2, six Archers on Footmen with
Defend (`tools/parity/probes/defend-deflect.j`, 122 arrows): 52% read 0 and 28% came back, which is
0.3 + 0.7 × 0.3. A Footman took 3.63 a hit, against 15.18 for a plain one. Before the fix ours rolled only at the
missile, fired nothing for a deflected arrow and took 7.51 a hit. Tests: `wc3_defend_deflect.*`.

The Footman owns the return (#1939). Keep the arrow's launch type for damage and the event, and track the
original shooter's spawn time in the channel target so a reused slot cannot receive the return.
To isolate the multiplier, run `defend-deflect.j` with `UnitRemoveAbility(dd_a[i], 'Aegr')` after creating
Archers 0–2. In 1.29.2 the 15 returns to those Archers dealt 12, 12.75 or 13.5 (Piercing × 0.75 against Medium).
The 19 returns to Archers 3–5 dealt 7.80, 8.29 or 8.77. Elune's Grace (`Aegr`, Data A 0.65) accounts for the
remaining factor. Both groups reported their Footman as source. Ordinary melee hits were 18 or 19.5.
`wc3_defend_return.*` forces the return of a 16-point arrow.

Basic projectiles snapshot `missile->owner_spawn_time` at launch. Validate the
owner's incarnation before dispatching `S_UnitProjectileHit` or resolving an
artillery blast: Defend can apply partial damage inside its reaction, before
the ordinary hit calculation. A check after that callback permits damage and
reflection from a recycled attacker. The regression
`wc3_spell.defend_rejects_recycled_projectile_owner_before_reaction` uses a
guaranteed deflection and nonzero DataG, asserting teardown with no HP loss.

## Runtime Attack Fields

`edict_t.unit_state->attack1` and `attack2` are mutable copies of `UnitWeapons.slk` data. Target validation checks both authored target masks without changing either profile. Attack timing, projectile setup, and damage select the compatible profile from the current target, leaving both authored runtime copies in their original slots. Candidate scans and repeated target validation are read-only, so their traversal order cannot change the active weapon.

For each `unitAttack_t`:

- `damageBase`: permanent base used by the HUD range and roll.
- `numberOfDice`, `sidesPerDie`: `NdS` random component.
- `permanentDamageBonus`: permanent modifier ledger used to survive Hero stat recomputation (for example `ratx`).
- `temporaryDamageBonus`: item/temporary modifier added to each roll but not folded into the base range.
- `cooldown`, `damagePoint`, `backswingPoint`: attack-cycle timing.
- `range`, `rangeBuffer`: true weapon range, and how far a pending melee or ranged windup still reaches (`range + rangeBuffer` in 1.29.2 for mobile units and immobile towers alike, #1149, #2014, #2816). Immobile structures auto-acquire only within true base range, even while cooling down. The creep guard's target switch also reads the buffer (not measured).
- splash metadata (`Farea`/`Harea`/`Qarea`, `Hfact`/`Qfact`, `splashTargs`) is consumed by fixed `WPN_ARTILLERY` and homing `WPN_MSPLASH` paths; `WPN_MBOUNCE` chains secondary hits immediately and currently lacks secondary missile presentation, while line attacks remain a gap.

### Chase range and attack timing

Direct Attack continues to use the compatible runtime Attack 1/Attack 2 profile selected for the current target. The weapon cooldown starts with the swing. A melee windup keeps its hit while the target stays within range plus `rangeBuffer`, and cancels only past that ([#1149](https://github.com/saschb2b/open-work-work/issues/1149)). In 1.29.2 a target moved away after `EVENT_UNIT_ATTACKED` still took the hit at 380 between centres with the stock buffer of 250, and not at 400. With a buffer of 100 the edge was 240 and 260, and with 0 it was 140 and 160 (collisions 32 and 16, range 100; `t_melee_reach.c`). A swing still starts only within true range, and a ranged windup rechecks true range before it fires.

After the hit or the shot the attacker stands out its backswing, then chases a target beyond true range at once,
during the cooldown, and stops inside true range (`tools/parity/probes/attack-cooldown-chase.j`, `t_cooldown_chase.c`).
In 1.29.2 a Rock Golem (range 100, RngBuff 250, cooldown 1.35, damage point and backswing 0.3) whose Peasant was
put 200 beyond its edge at the hit walked from 0.3 to 0.35 s after it, stopped 95 away and swung on cooldown at
1.05 s. A ranged troll (range 500, RngBuff 250) put 600 away stopped at 494. Open Work Work used to count the buffer
as range while the weapon cooled, so the Golem stood out its cooldown, and on Lost Temple the fleeing Peasant lived
until 7.7 s (1.29.2: 5.3 s; now 5.6 to 5.9 s, the rest is the Golem's later first swing). A long attack animation
does not cut the backswing short. Cooldown state and its remaining timer survive a chase transition, including a
canceled windup. The later attack-animation end callback preserves the swing-start deadline instead of restarting
`cooldown - damagePoint`, so a long animation tail does not extend the cooldown. Ensnare's forced melee-range rule remains authoritative and does not receive the normal range buffer.

A swing starts only once the attacker faces its target within 0.2 radians (11.46 degrees), on the 0.03 s movement update after the one that turned it there; until then it turns on the spot at its `turnRate` an update while the cooldown keeps running ([turn before a swing](attack-swing-rate.md#turn-before-a-swing), #1560). 1.29.2 ships `Units\MiscData.txt` `AttackHalfAngle=0.5` ("half angle in radians that a unit must meet to be facing his target"), but its swing gate does not read it: a map's `war3mapMisc.txt` with `AttackHalfAngle=1.0` changed nothing while the same file's `ReactionDelay=0` took effect. What else the key controls is unknown; the engine does not load it. Structures and rows without `turnRate` (wards) attack in any direction. [The facing gate](group-attack-chase-gaps.md#attack-facing-gate-and-turn-animation) has the transitions.

Before melee damage or a projectile is committed at damage point, the target is rechecked against `range + rangeBuffer` (measured in 1.29.2 for melee, mobile ranged/artillery, and immobile towers). A target that enters `minRange` after the swing began is still shot at (`min-windup.j`, #3083). One that escapes past `range + rangeBuffer` during windup cancels the pending launch and returns the attacker to chase (or, for an auto-attacking immobile tower, immediately retargets the next in-range enemy on its cooldown cadence); a projectile already launched remains owned by the projectile system.

Runtime attacks now retain the authored `backSw1`/`backSw2` value as `backswingPoint`. Direct Attack and Attack Ground post-damage recovery wait for whichever gate is longer: remaining weapon cooldown (`cooldown - damagePoint`) or authored backswing. This prevents custom data with backswing longer than the remaining cooldown from starting the next swing early. The attack animation's end does not hold the next swing: a melee swing whose animation outlasts both gates starts the next one when they run out ([how often a unit swings](attack-swing-rate.md)). Attack profile timing/range fields and the active cooldown marker and timer are included in game saves.

The displayed permanent range is:

```text
min = max(0, damageBase + numberOfDice)
max = max(0, damageBase + numberOfDice * sidesPerDie)
```

A temporary bonus is rendered separately, for example `12 - 18 +3`.

How far an attack reaches a building, and how far a melee swing reaches in 1.29.2, is measured in
[attack reach](attack-reach.md).

## Damage Roll

`attack_roll_dice` in `skills/s_attack.c` uses one `G_Rand()` draw per nonzero-sided die.
`attack_launch_damage` builds the ordinary weapon hit at the damage point.

```text
white = damageBase + sum(random(1..sidesPerDie))
raw = white + sum(round(white * source)) + temporaryDamageBonus
```

Malformed zero-sided dice contribute `+1` rather than taking modulo zero, matching the current Warsmash edge behavior.

The physical projectile's saved `damage` carries this amount. A direct melee or instant attack passes it straight to
`S_ResolveAttackHitTyped`. Neither path reads equipment or these five sources again at impact.

### Hit resolution order

`S_ResolveAttackHit` runs Evasion first, then Curse miss, the [high-ground miss](#high-ground-miss) (each showing
the [miss text](#miss-text)), damage bonuses, and Bash. Evasion (`S_EvasionRoll`) and Bash resolve the owned alias plus rank
through `S_ResolveAbilityAlias` (native `abilList`, runtime-added honoring
removals, ranked hero slots, authored `code=` mapping) and read chance/bonus
from the alias row — so creep `ACes`/`ACev` (100% evade) and `ACbh` work
instead of only base `AEev`/`AHbh`. Critical Strike keeps its explicit
`ACct` fallback. Tests use 0/100 chances; low-percentage rolls are not
asserted probabilistically.

Bash's bonus is not part of the attack: it is spell damage of its own (`ATTACK_TYPE_NORMAL`, a magical damage type,
through `G_ScriptDamageAmount`), dealt just before the attack's, so a damage trigger sees two events. 1.29.2
(`tools/parity/probes/bash-types.j`, Mountain Kings with Bash 3) read the bonus as 25.000 on a Footman at armor 0
and at armor 10 and on a Medium Rifleman, 17.500 on a Paladin (Spells against Hero, 0.7), and fired no bonus event
on a spell-immune Dryad. The exact magical damage type remains unmeasured. `wc3_bash_own_event.*` covers the order,
armor, the Medium and Hero targets and immunity (#1711).

For #2045, `bash-end.j` sets Bash's chance to 100% in the map and polls every 0.03 s.
The Dryad still gets the stun (`BPSE`). `UNIT_TYPE_STUNNED` stays false even on the
surviving Footman, so it cannot distinguish these cases. On the 20-life Footman
the 25 damage bonus is the only damage event and no stun appears. Generate the
level-one `Hbh1` override locally and import it with the probe.

```sh
python3 -c 'from struct import pack
from pathlib import Path
Path("build/bash.w3a").write_bytes(pack("<II4sII4sIIIfII", 2, 1, b"AHbh", 0, 1, b"Hbh1", 2, 1, 1, 100.0, 0, 0))'
python3 tools/oww.py parity tools/parity/probes/bash-end.j --import war3map.w3a=build/bash.w3a --record
```

A paused unit (`PauseUnit`, `UNIT_FLAG_PAUSED`) never evades. 1.29.2 (`tools/parity/probes/combat-procs.j`, Footmen on
Demon Hunters with Evasion 3) landed 165 of 170 swings on paused ones, the rest still in the air at the end, and 126
on ones on hold position. `wc3_paused_evasion.*` covers it (#1712).

A paused unit loses Hardened Skin too (`S_HardenedSkinDamage`), but Thorns Aura and Spiked Carapace keep returning
damage. 1.29.2 (`tools/parity/probes/paused-defences.j`, a Footman's 12-13 on armor 0): a paused Mountain Giant with
Hardened Skin researched took 18.0-19.5 (Medium, 1.5) and the unpaused one 1.5-4.5. A Footman attacking a paused
Keeper of the Grove (Thorns Aura 3) or Crypt Lord (Spiked Carapace 3) took back 3.6-3.9 or 4.2-4.55 of each hit, as
from the unpaused ones. `wc3_paused_hardened_skin.*` covers it (#2088).

### Hardened Skin

Hardened Skin (`Assk`, `Ansk`; `S_HardenedSkinDamage`) takes `DataC` off a hit, and a hit the reduction eats whole
becomes `DataB`; a hit above the reduction keeps what is left, even below `DataB`. 1.29.2 (#2186):

| Raw hit (12 off, at least 3) | 1, 2, 4, 12 | 12.5 | 13 | 14.9 | 20 | 40 |
|---|---|---|---|---|---|---|
| Left (`tools/parity/probes/hardened-skin-floor.j`, Chaos attack damage, armor 0) | 3 | 0.5 | 1 | 2.9 | 8 | 28 |

Script attack damage (`G_ScriptDamageAmount`) reduces before armor, and its 1-point floor does not lift what Hardened
Skin left (0.5 of 12.5). `wc3_hardened_skin_order.*` covers the rule and the remainder.

It reduces `DAMAGE_TYPE_NORMAL` only, and not a hit by the giant's own player; an ally's hit is reduced. 1.29.2 took
53.23 of a 100-point Piercing attack by an enemy or an ally, 60.48 by its own player, and 75.00, the attack type's
share alone, with MAGIC, UNIVERSAL or ENHANCED (`tools/parity/probes/grace-stack.j`, #3084).

#### Where it falls in a weapon hit

1.29.2 adds flat bonuses to the roll, multiplies the critical hit and then subtracts Hardened Skin once.
Armor and attack type also apply after the flat bonuses.

- `tools/parity/probes/paused-defences.j`: a Footman's 12 and 13 (Normal) dealt 4.5 and 1.5 to a Medium Mountain
  Giant, 3 and 1 times 1.5. The probe's `xy` rows sample both positions and the defender's current order
  inside each damage event (#2188). All paused pairs took 30 hits in 40 s in both engines. In 1.29.2 the
  unpaused Keeper and Crypt Lord had Move (851986) on all 25 hits each. The Mountain Giant had Move on 10,
  Attack on 14 and Taunt on two. All three already had Move at the first hit. Native showed no order at
  the first hit and recorded 29, 19 and 20 hits respectively. For example, the Keeper went from
  (-800, -2500) to (-783, -2364) by the second hit in retail and to (-720, -2192) here.
  Removing `Aatk` does not make these stationary cooldown controls.
- `tools/parity/probes/bonus-order.j`: Searing Arrows 3 (+30) dealt (roll + 30) - 12 = 22-28 to the giant, so Hardened
  Skin reduces the bonus with the roll; on a Footman with armor 10 it dealt (roll + 30) x 0.625, so armor reduces the
  bonus. The 16 and 44 critical hits did not establish the order. The intended fixed rolls used weapon index 0,
  which changes nothing in 1.29.2. The unarmed defenders wander after about 17 s (#2188). Read the early
  rows against the plain controls. Its Claws of Attack row measured nothing (a Footman has no inventory).
- For #2538 use weapon index **1**, a 1 by 1 die and base damage 19 or 98. Give a level 10 Pit Lord a copy of
  `AOcr` with `Ocr1` set to 100 and `Ocr2` to 2 or 4. Record the first damage callback on an unpaused, disarmed,
  zero-armor Mountain Giant after researching `Rehs`. Plain hits were 8 and 87, doubles 28 and 186, quadruples
  68 and 384. Learning Great Cleave rank 1 changed none of them. A Blademaster with the stock rank 3 multiplier
  and guaranteed chance also dealt 68 and 384. See `wc3_critical_skin.*`.

### What a unit takes of a hit

`S_DamageTaken` (`skills/s_damage_taken.c`) is what a unit's own abilities leave of a hit by its attack type. They meet
every kind of damage: a script's with the attack flag or without, a weapon's with its splash and bounces, a spell's and
a burn's ticks. Measured in 1.29.2 with `grace-damage.j` and `grace-stack.j`
([#3084](https://github.com/saschb2b/open-work-work/issues/3084)):

| Ability | Piercing | Magic | Spells |
|---|---|---|---|
| Elune's Grace (`Aegr`, made from `AIdd`) | 0.65 | 0.8 | 0.8 |
| Arcanite Shield (item `arsh`, `AIdd`), each one held | 0.7 | 1 | 1 |
| Defend (`Adef`) while it is up | 0.5 | 1 | 1 |
| Magic Defense (`Amdf`) while it is on, which also makes the unit spell-immune | 1 | 0.33 | 0.33 |
| Runed Bracers (item `brac`, `AIsr`), once however many | 1 | 1 | 0.67 |

The shares are Data A for Piercing and Data E for the other two, Data B for `AIsr`. They multiply: a Footman with
Defend, `Aegr` and `AIdd` took 0.2275 of a Piercing hit. A paused unit keeps them.

Anti-magic Shell takes the whole amount first. Three 100-point Thunder Bolts did nothing to a shelled Paladin, each with
a damage event of 0, and the fourth dealt 70. Then comes Hardened Skin, then the shares, then the 1-point floor of
what they left, then armor and the attack type: 1 and 1.5 Piercing took 0.65 and 0.98 of an Archer, and 100 took 34.60
of a Mountain Giant with Hardened Skin and `Aegr`, (100 - 12) x 0.65 x his armor and type.

```sh
python3 tools/oww.py test wc3-engine 'wc3_damage_taken.*'
python3 tools/oww.py parity grace-stack
```

A computer's Footman that a script hits has Defend up before the first hit lands in 1.29.2, and his Magic Defense is on
likewise. Ours puts Defend up only against a unit that attacks him with a Piercing weapon.

### How a weapon hit is built

Every weapon hit lands through `attack_hit_lands` (s_attack.c) with its raw roll and attack type (`attackHit_t`:
`S_ResolveAttackHit*` take the roll, a missile its launch-time attack type through `S_ResolveAttackHitTyped`, the
splash resolver the aimed unit's ring share of it). The engine uses these stages (#2217):

1. the launch amount includes Trueshot Aura, Command Aura, War Drums, Roar and the Soul Burn deduction.
   The separate `WC3_STATUS_MOD_ATTACK_DAMAGE_PERCENT` ledger still multiplies the incoming amount at impact.
   Locust Swarm keeps its combined fractional multiplier;
2. the flat bonuses are added: Black Arrow, Searing Arrows, Cold Arrows, an ability's attack bonus (Wind Walk's
   backstab);
3. critical strike;
4. Hardened Skin;
5. the timed item's flat bonus, then the unit's [own shares](#what-a-unit-takes-of-a-hit), the attack type, Demolish, ethereal and armor (`attack_damage_type`), times
   the miss share. Only the potion's placement relative to armor was measured.

Fragmentation Shards (`Afsh`, gated by `Rhfs`) deals a separate area hit after the Mortar Team's
shell (#2169). Measure from impact to the target's collision edge. Check `Area` first, then
`DataB`, then `DataA`. The stock small-damage ring lies inside the medium-damage ring.
In `tools/parity/probes/shard-rings.j` on 1.29.2, Heavy Footmen took only shell damage.
At zero armor the Siege factors for Medium and Unarmored give the following shard events.

| Distance to edge | Field | Rifleman (×0.5) | Priest (×1.5) |
|---|---|---|---|
| Through 100 | DataC = 25 | 12.5 | 37.5 |
| Over 100 through 250 | DataE = 12 | 6 | 18 |
| Over 250 through 275 | DataD = 18 | 9 | 27 |

At center distance 270 the Priest took 27 from shards alone. The larger Rifleman still took
shell splash and 6 from shards. At center distance 300 the Rifleman took 9 from shards alone.

1.29.2 (`tools/parity/probes/flat-bonus-armor.j`, defenders paused at fixed armor, armor 10 = x0.625, each bonus row
beside a plain control):

| Term | 1.29.2 | Before #2217 |
|---|---|---|
| Searing Arrows 3 (+30) | 0.625 x (roll + 30), 36.3-41.9 | 0.625 x roll + 30, 46.9-53.1 |
| Trueshot 2 with Searing 3 | 0.625 x (roll x pct + 30), 39.4-44.4 | (0.625 x roll + 30) x 1.2, 57-60 |
| Wind Walk 3 backstab (+100) | 0.625 x (roll + 100), 83.8-95.6 | 0.625 x roll + 100, 121-133 |
| Black Arrow 3 (+20), Cold Arrows 3 (+15) | 0.625 x (roll + bonus) | never fired (#2264) |
| Critical Strike x4 on a Hardened Skin giant | 4 x roll - 12 (fixed controls above) | the same |
| Claws of Attack +12 (an item's `AIat`), Orb of Fire +5 | 0.625 x (roll + bonus) | the same: they raise the unit's damage |

Fixed-roll checks for #2263 and #2264 use a paused armor-10 Footman and weapon 1 with base 39 and a 1 by 1
die. The first nonzero hit is 25 for a plain hero. Using `vamp` raises it to 32.5. Giving a Paladin `ANak`
leaves it at 25. On both engines a level-5 Dark Ranger ordered `blackarrowon` with Black Arrow 3 deals 37.5,
and a level-5 Priestess given `AHca` rank 3 and ordered `coldarrows` deals 34.375. The missing bonuses reported
in #2264 no longer reproduce. Retail also fires a zero-damage event before each arrow hit.

The fixed-roll controls in #2265 show that retail Trueshot counts the weapon base, primary attribute and dice. Trueshot,
Command Aura, War Drums, Roar and Soul Burn exclude Claws of Attack from their base. The positive terms also exclude
Searing Arrows. The held and dropped Claws gave the same first missile hit in flight, as did no Claws and a pickup
in flight. Roar added or removed mid-flight changed the next shot. Both terms belong to the launch snapshot in retail.
The former implementation used the live percent sum on a saved roll that already included equipment.

On a white roll of 41, 26% Trueshot and 16% Roar give 41 + 11 + 7 = 59. Rounding their sum would give 58.
Soul Burn I removes 21 for a 50% reduction. The implementation uses `roundf` for each source. Positive half ties
and duplicate providers remain unmeasured. Roar uses the applying ability's DataA at the rank saved on `Broa`,
with stock `Aroa` for a status with no source. The item test covers Claws. Other effects sharing
`temporaryDamageBonus` also sit outside the percentage basis.

Run `python3 tools/oww.py test wc3-engine 'wc3_attack_percent.*'` for fixed dice, changes in flight, a saved
projectile, impact defenses and melee secondary damage. The random rolls and timestamps in
`tools/parity/probes/flat-bonus-armor.j` cannot isolate rounding.

Secondary hits use two stages of the weapon hit (#2266):

- Thorns Aura and Spiked Carapace use the percent-adjusted roll times the hit share. Claws and Roar affect the return.
  Wind Walk's on-hit bonus, Hardened Skin, crit, the attack type and numeric armor on the primary do not. The return
  deals spell damage from the defender. Hero defense reduces it to 70%, numeric armor does not reduce it, and magic
  immunity blocks it. Rifleman and Priestess ranged attacks never get a return, including Searing Arrows.
- Cleave uses the percent-adjusted roll plus the flat on-hit bonuses, multiplied by the same crit and hit share as
  the primary. It bypasses Hardened Skin on the primary. A 99-point hit with 12 reduction still cleaves for 29.7 at
  rank 1, and its 2× critical cleaves for 59.4. The full fraction goes through the attack table for each secondary's
  defense type independently (#1842). Its numeric armor does not reduce Cleave. The primary takes 186 on that
  doubled 99-point roll after Hardened Skin.

`wc3_flat_bonus_order.*` covers the primary hit stages. `wc3_secondary_weapon_damage.*` covers the separate secondary
amounts, the return's source and immunity, and removal from a damage callback.

A physical attacker ordered to attack a Banished enemy accepts an attack-move to the enemy's position.
In the Lost Temple `combat-ethereal.j` control extended with order listeners, the Footman issued point order
851983 and walked without swinging. A compatible magic weapon retains the unit target. This affects explicit
orders only (#1758).

`S_AttackHitAllowed(attacker, primary, victim)` applies the Ethereal gate to primary hits, Moon Glaive bounce candidates,
Cleave victims, and Human weapon splash victims. Secondary effects carry the weapon selected for the primary target;
do not select a different magic weapon for an Ethereal secondary victim. These effects already receive mitigated primary damage,
so calling `G_AttackDamage` again would apply armor/type scaling twice. Keep the gate out of untyped `T_Damage`, which also serves
direct/scripted damage. Artillery splash already resolves each victim through `attack_damage_type` with its snapshotted attack type.
`wc3_spell.ethereal_secondary_targets_reject_physical_attacks` covers all three secondary paths, status removal restoring physical
damage, and a magic primary weapon accepting Ethereal victims. It runs with both Classic and TFT fixtures.

### Cleaving Attack area

Cleaving Attack (`ANca`, creep `ACce`; `attack_hit_cleave`) hits every other unit its targets field allows within a
circle of the ability's Area whose centre lies Area ahead of the attacker, toward its target; a unit counts when its
collision circle reaches the circle (centre distance minus collision at most Area, as for weapon splash). The circle
reaches far past the target and not beside the attacker. 1.29.2, three grids of paused Footmen (collision 31), each
cleaved on every swing or never, 229 of 229 fitting the rule:

| Probe | Attacker | Area | Footmen, cleaved |
|---|---|---|---|
| `tools/parity/probes/cleave-shape.j` | Pit Lord 120 from its target | 200 | 83, 23 |
| `tools/parity/probes/cleave-offset.j` | Pit Lord 80 from its target | 200 | 63, 26 |
| `tools/parity/probes/cleave-creep.j` | Overlord (`ACce`) 120 from its target | 150 | 83, 10 |

Moving the Pit Lord in moved the circle away from the target by as much, so the centre follows the attacker; the
Overlord's smaller Area shrank both the step and the radius. An attacker on its target's spot uses its facing
(not measured). `wc3_cleave_reach.*` covers it (#1729).

Each secondary recipient uses the primary weapon's attack type and its own armor type for the damage table.
In retail 1.29.2, a Pit Lord's Hero attack gave both Siege Engines half the Great Cleave damage at every rank,
with one at 0 armor and one at 10. The Archmage and the spell-immune Footman took the whole share, even when
the Footman had 10 armor. Numeric armor still applies to the primary hit through the ordinary weapon resolver.
The engine applies the type multiplier to its existing Cleave share. Sub-point differences before that multiplier
are tracked in #1663. `wc3_cleave_defense_type.*` covers the table, armor, immunity and an out-of-range target (#1842).

### High-ground miss

After Evasion, Drunken Haze and Curse (each an independent roll that cancels the hit), `S_ResolveAttackHitWithArrow`
rolls the high-ground miss (`attack_misses`, `attack_high_ground_miss`) with the game's seeded `G_Rand`.

| Part | Source |
|---|---|
| The chance, `ChanceToMiss=0.25` | Data: `Units\MiscData.txt`, commented "missile chance to miss if target is moving or on high ground"; World Editor's "Combat - Chance to Miss (moving or high ground)" |
| The damage factor, `MissDamageReduction=0.5` | Data: `Units\MiscData.txt` and `Units\MiscGame.txt`; World Editor's "Combat - Missed Attacks Damage Factor" |
| Only the high-ground half is active; a moving target is not harder to hit | Established retail behavior |
| High ground is the terrain's cliff level (`CM_GetCliffLevelAtPoint`), the target's above the attacker's; a hill raised without a cliff gives none | Established retail behavior |
| An Archer's missile and a Huntress's `mbounce` can miss uphill. A Rifleman's `instant` shot always lands (#1728). Misses by `artillery`, `msplash` and `aline` deal the reduced share (#2102). | 1.29.2, `tools/parity/probes/combat-attacks-2.j`: 124 of 124 Rifleman shots up a cliff landed, 82 of 116 Archer arrows. See `tools/parity/probes/uphill-weapons.j` below. No ground unit carries `mline`. |
| A flying unit on either side (`TARG_AIR`) counts as level ground | Established retail behavior |
| A miss deals nothing; an area weapon lands anyway and deals the factor's share ([Missed area attacks](#missed-area-attacks)) | Established retail behavior |

`G_InitMissConstants` (`g_main.c`) loads both keys into `game.constants.missChance` and `missFactor`, held to 0..1,
and a map's `war3mapMisc.txt` overrides them. A data set without `ChanceToMiss` has no miss; no stock value stands in.
The roll is made only when the conditions hold, so level ground draws no random number.

`uphill-weapons.j` (#2102) has four units of each type on level 2 attack paused Footmen on level 3 for 40 s,
450 units away for the three area weapons and 220 for the Huntress,
beside the same pairs on level ground. Each hit on its own target that fell below the level-ground minimum was a miss
at half damage:

| Weapon (unit) | 1.29.2 | Open Work Work |
|---|---|---|
| `artillery` (Mortar Team) | 8 of 44 hits at half | 10 of 44 |
| `msplash` (Lightning Lizard) | 31 of 107 | 23 of 106 |
| `aline` (Glaive Thrower) | 13 of 48 | 14 of 48 |

On level ground none fell short. For the Huntress (`mbounce`, range 225), `CreateUnit` alone put both units on
level 3. Set the Huntress's Y to −2180 and the Footman's to −1960 on Lost Temple and check the levels at each
swing. Both engines logged 92 swings from level 2 to 3 and 92 from level 2 to 2. At the cutoff, 60 direct hits
had landed uphill in 1.29.2 and 57 here, against 88 on level ground in both. The last volley was still in flight.
Every direct hit dealt 16–18. Every 8–9 hit struck a neighbour, including on level ground. Count only rows
where the target name equals the attacker's name plus `-t` or the bounces look like half-damage misses.

Open Work Work's own choices, not retail evidence:

- Both positions are read when the hit resolves. A missile's attacker may have moved since the launch.
- Buildings and destructables on higher ground are missed like units.
- Only the hit the resolver is called for rolls. Moon Glaive bounces, Cleave and Human weapon splash follow a landed
  hit inside the resolver, so a missed hit has none of them.

`wc3_high_ground_miss.*` (`games/warcraft-3/game/tests/t_high_ground_miss.c`) covers it on a two-level test map with
Misc tables of its own: chance 1 uphill, level and downhill, a ranged instant weapon that never misses, melee, a flying attacker and
target, a missed artillery hit at factor 0.5 and 0.3, absent keys, and 2000 seeded shots at the stock 0.25.

### Missed area attacks

Every miss source, Evasion and Drunken Brawler, Drunken Haze, Curse and the high ground, resolves the same way in
`attack_hit_share` (`s_attack.c`), which answers the share of the damage the attack keeps: 1 when it lands, 0 when a
single-target weapon misses, and `game.constants.missFactor` when an area weapon misses, whose attack lands anyway.
The splash resolver (`resolve_splash_point_hit`: every projectile that carries an `artillery_t`, so `artillery`,
`aline`, `msplash`, an `mline` with a spill distance such as Storm Hammers, and the Destroyer's Orb of Annihilation
splash) rolls once,
against the unit the attack was aimed at, before any victim is damaged, and multiplies every victim's damage by that
share: the aimed unit, everyone in the rings, and the band behind a line weapon's target. The aimed unit then takes
the rest of the hit (`attack_hit_lands`: critical strike, bonuses, Bash, on-hit effects) without a second roll. A hit
on a unit that reaches `S_ResolveAttackHitWithArrow` directly rolls there and counts as an area hit when its weapon is
`artillery`, `aline` or `msplash`. At a share of 0 (`MissDamageReduction=0` from a map's Misc) the shell lands and
nobody takes damage or an on-hit effect.

| Part | Source |
|---|---|
| The factor, `MissDamageReduction=0.5`, for any missed attack, not only the high ground's | Data: `Units\MiscData.txt`; World Editor's "Combat - Missed Attacks Damage Factor" (`WESTRING_MISCVAL_MDRE`), which names no source of the miss |
| A single-target weapon that misses deals nothing | Established retail behavior |
| An area weapon that misses through Evasion, Drunken Brawler, Drunken Haze or Curse lands at the factor | Blizzard's [combat guide](https://classic.battle.net/war3/basics/combat.shtml), "Misses": splash units that get a "Miss!" from them "deal 1/2 damage to targets". This guide is the only evidence; the game's strings do not say it |
| The factor applies to the rings as to the aimed unit | The same guide: the 1/2 is "to targets", plural |
| Attack Ground never rolls, up a cliff as on level ground | Measured in 1.29.2, below |

Measured in 1.29.2 (2026-12-13), with the method of [pathing footprint](pathing-footprint.md#measured-in-1292): a
scripted copy of `(4)LostTemple.w3x` found cliff edges with `GetTerrainCliffLevel` and placed eight Mortar Teams of
player 0 on cliff level 2, 450 to 820 from a paused Knight of player 1 on level 3; fog off. Every hit was logged from
`EVENT_UNIT_DAMAGED` (`GetEventDamage`) and the Knight healed every 0.1 s.

| Group | Hits | Halved hits | Mean damage |
|---|---:|---:|---:|
| `attackground` on the Knight's point, uphill | 240 | 0 | 44.70 |
| `attack` on the Knight, uphill | 240 | 62 (25.8%) | 39.09 |
| `attackground` on level ground (both on level 3) | 240 | 0 | 44.41 |

A full hit dealt 40 to 49 and a halved one 20 to 24, so the target attack's misses are the 0.25 chance at the 0.5
factor, and a shot at a point never misses. `resolve_splash_point_hit` rolls only against an aimed unit, which
matches.

Open Work Work's own choices, not retail evidence:

- The roll is made against the aimed unit wherever it now stands, also when an artillery shell lands at a point it
  has left and its rings reach only others. A dead aimed unit makes no roll, and the shell lands whole.

`wc3_area_miss.*` (`games/warcraft-3/game/tests/t_area_miss.c`) covers it through the real splash resolver with a
ring factor of its own: an artillery shell evaded and one fired uphill deal half to the aimed unit and half the ring's
share to a unit in the medium ring, a missile splash evaded the same, a landed shell everything, an Archer's arrow
evaded or fired uphill nothing, `MissDamageReduction=0` nothing to anyone, and Attack Ground up the cliff everything.

### Miss text

Every miss the hit resolver has shows a floating "miss" over the attacker: the target's Evasion and Drunken Brawler
(`S_EvasionRoll`), Drunken Haze on the attacker (`S_BrewmasterHazeMiss`), Curse and the
[high-ground miss](#high-ground-miss) (`attack_misses`). `attack_hit_share` (`s_attack.c`) is the one place a hit
rolls, and it calls `G_AttackMissEvent` (`hud/hud_miss_text.c`) once for each miss, also for an area weapon's attack
that lands at the miss factor ([Missed area attacks](#missed-area-attacks)).

| Part | Source |
|---|---|
| The word, `MISS "miss"` | Data: `UI\FrameDef\GlobalStrings.fdf`, read with `UI_GetString("MISS")`, so a localized install shows its own word |
| The color, `MissTextColor=255,255,0,0` (alpha, red, green, blue: opaque red) | Data: `UI\MiscData.txt`, "missile 'miss' text tag data" |
| The lifetime and the fade, `MissTextLifetime=3`, `MissTextFadeStart=1` (seconds) | Data: `UI\MiscData.txt` |
| The rise, `MissTextVelocity=0,0.03,100` | Data: `UI\MiscData.txt`; [its unit](#combat-text-velocity) is measured |
| The text is over the unit that attacked, not over the unit it missed | Measured in 1.29.2: it [stands on](resource-gain-text.md#where-it-stands) the attacker's position (`input-gain-place.j`'s s7, #2139) |
| Every player who sees the attacker sees the text, its owner or not | Established behavior, not data |
| An area weapon that lands at the damage factor shows it too | Established behavior: Blizzard's [combat guide](https://classic.battle.net/war3/basics/combat.shtml) says splash units that get a "Miss!" deal 1/2 damage |

Nothing here is new on the wire: the text is the `TE_FLOATING_TEXT` of
[resource-gain text](resource-gain-text.md), written by the same `G_MiscFloatingText` (`hud/hud_resource_text.c`)
with the `Miss` key prefix. A data set without `MissTextColor`, `MissTextLifetime` or `MissTextFadeStart` shows no
text; no stock value stands in. A string table without `MISS` shows the key, as every `UI_GetString` lookup does.

Open Work Work's own choices, not retail evidence:

- "Sees the attacker" is `G_FowPlayerCanSeeEntity` when the hit resolves, for each connected player; the text is
  sent to those players only, so a player in the fog is not told where the unit stands. Observers see every one.
- The size is the gold text's 0.024 UI units: the data has no `MissTextHeight`.
- The text stays where the attacker stood, like the gold text; it does not follow the unit.

`wc3_miss_text.*` (`games/warcraft-3/game/tests/t_miss_text.c`) captures the network writes around the real resolver,
with a Misc table and a `MISS` string of its own and then the stock block: each of the five sources and the artillery
case send one message to each of two players at the attacker's place; a landed hit, a table without the keys, a player
who cannot see the attacker under fog and a disconnected player get none.

### Combat text velocity

Every floating text of `UI\MiscData.txt` (`Miss`, `CriticalStrike`, `ShadowStrike`, `ManaBurn`, `Gold`, `Lumber`,
`Bounty`) rises at its own `<name>TextVelocity`, read by `G_MiscFloatingText` (`hud/hud_resource_text.c`) and sent in
`TE_FLOATING_TEXT` as it stands. A combat text without the key shows nothing, as one without its color does.

| Measured in 1.29.2 (1600x900 window, 30 frames a second) | Key | Rise |
|---|---|---|
| A Blademaster's critical strike, `90!` in red over the Blademaster | `CriticalStrikeTextVelocity=0,0.04,100` | 35 px/s |
| A JASS text tag, `SetTextTagVelocity(t, 0, 0.04)` | | 35 px/s |
| A bounty's `+10` in gold | `BountyTextVelocity=0,0.03,100` | 26 px/s |

So x and y are the share of the viewport's height crossed per second (0.04 × 900 = 36; the game clock under Wine ran
about 2.5% behind the wall clock, from the 2-second JASS timer's spacing). The client multiplies by the canvas height
(`UI_BASE_HEIGHT`, `client/cl_tent.c`). The third value is 100 in every key and was not measured. The horizontal unit
is taken to be the same as the vertical one; every stock key has x = 0.

A text tag travels in `TE_TEXT_TAG`, whose velocities the client draws in canvas units a second, so
`G_TextTagPresentation` (`g_multiboard.c`) writes `SetTextTagVelocity`'s values times `UI_BASE_HEIGHT`. It sent them
as they stood until issue #739, and text tags rose 1/0.6 times too fast (`wc3_texttag_velocity.*`).

A Mountain King's Bash (`AHbh` with the chance at 100%: 25 bonus damage and a stun on every hit) showed **no** text in
the same run, although the data has `BashTextColor=255,0,0,255` (opaque blue) and the other `BashText*` keys: Bash
sends none. The probe was a script spliced into Echo Isles (`maptool -objects ... -obj AHbh.Hbh1:1=100
-obj AOcr.Ocr1:1=100`), the targets healed every 0.2 seconds, captured with `ffmpeg -f x11grab` from Xvfb.

A blow [out of Wind Walk](invisibility.md#wind-walk-lifecycle) shows its bonus in the critical strike's style.
[Where the texts stand](resource-gain-text.md#where-it-stands) was measured apart.

`wc3_combat_text.*` (`games/warcraft-3/game/tests/t_combat_text.c`) captures the writes: a table's own critical strike
velocity, both components; retail's critical strike (0.04) and miss (0.03); no text without the key; the gold text's
key and its 0.03 fallback; the places; Wind Walk's bonus; and a certain bash that lands its bonus with no text.

## Gameplay Constants

`InitConstants()` loads combat values from the active Misc data cache. `war3mapMisc.txt` is loaded after stock Misc files and can override them.

Relevant fields:

- `DamageBonusNormal`
- `DamageBonusPierce`
- `DamageBonusSiege`
- `DamageBonusChaos`
- `DamageBonusMagic`
- `DamageBonusHero`
- `DamageBonusSpells` (if absent, copy the active Magic row as Warsmash does)
- `DefenseArmor`
- `StrAttackBonus`
- `AgiDefenseBonus`
- `AgiAttackSpeedBonus`
- `DefendDeflection`
- `EtherealDamageBonus` (columns Normal, Pierce, Siege, Magic, Chaos, Spells, Hero; stock `0,0,0,1.66,0,1.66,0`)
- `EtherealDamageBonusAlly` (stock 0: an ally's damage to an ethereal unit skips that multiplier)
- `MagicImmunesResistDamage` (stock 1: script damage types pick what spell immunity blocks, and a Magic weapon does
  nothing to a spell-immune unit; see below)
- `ChanceToMiss` and `MissDamageReduction` (stock 0.25 and 0.5; loaded by `G_InitMissConstants`, see
  [High-ground miss](#high-ground-miss))

The defense-column order is:

```text
small, medium, large, fort, normal, hero, divine, none
```

Stock fallback values are retained only for missing data/bootstrap tests. In particular, ordinary attack classes deal `0.05x` to Divine while Chaos deals `1.00x`.

## Status panel attack and armor tooltips

The ordinary tooltip summaries are localized by the Warcraft UI strings for
stock attack and armor interactions. For each tooltip, the HUD checks the
runtime `G_AttackTypeDamageMultiplier` values against the shared stock fallback
table. If a map overrides any relevant row/column via `war3mapMisc.txt`, the
HUD **replaces** the fixed stock description with the actual multipliers,
shown as percentages for each defense or attack type; it does not append
correct numbers beneath an incorrect stock description. When the map also writes
that type's own text into `war3mapSkin.txt` `[FrameDef]` (`DAMAGETIP_*`,
`ARMORTIP_*`), the HUD shows the map's text instead, as 1.29.2 does: Pokemon
Defense FINAL renames every type that way. These percentages
are type multipliers **before numeric armor reduction** and do not represent
final damage after armor, Ethereal, or other status modifiers. `ATK_SPELLS`
uses its own active row. Normal armor's fallback explains its default neutral
matchups rather than copying Medium armor's text.

The info panel and armor tooltip title use the same presentation. In 1.29.2,
base armor rounds to the nearest integer with ties away from zero (Paladin
`3.9` shows `4`, and `−2.5` shows `−3`). The separate green bonus or red
penalty rounds to one decimal place. Whole modifiers display without a decimal,
and fractional modifiers retain their decimal after rounding (`+1.98` shows
`+2.0`). Devotion Aura on a Footman shows `2 +1.5` at rank 1 and `2 +3` at
rank 2. The rounding applies to display text only. Combat and `BlzGetUnitArmor`
use the full armor value. `wc3_armor_panel_value.*` covers these formats.

## Numeric Armor

Let `A` be `G_UnitArmorValue(target)` and `K` be `Misc.DefenseArmor` (stock fallback `0.06`).

For `A >= 0`:

```text
multiplier = 1 / (1 + K*A)
```

For `A < 0`, with `n = min(trunc(-A), 20)`:

```text
multiplier = floor((2 - 0.94^n) * 100000) / 100000
```

1.29.2 counts negative armor in whole points toward zero and stops at 20 (#1669,
`tools/parity/probes/combat-damage-table.j`, 100 Melee Normal damage from a script): -2.5 armor took 111.641 (`n` = 2),
and -30 took 170.989, the same as -20. Positive armor keeps its fraction (0.5 armor: 97.088). `S_ArmorDamageFactor`
(`s_attack.c`) is the one formula, for hits and for the armor tooltip's damage reduction. Test:
`wc3_negative_armor.*`. Changing `DefenseArmor` to `0.10` changed the loss from a 100-point Chaos hit
at +4 from 80.65 to 71.43. At −4 both settings yielded 121.92 in the event and 121.93 in life lost.
The [tower benchmark](tower-defense.md#tower-benchmark) measures these separately.

`G_AttackDamage()` applies:

```text
final = raw * DamageBonus[attackType][defenseType] * armorMultiplier
```

and preserves Open Work Work's existing minimum-one physical-hit rule.

### Damage is a real number

1.29.2 keeps the fraction of every hit (#1663, hero-effect probe with `EVENT_UNIT_DAMAGED`/`GetEventDamage`): a
Footman's 12 and 13 against 2 armor land 10.7 and 11.6, and Thunder Clap's 65 on a Hero (0.70) lands 45.5. So
the whole damage path is `float`, from `G_AttackDamage` through `S_ResolveAttackHit`, the on-hit modifiers
(critical strike, arrows, Feedback, Defend, Hardened Skin, Possession), `S_SpellDamage`, Mana Shield, Spirit Link,
Anti-Magic Shell and `T_Damage` to the life it takes. Only the rolled weapon damage is whole (dice). The floors
that remain: a weapon hit deals at least 1 after armor; the damage taken factor (Berserk) never lowers a hit below
`min(amount, 1)`, as script damage. Two rules that read as rounding are gone: Berserk's damage taken was rounded up
(`ceilf`) and a script's `BlzSetEventDamage` was rounded to the nearest point.

A spell passes its own amount with the fraction too (#3182). Three dozen handlers cut the data's number to a whole one
before they called `S_SpellDamage` or healed: a map's Fan of Knives of 12.5 a second dealt 12, a jump of Chain Lightning
that a stock Far Seer deals at 76.5 dealt 76 (`buff-splash.j`), and seven Footmen under Blizzard's cap of 150 took 21 for
21.4. A missile whose amount comes from the ability's row carries the cast's rank (`edict_t.resources`) and reads the row
as it lands. `games/warcraft-3/game/tests/t_spell_damage_fractions.c` holds 19 spells to it.

A queued `EVENT_UNIT_DAMAGED` carries the amount in `gameEvent_t.amount` and the JASS context's `eventAmount`
(saved, [save/load](save-load.md)); `GetEventDamage` reads it, or the live damage event's `damage` while the
synchronous damage events run. `value` still holds the whole number for the integer event natives.
`games/warcraft-3/game/tests/t_damage_fraction.c` covers the spell, the attack, a kill on a fractional sum, the
queued event and both save paths.

Stock Lich Frost Nova (`AUfn`) sends a zero notification to the primary target, then resolves the area hits, and
then deals the separate target hit. At rank one the primary Footman reads 0, 50 and 100. A primary Paladin reads
0, 35 and 70 after Hero spell mitigation. Area-only neighbors get one hit. The slow is present before the target
hit, even if a callback cancels the preceding area damage. All three primary callbacks name the Lich, and a
nested Frost Nova restores the enclosing damage callback's source and amount when it returns (#1798, #1788).

The Anti-Magic Shell pool is still a whole number (the status's data word): a fractional hit takes a whole point
off it.

`armor_value` is the derived/base armor plus tracked persistent modifiers. `permanent_armor_bonus` (research) and `temporary_armor_bonus` (items) are kept separately so `G_RecomputeHeroStats()` cannot erase them when Agility changes. `G_UnitArmorValue()` then layers timed status armor such as `Bdef` on top.

## Hero Attack Math

For heroes, `G_RecomputeHeroStats()` applies the active `Misc.StrAttackBonus` to the current primary attribute (`STR`, `AGI`, or `INT`) and adds `permanentDamageBonus` when rebuilding each runtime attack.

Current limitation: Open Work Work's `doodadHero_t` stores only total STR/AGI/INT, not Warsmash's separate base and bonus attributes. Therefore primary-attribute item/stat bonuses are still folded into the permanent damage range rather than displayed as a separate green primary-attribute damage bonus. `AIat` attack bonuses are separated correctly.

Agility attack timing uses:

```text
totalBonus = agility * Misc.AgiAttackSpeedBonus
clampedBonus = clamp(totalBonus, -0.90, +4.00)
divisor = 1 + clampedBonus
```

Both damage point and cooldown recovery are divided by that divisor. The same
shared accumulator also includes implemented status modifiers such as Bloodlust,
Frenzy, Unholy Frenzy, Cripple, Slow Poison, and Footman Defend Data D before
the Warcraft `[-90%, +400%]` clamp is applied.

## Upgrade Effects

The generic research dispatcher implements:

- `ratx`: permanent flat attack damage using `base + mod*(level-1)` and applying only the old/new delta.
- `ratd`: attack dice using the same level-value/delta rule.
- `rarm`: armor using the unit type's `armorPerUpgrade`, tracked in `permanent_armor_bonus`.

These affect existing owned units and newly spawned units that inherit already-researched player tech.

## Item Attack/Armor Modifiers

`AIat` changes `temporaryDamageBonus` rather than `damageBase`. This prevents later Hero stat recomputation from erasing the item bonus and makes the HUD show the modifier separately.

`AIde` changes both `temporary_armor_bonus` and the current `armor_value`, so later Hero Agility recomputation preserves the item armor modifier.

## Missile Presentation

Ranged Attack 1 missiles remain ordinary server entities with `MOVETYPE_FLYMISSILE`; the renderer does not own a parallel WC3-only projectile object. `G_StartProjectilePresentation()` initializes presentation state when the missile spawns: the entity is non-selectable, does not cast a unit shadow, and starts with authored `Birth` when available, then switches to `Stand` for travel. Models without `Birth` start in `Stand`. `SV_Physics_Toss()` advances the sequence while the missile is in flight. Ordinary missiles continue to update yaw from their current homing direction every simulation frame; artillery missiles instead carry `AI_PROJECTILE_FIXED_TARGET` plus the launch-time point in `channel.origin`, so they no longer depend on a moving/freed target entity. The existing snapshot `model`/`frame`/`angle` fields remain sufficient for presentation, and the fixed point rides in already-persisted edict state rather than adding a client-only projectile object. Attack and spell missiles also inherit the firing unit's existing `s.player`, allowing the client MDX renderer to resolve replaceable team-colour textures from the correct source player just as it does for ordinary entities.

This is important for Warcraft missile MDX files whose visible geosets/emitters begin in a sequence interval above frame zero. Merely assigning the registered missile model with `frame == 0` can leave a valid projectile simulation entity visually empty. Spell missiles using the same `MOVETYPE_FLYMISSILE` path receive the same initialization rather than maintaining a second animation policy.

The current implementation still moves the simulation entity on a straight three-dimensional line toward the target. Authored projectile arc/pitch and a post-impact `Death` presentation are separate fidelity gaps; they are not approximated here because the current `entityState_t` Warcraft path has only yaw orientation and frees basic attack missiles immediately when damage resolves.

## Line weapons

`UnitWeapons.slk` has two weapon types whose damage goes on behind the unit it hit. 1.29.2 has one user of each, the
same rows in Reign of Chaos and The Frozen Throne:

| Unit | `weapTp` | Attack | Rings | `spillDist` | `spillRadius` | `damageLoss` | `splashTargs` |
|---|---|---|---|---|---|---|---|
| Gryphon Rider `hgry`, attack 1 | `mline` | Magic, range 450, damage point 0.8 | none | 0 | 50 | 0.2 | `ground,structure,enemy,debris` |
| Glaive Thrower `ebal`, attacks 1 and 2 | `aline` | Siege, range 1150, minimum 250 | 25 / 50 / 150 | 0 | 50 | 0.2 | `ground,structure,debris,wall` (attack 2 adds `tree`) |

The World Editor labels the three columns "Damage Spill Distance", "Damage Spill Radius" and "Damage Loss Factor".
Both stock rows have a spill distance of 0: the distance comes from the research effect `rasd`, "Attack Spill
Distance Bonus", 200 for Storm Hammers (`Rhhb`) and for Impaling Bolt (`Repb`)
([`rasd`](research-and-upgrades.md#rasd-attack-spill-distance)).

How the engine reads them (`skills/s_attack.c`):

- **Both fly.** `aline` is artillery: the projectile goes to the point where the target stood at the damage point
  and its rings resolve there. `mline` is a homing missile like `missile`; before, it was missing from the ranged
  weapon list in `ai_attack_walk`, so the hammer was a melee swing that landed from 450 away at the damage point.
  `SP_SpawnUnit` and a load give both their launch offset, missile art and speed from the unit profile.
- **The distance** is `attack_spill_distance()`: the row's `spillDistN` plus the owner's researched `rasd`, read when
  the projectile launches. Above 0, and with a unit as the target, `fire_rocket` snapshots distance, radius, loss,
  the launch point, the attack type and the splash list into the projectile's `artillery_t`; an `mline` missile gets
  that component only then, with no rings. A projectile in flight keeps what it launched with.
- **The band** (`resolve_splash_point_hit`) starts at the impact and runs along the direction from the launch point
  to the impact, `spill_distance` long and `spill_radius` to either side; a victim is in it when its collision
  circle reaches it. A unit the rings already hit is not hit again, and the band never damages trees.
- **Who is in it** is the weapon's splash list ([Splash target lists](#splash-target-lists)): the Gryphon Rider's
  names `enemy`; the Glaive Thrower's names no side, so the bolt goes through the player's own units as its rings do.
- **The damage** falls by `damageLoss` per unit pierced, nearest first: 0.8, 0.64, 0.512 of the roll for the stock
  rows, each with the victim's own armor and defense type. A victim the damage does nothing to (a spell-immune unit
  against the Gryphon Rider's Magic attack) is skipped and costs the projectile nothing.

The [tower benchmark](tower-defense.md#results-and-open-cases) shows where this model differs from
1.29.2. With spill distance 320 and radius 48, a unit order skipped the target at +160 and hit the one
at +256 for full damage. Follow-up samples showed gaps between successive hits along the line.
The impact spacing, damage loss against multiple victims and behavior on turns still need measurement.

`wc3_line_weapons.*` (`games/warcraft-3/game/tests/t_line_weapons.c`) spawns units from the stock-shaped `hgry` and
`ebal` rows and from non-stock ones (another radius and loss, a spill distance of the row's own, a two-level `rasd`
in the second effect slot), attacks through the order and the scheduler, and covers the missile in flight, both
researches, the splash list's side, a spell-immune victim, the other player's research, lowering the level and a
saved game with a hammer in flight.

## Night Elf Impaling Bolt / Vorpal Blades (`Repb`)

ROC Ballistae use the `aline` (Artillery Line) weapon type. These are
**ranged siege missiles**: the normal targeted attack snapshots a fixed
impact point at its damage point and retains authored three-ring splash.
Before `Repb`, the normal siege attack still works, but a Ballista cannot
explicitly attack a tree. After the owner's `Repb` research finishes, the
Ballista can target a living tree and ordinary attacks against unit targets
also pierce targets directly behind the original impact. The TFT label is
Vorpal Blades; its player-tech rawcode and effect contract are shared.

- Eligible units are determined from `UnitBalance.upgrades` (Upgrades Used).
  Research is read from the **current** owner on each new attack; changing
  player ownership or setting tech by JASS does not require cached unit state.
- A penetrating projectile snapshots its spill distance (the row's
  `spillDistance` plus the researched `rasd`: `Repb` is the whole 200, see
  [Line weapons](#line-weapons)), the `spillRadius` and `damageLoss` fields,
  the launch point, attack type and splash target mask at launch. An in-flight
  bolt (including a targeted tree attack) is unaffected by research revocation.
- A primary hit and nearby full/medium/small splash are resolved once.
  Further valid units in the band behind the impact receive physical
  damage of the same attack type, `damageLoss` less per unit pierced, with
  target armor/defense applied at impact.
  No secondary target is hit twice, and penetration does **not** damage trees.
- Tree attacks damage the selected tree directly; the normal splash mask may
  omit `tree`, but `Repb` authorizes the selected tree itself.
- `Attack Ground` is supported for `aline` siege weapons but never inherits
  Impaling Bolt penetration, matching Blizzard's documented post-1.04 rule.
- The line profile is serialized with the existing artillery component;
  save format 119 adds its spill geometry and launch point, 179 its damage loss.

The current penetration is applied at the original missile's impact rather
than animating an additional travelling follow-through missile. Unusual map
object data and edge-of-splash overlap remain useful retail comparison tests.

## Weapon Target Legality And Acquisition

Attack 1 target legality is owned by `skills/s_attack.c`, not by the generic AI scanner. `UnitWeapons.slk` `targs1` (or map-object `ua1g`) is decoded to the runtime `attack1.targetsAllowed` Warcraft `targetflag` mask. `G_TargetFlagForType()` is the shared `TARGTYPE` -> targetflag conversion used by ordinary units and destructables.

`S_AttackCanTarget()` applies that authored mask to explicit Attack orders and every later attack recheck. For ordinary units, the target's `UnitData.targetType` supplies the ground/air/structure/etc. category; destructables continue through `G_DestructableCanBeAttackedBy()`. This keeps target legality in the Attack ability instead of teaching generic AI about Spirit Towers, Burrows, or other particular unit rawcodes.

Minimum attack range is checked alongside maximum range. It comes from `UnitWeapons.minRange` (`uamn`) rather than a Meat-Wagon rawcode special case. It runs from the attacker's collision edge to the target's, to a building's footprint and to a tree's middle. No unit picks a target inside it by itself, an attack whose target comes inside ends after the shot that was already begun, and an order at one becomes an attack-move to its place ([an attack that cannot hit](script-orders-at-targets.md#an-attack-that-cannot-hit)).

Automatic acquisition adds one policy on top through `S_AttackCanAutoAcquire()`:

- mobile attackers may acquire a legal target anywhere inside their authored acquisition range and chase it normally;
- structures are ordinary candidates when their weapon target mask allows `structure`; there is no global AI exclusion for buildings;
- `AI_IMMOBILE` attackers only auto-acquire targets already inside their effective Attack 1 range, because they cannot chase an acquisition-range target; building-target range uses the target pathing footprint when available, matching normal attack-range checks.

This is important for defensive buildings whose acquisition range may exceed weapon range: an idle tower must not enter an attack behavior for a target it cannot approach. If an explicit or previously valid attack target is out of range while `AI_IMMOBILE`, `ai_attack_walk()` finishes that attack behavior instead of leaving the structure stuck in a non-moving walk state. A target that leaves the range after a shot is kept until the weapon is ready ([turret heads](turret-heads.md#what-1292-does)). This matches Warsmash's movement-disabled ranged behavior, which drops an out-of-range attack when no move behavior exists.

A hit also calls the victim's idle neighbours of the same player within `[Misc] CallForHelp`, who then attack the
attacker under the same acquisition checks: see
[call for help between a player's units](guard-position.md#call-for-help-between-a-players-units).

Relevant regression coverage is in `games/warcraft-3/game/tests/t_combat.c`: ground/air mask rejection, nearest-target filtering, structure acquisition, immobile out-of-range acquisition, explicit immobile out-of-range attack cancellation, artillery ranged-state selection, the end of an attack inside the minimum range, authored three-band artillery splash, target-position snapshotting at the damage point, and explicit Attack Ground launch.

### Magic attacks and spell immunity

A weapon of attack type Magic does nothing to a spell-immune unit, and its owner does not attack one.
`attack_type_immune()` (`skills/s_attack.c`) is the one predicate; it is asked per weapon slot, beside the Ethereal
rule:

| Where | Effect |
|---|---|
| `attack_can_target_mask()` | A Magic slot does not make an immune target legal: an Attack order is refused, idle acquisition (`S_AttackCanAutoAcquire`) and retaliation skip it, and an attack already running ends at its next recheck (Anti-magic Shell or Avatar landing mid-fight). |
| `attack_profile()` | A unit with a second, non-magic slot allowed on the target uses that slot; with none, callers reject the target. |
| `attack_damage_type()` | A hit that resolves anyway deals 0: splash rings, the band behind a line weapon's target (Storm Hammers passing through), and a missile launched before the immunity (the missile carries the attack type of its launch). |
| `S_AttackHitAllowed()` | Secondary victims of the primary weapon (cleave, bounce) are skipped. |

What immunity is comes from `S_UnitSpellImmune()`: the passives `Amim`, `ACmi`, `ACm2`, `ACm3`, a carried `AImx`
item (Spell Immunity), the buffs `BHav` (Avatar), `Bams` (Anti-magic Shell) and `Buns` (a building being
unsummoned), and a Possession target whose `DataD` grants immunity during the channel. The absorbing Anti-magic
Shell `Bam2` is not immunity. Everything that function calls immune stops Magic weapons too: there is one list.

Where the rule comes from:

- **Data, the damage.** `Units\MiscGame.txt` has `MagicImmunesResistDamage=1` (ROC and TFT), and 1.29.2's damage
  method ([Script damage](#script-damage-unitdamagetarget-unitdamagepoint), step 1 and 2) classes attack type Magic
  as magical, which a spell-immune unit ignores. A weapon's damage type is NORMAL, so with the flag at 0 (a map's
  `war3mapMisc.txt`) the Magic attack passes immunity; `attack_type_immune()` reads the same flag.
- **Established behavior, the targeting.** That a magic attacker neither accepts an Attack order on an immune unit nor
  acquires one is the long-known retail rule (Priests cannot attack Spell Breakers, Destroyers cannot attack each
  other); the function that refuses the order was not traced in the 1.29.2 binary. Tying the refusal to the same
  Misc flag as the damage is this engine's reading.

Stock rows (`Units\UnitWeapons.slk`, `Units\UnitAbilities.slk`, same in ROC and TFT):

- `atkType1=magic`: `hmpr`, `hsor`, `hphx`, `odoc`, `oshm`, `ospw`, `edot`, `edtm`, `uban`, `unec`, `uobs`, `ubsp`,
  the creep casters; both slots Magic on `hgry` and `ufro`. `echm` has Siege (structures) in slot 1 and Magic in
  slot 2, `weapsOn=2`.
- Immune: `Amim` on `hspt`, `edry`, `efdr`, `nbel`; `ACmi` on `ubsp`, `hphx`, `espv`, `ugrm`, `osp1`..`osp4`,
  `ninf`, the dragons and golems among the creeps.

No stock unit has one Magic and one non-magic slot allowed on the same unit target, so the two-slot rule shows on
custom units only. `wc3_magic_attack_immune.*` (`games/warcraft-3/game/tests/t_magic_attack_immune.c`) covers the
zero hit, the refused order and acquisition, Anti-magic Shell ending a running attack, the second slot, and the
flag at 0.

## Destructable Attack Targeting

Destructables use their `targType`/Targeted As category together with the
attacking unit's `targs1` target list. Warcraft stores `UnitWeapons.slk`
`targs1`/`targs2` as comma-separated names such as
`ground,structure,debris,item,ward`; Open Work Work decodes those names to the
`targetflag` mask (`tree=64`, `wall=128`, `debris=256`, `decoration=512`,
`bridge=1024`) before copying Attack 1 into runtime state. Map object-data
`ua1g`/`ua2g` overrides remain numeric masks.

Smart/right-click turns ordinary `debris` into an implicit attack, which keeps
breakable crates convenient. Trees keep worker harvesting precedence and do
not Smart-attack. Tree/wall/bridge/decoration classes require explicit Attack
and the corresponding weapon target bit. This prevents right-click from
attacking every selectable destructable merely because it has life.

A tree goes by the list as well ([#3008](https://github.com/saschb2b/open-work-work/issues/3008)). In 1.29.2 an
`attack` order at one, from a script or the Attack button, did this (`attack-tree-order.j`, `input-order-targets.txt`):

| Unit | 1.29.2 |
| --- | --- |
| Footman, Archer, Glaive Thrower without Impaling Bolt (no enabled weapon lists `tree`) | attack-move: the point event with the tree's place, or the click; the tree keeps its life |
| Mortar Team up to 276 from the tree's middle, inside its minimum range | attack-move, the same |
| Mortar Team from 284 on, Catapult 600 away (`targs1` lists `tree`) | attack the tree |
| Peasant, Ghoul, Glaive Thrower with Impaling Bolt (`targs2` lists it) | attack the tree with their second weapon |

Every armed unit chopped trees here before, with its first weapon: a Ghoul felled one of 50 life within 6 s that the
second weapon of 1.29.2's had brought to 42. `S_AttackOrderUsesPoint` (`s_attack.c`) decides between the two orders.
The minimum range (250) runs from the attacker's collision edge (32) to the middle of the tree, not to its trunk's
footprint (`attack-tree-group.j`). Other destructables are unmeasured and keep the footprint.

A script's group order decides for each unit by itself. The Attack button does not: with a Footman and a Mortar Team
selected, 1.29.2 gives both the target order, and the Footman then stands there with the order `attack` for good, also
after the tree has fallen (`input-order-targets.txt`, stage 41). That is left out on purpose: here he attack-moves to
the tree while the others cut it. With nobody who can attack the tree, everyone attack-moves to the click in both.

Relevant coverage is in `games/warcraft-3/game/tests/t_destructable.c` and `t_attack_tree_order.c`.

```sh
python3 tools/oww.py test wc3-engine 'wc3_attack_tree_order.*'
python3 tools/oww.py parity attack-tree-order
python3 tools/oww.py parity attack-tree-group
```

## Script damage (`UnitDamageTarget`, `UnitDamagePoint`)

`G_ScriptDamageAmount` (`s_attack.c`) is what a trigger's damage takes from a unit. It follows 1.29.2's unit damage
method (`CUnit` vtable `+0x120`, `0x6677c0`; the native is `0x4aef70`). The native refuses an attack type above 7
and returns true otherwise, even when [the hit does nothing](#hits-for-nothing). A null `attacktype`/`damagetype` handle
reads as 0.

common.j's attack types are not `attackType_t`: `ATTACK_TYPE_NORMAL` (0) is the spells row, `MELEE` (1) the
ordinary weapon one, then `PIERCE`, `SIEGE`, `MAGIC`, `CHAOS`, `HERO`; 7 has no name and uses the None row.

1. Class, with `MagicImmunesResistDamage=1`: magical when the attack type is `MAGIC` or the damage type is one of
   FIRE, COLD, LIGHTNING, DIVINE, MAGIC, SONIC, FORCE, DEATH, MIND, PLANT, DEFENSIVE, SPIRIT_LINK, SHADOW_STRIKE;
   otherwise physical when the attack type is `MELEE`, `PIERCE`, `SIEGE`, `CHAOS` or `HERO`, or the damage type is
   NORMAL, ENHANCED, POISON, DISEASE, ACID, DEMOLITION, SLOW_POISON. `ATTACK_TYPE_NORMAL` with UNKNOWN or UNIVERSAL is
   neither. With the flag at 0, everything but NORMAL, ENHANCED, DEMOLITION and UNIVERSAL is magical and nothing is
   physical.
2. A magical hit does nothing to a spell-immune unit (`S_UnitSpellImmune`), a physical one nothing to an ethereal unit.
3. A magical hit is absorbed by Anti-magic Shell's pool (Bam2, `S_AntiMagicShellAbsorb`) before anything below: in
   1.29.2 a 300 pool took three 100-point Magic hits whole and the fourth dealt 200 to a Large Footman. With the
   attack flag and `DAMAGE_TYPE_NORMAL`, Hardened Skin then takes its reduction and floor (`S_HardenedSkinHit`): a
   Mountain Giant lost 6.5 to 20 and 2.4 to 10, that is (20 - 12) and 3 before its 4 armor (#1723; the rule in
   [Hardened Skin](#hardened-skin)). Then come the unit's [own shares](#what-a-unit-takes-of-a-hit).
4. Numeric armor reduces `DAMAGE_TYPE_NORMAL` only; ENHANCED and every other type skip it.
5. Every hit takes the `DamageBonus` cell of its attack type and the target's defense type.
6. An ethereal target multiplies by `EtherealDamageBonus` of the attack type, unless the source is an ally and
   `EtherealDamageBonusAlly` is 0. So `MELEE` + UNIVERSAL on a banished unit does nothing (physical by attack type).
7. A hit that gets through never falls below `min(amount, 1)` (`amount` after step 3), except one an ethereal
   bonus of 0 zeroed: a weapon attack type with a magical damage type passes the ethereal gate, then does nothing to
   a Banished enemy (#1761;
   1.29.2 in `tools/parity/probes/combat-ethereal.j`, with stock Misc and with `MagicImmunesResistDamage=0`).

`UnitDamagePoint` (`0x4aeea0`) refuses an attack type above 7 or a weapon type above 24 and otherwise returns true.
`G_ScriptDamagePoint` deals the same per-target damage to every unit whose collision circle reaches `radius` of the
point. Retail's area damage (`0x6eb640`) takes the target mask its `"_"` default names, `0xfdd1f00e`, in the `targs`
bit order of `WC3_TARGET_FLAG_*`: ground, air and structure units, alive and vulnerable, of every owner, the source
included (self, player, allies, neutral, enemies). Wards, items and destructables are not in it, so friendly fire is
retail's behavior (Ultimate Footmen Frenzy makes its own buildings and the caster invulnerable before calling it). A
delay above 0 goes through `0x6ec000`, which schedules the same call: the targets are those in reach when the delay
ends. Here a thinker edict with a `damagePoint_t` record waits until `fire_ms`; a source whose slot was reused deals
the damage without a source. `wc3_script_damage.unit_damage_point_*` and `wc3_save.unit_damage_point_delay_round_trips`
cover it.

Not modeled yet (`TODO` at the code): retail reads a unit in one flag state (seemingly under construction) as defense type normal without
armor; destructables and items take the amount as given; `UnitDamagePoint`'s `attack`/`ranged` flags, the
`ranged` flag of `UnitDamageTarget` and the weapon type (impact sound) are unused.
`wc3_script_damage_reductions.*` covers the shell, Hardened Skin and Defend, `wc3_damage_taken.*` the shares. `wc3_script_damage.*` (`games/warcraft-3/game/tests/t_script_damage.c`) covers the rules with
stock values and with non-stock Misc values, in ROC and TFT.

### Hits for nothing

Measured 2026-12-19 in 1.29.2 (`tools/parity/probes/zero-damage.j`, Lost Temple; the source stands 900 away, beyond
acquisition range). Ours answered false to all of them and did nothing (#2953).

| `UnitDamageTarget` | Answer | `EVENT_UNIT_DAMAGED` | Life |
|---|---|---|---|
| 0, with or without the attack flag, weapon or magic types | true | 0 | same |
| -5 `ATTACK_TYPE_MELEE` | true | 0 | same |
| -5 `ATTACK_TYPE_NORMAL`, `DAMAGE_TYPE_NORMAL`, armor 2 | true | -4.5 | +4.5 |
| 40 at an invulnerable unit | true | 0 | same |
| 0 magic at a Spell Breaker; any amount at a dead unit | true | none | same |
| 0 at an item or a tree | true | none | same |
| any, without a source | false | none | same |

A hit that raises the event with 0 is a hit in everything but the damage:

- The unit goes for the source and its friends answer the call for help, also when the unit is invulnerable; a Farm's
  neighbours come too. A hit by the unit's own player raises the event and nobody answers it.
- A creep asleep at night wakes. One under the Sleep spell sleeps on (5 damage wakes it).
- It ends a Healing Salve as 5 damage does, and [alerts the owner](alerts-and-minimap-pings.md#which-damage-alerts).
- `BlzSetEventDamage(50)` in its event changes nothing.

`script_damage_unit` (`s_attack.c`) does this. The binary (`0x6677c0`) has the same order: a dead or immune unit returns
first, then come the alert and the answer, then the event with 0 for an amount of 0 or an invulnerable unit, and only
then armor and the other factors.

`UnitDamagePoint` differs: 5 raises the event with 4.5 as `UnitDamageTarget` does, but 0 does nothing at all, and -5
gives 5.0 life whatever its types, past armor and without an event, while the unit and its friends go for the source
all the same (`script_heal_unit`). Whether that one alerts the owner is not measured.

`wc3_script_empty_hit.*` (`games/warcraft-3/game/tests/t_script_empty_hit.c`) covers it.

## Known Gaps

The current implementation intentionally does not invent the larger Warsmash combat-listener architecture. Remaining work includes:

- attacker pre-damage listeners (critical strike, bash, Wind Walk, attack replacement/orbs);
- a miss roll for Attack Ground, which has no aimed unit ([Missed area attacks](#missed-area-attacks));
- target damage-taken and final-damage listeners;
- generic distinction between attack type and damage type / numeric-armor bypass for abilities (script damage has it; see above);
- Secondary bounce flight and mitigation, and the timing and geometry of [line weapons](#line-weapons).
- both Attack 1 and Attack 2 target masks participate in ordinary unit target validation; the selected compatible profile drives the shared attack path. Full retail weapon-selection priorities and special weapon classes remain separate gaps;
- separate Hero base-vs-bonus attributes for Warsmash-exact green primary-stat damage;
- seeded combat RNG independent from unrelated `rand()` consumers;
- non-Agility attack-speed buffs/debuffs.

Attack-target validation takes both the attacker and target, including the animationless building recovery checks used by Orc Burrows. Those recovery checks apply the same weapon target mask as initial attack orders and attack windup validation.

## Verification

Relevant source/tests:

- `games/warcraft-3/game/skills/s_attack.c`
- `games/warcraft-3/game/core/g_phys.c`
- `games/warcraft-3/game/units/m_unit.c`
- `games/warcraft-3/game/units/g_building.c`
- `games/warcraft-3/game/skills/s_item_stats.c`
- `games/warcraft-3/game/tests/t_combat.c`
- `games/warcraft-3/game/tests/t_line_weapons.c`
- `games/warcraft-3/game/tests/t_building.c`

The combat tests cover representative type multipliers, Divine, data-driven constants, positive/negative armor, Hero modifier preservation, and the attack-speed cap. Research tests cover `ratx` level-delta semantics.

## See Also

- [Group Attack And Chase Gaps](group-attack-chase-gaps.md) — facing, target identity, range geometry, moving-target refresh, and acceptance coverage still outstanding.
- [Unit Altitude And Support Surfaces](unit-altitude.md) — projectile target Z adds the target model-origin altitude and authored `impactZ`.

Attack cooldown state and its save-format cleanup are described in the [game-state review](state-review.md).
