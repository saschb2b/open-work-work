# Warcraft III spells cast by computer players and creeps

## Contract

A unit of a computer player whose AI script runs, or of Neutral Hostile, uses its spells that have no autocast by
itself while it fights. `games/warcraft-3/game/skills/s_ai_cast.c` owns the decision (`S_TryUnitAICast`); the cast
itself is the ordinary one (`S_CastUnitTargetSpell`, `S_CastPointTargetSpell`, `S_CastNoTargetSpell`), so range, the
row's target list, mana, cooldown, magic immunity, Spell Shield and the spell events are those of a player's order.

Why the engine decides: 1.29.2's scripts only teach and build. `Scripts\human.ai` and the other race scripts fill
skill arrays (Storm Bolt at hero levels 1, 3 and 5), `Scripts\common.ai` and the four race scripts contain no cast
and no item-use call, and creeps carry their spells and mana pools in `Units\UnitAbilities.slk` and
`Units\UnitBalance.slk` with no script behind them. In retail an enemy Mountain King still throws Storm Bolt, a
Granite Golem hurls its boulder, a Centaur Khan stomps and a Tauren Chieftain sends his Shockwave.

Not touched, by design:

- units of a human player: the cast is the player's order;
- units of a computer slot without a running script (`level.bots[player].vm` is null): a campaign's scripted army
  and a custom map's triggered units stay under their triggers;
- illusions (`AI_ILLUSION`): a Mirror Image carries its hero's skills and only attacks;
- the unit's autocast ability: its switch and its scheduler stay as [autocast](autocast.md) describes them.

## When a unit gets its turn

`G_TryUnitCombatAutocast` (`s_skills.c`) is the cast turn of a fighting unit: every 300 ms, staggered by entity,
between two swings or shots (`ai_melee_cooldown`, `ai_ranged_cooldown` in `s_attack.c`) and on the attack-move walk.
It first gives the turn to the unit's autocast, then calls `S_TryUnitAICast`, which acts only when all hold:

1. the owner is Neutral Hostile (`PLAYER_NEUTRAL_AGGRESSIVE`) or a player with a running bot;
2. the unit is attacking a live unit: its move belongs to `CAbilityAttack`, its goal is a unit and
   `attack_target_spawn_time` matches. An attack-move walk has a waypoint as goal, so nothing is cast on the way.

The unit's spells are tried in the order it carries them: `UnitAbilities.abilList`, abilities added at run time
(`UnitAddAbility`), then a hero's learned skills. The first cast ends the turn.

## Which spells

A spell is usable (`ai_cast_usable`) when its registry row is on the shared cast processor (`AB_SPELL`) and is not
`AB_AUTOCAST`, `AB_TOGGLE`, `AB_CHANNEL` or `AB_PASSIVE`, the unit owns it at a level and has its research
(`G_UnitAbilityResearchAvailable`), and `S_SpellCanActivate` passes: cooldown ready, mana for the cost, caster not
stunned, silenced, polymorphed or cycloned.

Each class of spell is one row of `ai_cast_classes`, a function that says whether the spell is of its class, picks a
target and casts. Classification reads the registry row and the ability's data, never a rawcode, so a map's own
ability is cast like the stock one it is made from. There are two classes so far, tried in this order for each
spell: one enemy unit, then an area of enemies.

### One enemy unit (`ai_cast_enemy_unit`)

- The registry row's target type is `SPELL_TARGET_UNIT`.
- The level's `targs` names `enemy` and none of `friend`, `self`, `player`, `ally`.

In 1.29.2's `Units\AbilityData.slk` that is 53 unit and hero abilities, among them Storm Bolt and Hurl Boulder
(`AHtb`, `ACtb`, `ACcb`), Firebolt, Chain and Forked Lightning, Frost Nova, Entangling Roots, Mana Burn, Shadow
Strike, Hex, Polymorph, Sleep, Cripple, Cyclone, Ensnare, Devour, Control Magic, Charm, Possession (`ACps`), Acid
Bomb, Soul Burn, Drunken Haze and Transmute. The 53 were counted with Parasite's two rows (`ANpa`, `ACpa`); those
are autocast rows now and belong to the autocast scheduler, on by default for the units that carry them
([autocast](autocast.md#abolish-magic-frost-armor-parasite-and-frenzy)).

Target, in this order:

1. the unit the caster is attacking;
2. otherwise the nearest enemy the spell can be used on.

A target is taken only when everything the order checks holds for it (`ai_cast_enemy_valid`): enemy, alive, inside
the spell's cast range from where the caster stands, `S_SpellAllowsTarget` (the `targs` list, magic immunity,
invulnerability, visibility) and the ability's own `A_VALIDATE`; and when the cast would not be wasted.

`BZ_COMPAT_GUESS`: which unit retail picks, and when, is not known. No table or script states it, so the rule above
is only the simplest one that matches what is seen in play. Tests assert "casts when valid, not when invalid" and
nothing about the choice between two valid targets beyond the order above.

### An area of enemies (`ai_cast_enemy_area`)

The data cannot name this class. In 1.29.2's `Units\AbilityData.slk` War Stomp's `targs` is `ground` and Thunder
Clap's `ground,neutral`, with no side named; Blizzard's and Rain of Fire's are empty, exactly like Far Sight's and
Blink's; Flame Strike names `friend` and `self` beside `enemy`, because it burns them too; Dispel Magic and a Wisp's
Detonate have the same shape as Shockwave (`Area`, `Rng`, kinds of unit, no side). So the class is the registered
procedure: `ai_area_classes` lists the procedures whose effect is an area that harms enemies, each with the shape of
that area. Every alias of a listed procedure, a map's own included, is cast with it; the registry row's target type
must fit the shape.

| Shape | Area | Procedures (stock rows) |
| --- | --- | --- |
| `AI_AREA_CASTER`, no target | radius `Area` around the caster | Stomp (`AOws`, `Awrs`, `Awrh`, `Awrg`, `AOw2`), Thunder Clap (`AHtc`, `ACtc`, `ACt2`), Fan of Knives (`AEfk`), Howl of Terror (`ANht`, `Acht`), Taunt (`Atau`, `ANta`), Locust Swarm (`AUls`, `AOls`) |
| `AI_AREA_POINT`, point target | radius `Area` around the cast point | Flame Strike (`AHfs`, `ANfs`, `ACfs`), Silence (`ANsi`, `ACsi`), Cluster Rockets (`ANcs`), Cloud (`Aclf`), Inferno (`AUin`, `ANin`) |
| `AI_AREA_LINE`, point target | from the caster through the cast point, `Area` to each side | Shockwave (`AOsh`, `ACsh`, `ACst`, `AOs2`, `ANsh`), Carrion Swarm and Crushing Wave (`AUcs`, `ACca`, `ACcv`, `ACc2`, `ACc3`), Breath of Fire (`ANbf`, `ACbc`, `ANcf`), Impale (`AUim`, `ACmp`) |

A unit counts for the area (`ai_area_target`) when it is a live enemy, the row's `targs` let an area effect reach it
(`S_SpellAllowsAreaTarget`: land, air or structure, organic or mechanical, magic immunity, invulnerability), the
caster's player can see it, and it does not carry one of the spell's buffs yet.

Where the cast goes:

- **Around the caster**: where the caster stands (`S_CastNoTargetSpell`).
- **A point**: for the unit the caster is attacking, and only when that unit counts and stands inside the cast range
  `Rng` (`S_CastPointTargetSpell`). A round area is put on the unit's position. A line is cast through the unit to
  the end of the cast range: `S_ShockwaveExecute` ends the wave at the cast point, so a cast on the unit itself would
  stop there, while retail's wave travels on behind it.

`BZ_COMPAT_GUESS`: how many units retail wants in an area is not known. The rule (`ai_area_worth`): the area holds
`AI_CAST_AREA_UNITS` (2) units that count, or one hero. A creep's War Stomp on a lone hero is what is seen in play;
one footman is not worth a Thunder Clap. For a line the count is taken in the corridor of length `Rng`.

What this keeps from being wasted, all through the rows' own data:

- War Stomp, Shockwave, Impale and Flame Strike (`targs` without `air`) are not cast for flyers; Cloud
  (`vuln,invu,structure`) only for structures.
- An effect that is still on its victims is not cast on them again: silenced units do not count for a second
  Silence, units under Howl of Terror not for a second Howl.
- Earthquake's row is not structure-only in 1.29.2 (`ground,structure,debris,tree`: it slows land units and damages
  buildings); it is channelled and left out below.

### What counts as wasted

- **The target already carries one of the spell's buffs.** The row's `BuffID` list is compared with the retail buff
  of each status on the target (`G_UnitStatusBuffCode`, which reports the engine's stun status `Bstu` as `BPSE`). A
  stunned unit is not stunned again, a hexed one not hexed again. The area class counts such a unit as not there.
- **The ability's own validation.** What the order refuses is never cast: Possession and Devour above their level
  cap (`DataA`), Control Magic on a unit that is not summoned or costs more mana than the caster has, and Mana
  Burn on a unit without a mana pool. The last one was missing: 1.29.2 answers that order with `Targetmanauser`,
  "Must target a unit with mana." (`Units\CommandStrings.txt`), and `mana_burn_validate` (`s_ability_stubs.c`) now
  refuses it for players too.

## After the cast

Most spells resolve where the caster stands and leave its move and goal alone, so the attack goes on by itself and a
creep stays in `CREEP_GUARD_COMBAT` (its guard phase only changes when its attack ends).

Thunder Bolt's family (`s_thunderbolt.c`: `AHtb`, `ACtb`, `ACcb`, Firebolt, the campaign Storm Bolt) puts the caster
into a cast move of its own, `{ "spell", ai_idle, NULL }`, which never ends: after a player's Storm Bolt the hero
stands in it until its next order. `S_TryUnitAICast` therefore compares the move before and after the cast and,
when the new one is such a cast pose (thinks `ai_idle`, has no `endfunc`), puts the attack's move and goal back, so
the cooldown and the target are as they were and the next swing follows. A move that does something, such as
Devour's walk to its victim, is the spell's own and stays. The
cast's animation is kept over the cooldown move and repeats until that swing (`/* HACK: */` in the code): a cast
point and backswing in the cast pipeline would end those moves properly, for a player's cast as well.

A cast can end the caster (Possession) or take the target out of the fight (Cyclone, Devour, Charm); the attack then
ends through its usual target check and the unit acquires again.

## Left out

For the sessions that add the next classes. Each needs a rule of its own and is listed with why the rule above does
not cover it.

| What | Stock examples | Why not yet |
| --- | --- | --- |
| Channelled area spells | Blizzard (`AHbz`, `ACbz`), Rain of Fire (`ANrf`, `ACrf`, `ACrg`), Death and Decay (`AUdd`), Earthquake (`AOeq`), Monsoon (`ANmo`, `ACmo`), Starfall (`AEsf`), Bladestorm (`AOww`), Stampede, Volcano | `AB_CHANNEL`. The channel cannot be held yet, see [Holding a channel](#holding-a-channel) |
| Wards and other summons at a point | Serpent Ward (`AOwd`, `Arsw`), Stasis Trap (`Asta`), Healing Ward, Sentry Ward, Rain of Chaos, Dark Portal, Pocket Factory | no `Area` and a unit of its own: they belong to the summons class. Stasis Trap has no cooldown and a 150 s ward, so it needs a count of the caster's live wards before it is cast at all |
| Point spells for both sides or for no one | Dispel Magic (`Adis`, `Advm`, `ACde`...), Detonate (`Adtn`, which kills its Wisp), Far Sight, Flare, Blink | hostile and friendly use in one row, or no enemy at all |
| No-target spells for the caster or its friends | Roar, Battle Roar, Divine Shield, Avatar, Mirror Image, Wind Walk, Water Elemental, Spirit Wolf, Animate Dead | `SPELL_TARGET_NONE` without an area of enemies: need their own reason to cast now |
| Heals and buffs on friends | Holy Light, Death Coil, Healing Wave, Invisibility, Anti-magic Shell, Rejuvenation | `targs` names `friend` or `self`, or `notself` only; the target is a friend in need |
| Unit spells whose `targs` name no side | Purge (`Aprg`, `Apg2`, `ACpu`), Finger of Death (`ANfd`, `ACfd`), Banish (`AHbn`), Doom (`ANdo`), Unholy Frenzy (`Auhf`), Frost Nova's `ACbf` and `Afrb` | the data does not say whom they are for: the same shape is Anti-magic Shell. The registry row needs a mark for "hostile" |
| Both sides | Lightning Shield (`Alsh`), Spell Steal | `enemy` and `friend` together |
| Channelled spells | Aerial Shackles (`Amls`), Possession (`Aps2`), Drain Life (`ACdr`), Siphon Mana | `AB_CHANNEL`: `spell_begin_channel` puts the caster to stand, which ends its attack, and the channel then has to be held and resumed from |
| Transforms and toggles | Bear Form, Metamorphosis, Immolation, Defend | `AB_TOGGLE` or no unit target |
| Item spells | wands, scrolls | carried as items, not in the unit's ability list; `G_BotUpdateHeroItems` (`g_bot.c`) has its own policy |

### Holding a channel

Checked for the area class and not solved. `spell_begin_channel` (`s_spell.c`) puts the caster to stand, which ends
the attack the cast turn belongs to. A channelling unit then neither acquires nor gets a cast turn
(`G_ShouldAcquireThisFrame` answers no), so an unharmed caster would keep its Blizzard up. But the first hit it
takes starts a retaliation (`T_DamageInternal` in `s_attack.c` calls `order_attack_internal`, which does not ask
`S_SpellIsChanneling`): the unit swings at its attacker with the channel record still live, or walks to it, and
`spell_run_frame` cancels the channel at the first step. A creep camp's call for help (`G_CreepGuardCallForHelp`,
`g_ai.c`) and a computer's army orders (`order_attackmove` cancels the channel) redirect a channelling unit the same
way. The retaliation under a live channel reaches a human player's channelling hero too. Holding a channel needs
those three paths to leave a channelling unit alone, and then a rule for when the unit goes back to its fight;
`wc3_ai_cast_area.channelled_blizzard_is_left_alone` holds the current state and is the test to turn around.

Known rough edges of the area class:

- The caster's own side is not counted: a Blood Mage puts Flame Strike on a melee fight and burns his own Footmen
  with the enemy's.
- The point is the attack target's position, not the best point of the fight, and a caster whose attack target does
  not count (a flyer for Flame Strike) casts nothing although land units stand beside it.
- A line is counted along `Rng`, not along the wave's own distance (`DataC` for Shockwave, `DataB` for Carrion
  Swarm).
- Stomp's execute hits land units only whatever its row says, and Thunder Clap's hits flyers although its row says
  `ground`: the count follows the row.
- Taunt and Locust Swarm leave no buff on their victims; only the cooldown spaces their casts.

Known rough edges of the first class:

- A unit chasing its target (`ai_attack_walk`) has no turn until its first swing, so a melee hero does not open with
  its ranged spell on the way in. The same gap is listed for [autocast](autocast.md#in-an-attack-and-on-attack-move).
- The caster does not walk into cast range; it casts on what is in range from where it fights.
- Sleep is cast on the unit the caster is attacking, and its next hit wakes it. Nothing in the data says that a buff
  breaks on damage.
- The cast resolves at once: this engine has no cast point for any spell cast, a player's included.
- Mana is not saved for anything: the first usable spell in the unit's list is cast as soon as it can be.

## Extending

Add a function with the class's rule and one row to `ai_cast_classes`; `ai_cast_usable` (owned, researched, ready,
affordable) has already passed when it is called. Keep the cast on the ordinary path (`S_CastUnitTargetSpell`,
`S_CastPointTargetSpell`, `S_CastNoTargetSpell`) and reuse `ai_cast_wasted` for buffs. A new procedure whose effect is
an area of enemies is one row of `ai_area_classes`; a class that the data cannot name (summons, wards) can keep a
procedure table of its own in the same way. A spell whose execute replaces
the caster's move is already put back into its attack by `S_TryUnitAICast`. A class for a unit that is not attacking
(a healer behind the line) needs its own entry point: `ai_stand` (`g_ai.c`) calls `G_TryUnitAutocast` only.

No state is stored on the unit and nothing is saved; the save format is unchanged.

## Verification

`games/warcraft-3/game/tests/t_ai_cast.c`, through the ordinary thinkers (acquisition, the attack loop), never by
calling the policy:

```bash
python3 tools/oww.py test wc3-engine 'wc3_ai_cast.*'
```

- a computer's Mountain King with Storm Bolt learned stuns the enemy hero it fights, pays the row's cost and lands
  its next hit on the same target;
- a Neutral Hostile Granite Golem does the same with Hurl Boulder and stays in `CREEP_GUARD_COMBAT`;
- the same units of a human player, of a computer slot without a running script, and an illusion only attack;
- no cast one mana short of the cost, a cast with the cost;
- no cast on a magic-immune target; another enemy in range is taken instead when there is one;
- a stunned target is not stunned again until the stun has ended;
- Mana Burn is refused on a unit without mana and burns one with mana for the row's amount;
- Invisibility (`friend`) and Anti-magic Shell (no side named) are not cast on the enemy;
- an ability added at run time is cast, and not after it was removed.

`games/warcraft-3/game/tests/t_ai_cast_area.c` does the same for the area class
(`python3 tools/oww.py test wc3-engine 'wc3_ai_cast_area.*'`):

- a Neutral Hostile Centaur Khan with two enemy land units inside its War Stomp stuns both, pays the row's cost and
  stays in `CREEP_GUARD_COMBAT` with its attack;
- a computer's Tauren Chieftain sends Shockwave through the hero he fights: the unit 310 behind the hero on the same
  line takes the row's damage, the unit beside the line none;
- with only flyers in the fight neither War Stomp nor Shockwave is cast;
- a human player's Khan casts nothing;
- one ordinary unit is not stomped, one hero is;
- Silence lands on the attack target and its neighbour inside `Area`, and is not cast again while they are silenced,
  with its cooldown over;
- a creep's channelled Blizzard is not begun.

The rows are 1.29.2's shapes (`targs`, `BuffID`, `Area`, range, cooldown, durations) with costs that are not the
stock ones. Not covered by a test: the cast animation over the cooldown move, which needs a model with a `spell`
sequence.

See also: [autocast](autocast.md), [neutral creep guard](neutral-creep-guard.md), [player AI](player-ai.md).
