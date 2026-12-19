# Warcraft III spells cast by computer players and creeps

## Contract

A unit of a computer player whose AI script runs, or of Neutral Hostile, uses its spells that have no autocast by
itself while it fights. `games/warcraft-3/game/skills/s_ai_cast.c` owns the decision (`S_TryUnitAICast`); the cast
itself is the ordinary one (`S_CastUnitTargetSpell`, `S_CastPointTargetSpell`, `S_CastNoTargetSpell`), so range, the
row's target list, mana, cooldown, magic immunity, Spell Shield and the spell events are those of a player's order.
A heal of `ai_cast_heal_if` that only its mana holds back is still tried in a fight. It goes on the friend an enemy
hit last, after a carried instant mana item has paid for it (`ai_cast_short`, `ai_cast_pay`, #580). This is what
1.29.2's computer Paladin did with a Scroll of Restoration or a mana potion
([player AI](player-ai.md#heroes-use-their-items)).

An ability without a registry row belongs to no class and gets no turn. In the stock lists that is the Archer's Elune's
Grace (`Aegr`, code `AIdd`), whose effect is read from its data alone. Its missing row crashed `ai_cast_short` (#2984).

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

`G_TryUnitCombatAutocast` (`s_skills.c`) is the cast turn of a fighting unit: every 500 ms at the unit's own phase ([acquisition timing](neutral-creep-guard.md#acquisition-timing)),
between two swings or shots (`ai_melee_cooldown`, `ai_ranged_cooldown` in `s_attack.c`, and `ai_melee` once its hit is
dealt) and on the attack-move walk. It first gives the turn to the unit's autocast, then calls `S_TryUnitAICast`, which
acts only when all hold:

1. the owner is Neutral Hostile (`PLAYER_NEUTRAL_AGGRESSIVE`) or a player with a running bot;
2. the unit is attacking a live unit: its move belongs to `CAbilityAttack`, its goal is a unit and
   `attack_target_spawn_time` matches. An attack-move walk has a waypoint as goal, so nothing is cast on the way.

The fight's first turn comes as the unit takes the enemy on: `ai_stand` (`g_ai.c`) calls `S_TryUnitAICast` right
after its acquisition scan has ordered the attack, before the first swing (#912). 1.29.2's creep healers ordered their
first heal 0.04 to 0.45 s into a fight, before anyone was hit (0.53 to 0.77 s), and 0.41 s in while the Footman was
still walking in some 600 away (`tools/parity/probes/ai-heal-timing.j`); its Druids of the Claw took Bear Form 0.1 to
0.4 s in, before the first hit. The engine gave the first turn only once the unit's own first swing had hit.

The chase toward an attack target (`ai_attack_walk` in `s_attack.c`) calls `S_TryUnitAICast` too, on the same
500 ms cadence (`G_ShouldAcquireThisFrame`), while the target is beyond the weapon's reach. That is the opening cast:
a computer's Mountain King who acquires an enemy hero 500 away throws Storm Bolt (range 600) from there instead of
walking into hammer range first. A spell that puts the caster into a cast pose returns it to the chase, as below.

The unit's spells are tried in the order it carries them: `UnitAbilities.abilList`, abilities added at run time
(`UnitAddAbility`), then a hero's learned skills. The first cast ends the turn.

An idle unit gets a turn of its own for healing, raising, Stone Form and Corporeal Form. `ai_stand` (`g_ai.c`), at its staggered acquisition cadence,
after the unit's autocast turn and when it finds no enemy to engage, calls `S_TryUnitAIIdleCast`, which holds for the same owners (rule 1,
`ai_cast_policy_unit`) and tries the rules allowed by `ai_cast_idle`. The heals and corpse spells use the same targets
as in a fight. Stone Form has its own idle threshold. In 1.29.2 the creep Alchemist sprayed and the Paladin and
Death Knight raised the dead with no enemy near (#581).
So after a fight a computer's or a creep's Paladin lights the wounded and a Keeper channels Tranquility, until nobody
near has lost a quarter of its life. Healing Wave and Rejuvenation are not cast idle (#904): with a mate at 40% or 50%
and no enemy near, 1.29.2's creep Shadow Hunter (`tools/parity/probes/ai-heal-pick-4.j`) and Furbolg Shaman
(`ai-heal-timing.j`) cast nothing in 12 s, and a Human computer's Shadow Hunter and Furbolg Shaman on Plunder Isle
(`ai-heal-computer-2.j`, in the AI workers' notes) nothing in 14 s, the Shadow Hunter not after a fight either,
where the Paladins lit the mate. Holy Light waits for its full mana out of a fight (#946): on Lost Temple
(`ai-heal-mana.j`) the creep Paladin, 255 mana, lit a 2000-life camp mate at 40% to 70% at full mana, nothing in 10 s
at 229, 190 or 127 mana, and a second time only once its mana was set full again, on its next idle beat after the
cooldown; the computer's Paladin (`ai-heal-computer-3.j`) lit its Footman at 40% at full mana and nothing in 16 s at
half. So it lights once after a fight and keeps the rest of its mana. Its life rule is the fight's (a whole light
missing). Its Alchemist sprayed 11.7 s after its first idle spray, so Healing Spray needs no full mana.
The idle Holy Light comes on a 3 s beat (`AI_IDLE_BEAT`, `ai_cast_beat`, #946), counted from the Paladin's creation
or from the moment a script's `PauseUnit` let it go (`unitState_t.unpaused`, set by `G_PauseUnit`): on the first
acquisition frame at or after each whole multiple, never at 0. On Lost Temple (`ai-heal-beat-2.j`, `-3.j`) the creep
Paladin ordered its light 3.008 s after it was made, 3.508 s when made at 0.5 s, 3.008 s too when its mate was
wounded only at 1.5 s or a script ordered it to `stop` at 1.5 s, at 7.008 s when paused until 4 s, and with its mana
kept full at 3.008, 9.008, 15.008 and 21.008 s, each after the 5 s cooldown; the computer's Paladin lit at 6.008 s
and, its mana set full, at 12.008 s. Far from town, the computer's Paladin missed the first beat while
[walking home](player-ai-unit-homing.md). A script's stop at 1 s let it heal at 3.008 s. A stopped computer
Priest healed at 0.023 s, as did a user's Priest with Heal on and no script order. The walk occupies the
unit until interrupted or completed. No first order is required to enable healing (#1008).
Stone Form checks every second and Ancestral Spirit every two. The other idle casts keep the acquisition
cadence. The creep Alchemist sprayed at 10.0 and 21.7 s
in one scene and not at all in 25 s in another, and the Paladin raised six corpses at 2.0 s and two at no time in
20 s, so neither follows the 3 s beat.
A healer with an enemy in acquisition range engages it instead and heals from the fight's turn. Only a unit that
stands idle under `ai_stand` gets the idle turn: a unit under an order or on a script's move, on Hold
Position, asleep (`AI_SLEEPING`) or walking back to its camp (`CREEP_GUARD_RETURNING`) is never interrupted, and a
caster does not walk to a wounded friend out of its cast range.

## Which spells

A spell is usable (`ai_cast_usable`) when its registry row is on the shared cast processor (`AB_SPELL`) and is not
`AB_AUTOCAST`, `AB_TOGGLE` or `AB_PASSIVE`, the unit owns it at a level and has its research
(`G_UnitAbilityResearchAvailable`), and `S_SpellCanActivate` passes: cooldown ready, mana for the cost, caster not
stunned, silenced, polymorphed or cycloned.

Each class of spell is one row of `ai_cast_classes`, a function that says whether the spell is of its class, picks a
target and casts. Classification reads the registry row and the ability's data, never a rawcode, so a map's own
ability is cast like the stock one it is made from. There are three classes, tried in this order for each spell:
one enemy unit, an area of enemies, then the spells that support the caster's side.

### One enemy unit (`ai_cast_enemy_unit`)

- The registry row's target type is `SPELL_TARGET_UNIT`.
- The level's `targs` names `enemy` and none of `friend`, `self`, `player`, `ally`; or it names no side at all and
  the registered procedure is a row of `ai_hostile_classes`.

`ai_hostile_classes` exists because 1.29.2 gives some hostile unit spells no side: Purge
(`air,ground,ward,vuln,invu,tree`), Finger of Death (`air,ground,nonhero,structure,ancient,nonancient`), Banish
(`air,ground,nonsapper,organic`), Drain Life (`air,ground,organic`), Siphon Mana (`air,ground,organic,notself`) and
Doom (`air,ground,nonhero,organic`) have the shape of Anti-magic Shell's row. Their procedure says what they do, and that is the class: Finger of Death
(`CAbilityFingerOfDeath`) and Drain (`CAbilityDrain`, `CAbilityDrainNeutral`) damage, Banish (`CAbilityBanish`)
and Doom (`CAbilityDoom`) leave their negative buffs, and Purge (`CAbilityPurge`) strips an enemy's buffs and slows it. A row may carry a
further rule for the target: Purge's is `S_DispelSense`, Dispel Magic's question, so it is cast only on an enemy that
carries a positive dispellable buff. Purge's row (`DataB` 0) deals no summon damage through that rule, so an enemy
summon without a buff is not purged. Aerial Shackles (`Amls`, `air,enemy,organic`) and the Banshee's channelled
Possession (`Aps2`) name `enemy` and are cast by the first rule.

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

**Shared interval for neutral bolts (#1174).** Isolate fights when measuring AI spell choices.
At fixed noon put two Neutral Hostile Rock Golems 4000 apart. For each golem, put a separate
paused enemy Footman 585 east with current and maximum HP 220. Have each Footman deal 10 normal
damage to its golem. In 1.29.2 the second golem issued no Hurl Boulder order at a hit spacing
of 0.999 or 1.000 s. From 1.001 through 1.010 s both ordered, each 0.001 s after its hit.

Removing the first caster, even killing it before the effect, did not release the second one.
An order issued by the script or a first golem without mana left the second one free to cast.
At 0.600 s spacing, replacing either bolt with Firebolt (`ACfb`) or giving Hurl Boulder (`ACtb`)
to a Grunt as the second caster still suppressed the second order. Both cast at 1.200 s.
The AI order path stores the interval on Neutral Hostile's player edict, separate from the
caster's own cooldown. These controls cover only those two spells and that owner.

**Hurl Boulder on a passing unit (#1125).** Give a lone unit a Move from (1600, -6400) toward (3728, -7024)
on Lost Temple with TFT data. Leave the Rock Golem (`ngst`) at (1538, -7131) and its camp intact. In separate
1.29.2 runs the golem chose these attacks. Times are seconds from creation to the first spell effect or melee hit.

| Target | Midnight | Noon | Noon with the other creeps removed |
| --- | --- | --- | --- |
| Peasant | melee 3.440 and 5.300, no spell | boulder 1.750 | melee 3.380, no spell |
| Footman | melee 2.870, boulder 6.391 after retaliation | melee 2.510, boulder 6.361 after retaliation | melee 2.870, no spell in 12 s |
| Paladin | boulder 1.780 | boulder 1.270 | melee 2.750, boulder 5.845 after retaliation |

On an empty map, start a Footman 585 east of the golem and send it northwest past three Forest Troll
Berserkers. With its maximum set to match its current HP, it drew a boulder at 150 and 250 but neither
149 nor 251. With normal regeneration and 420 maximum, 249 drew one and 250 had already climbed past
the cutoff. Changing the number of supporting trolls from zero to one was enough for a Peasant or a
Paladin to draw a boulder. Disabling the trolls' sleep at midnight reproduced the noon orders.

With the same three trolls, order Attack on the golem or Hold Position instead of Move. For either order
the Footman drew a boulder at 150, 220 and 250 HP. At 103, 149, 251 and 420 it drew none in three seconds.

At noon, place one Footman 130 east of a lone Rock Golem. At 220 HP, Attack and Hold Position gave
the first hit on the golem at 0.717 and 0.836 s and order 852252 at 0.718 and 0.837. The effect came
0.470 s after each order. Neither 149 nor 420 HP drew a throw. At 90 east a paused or disarmed
Footman at 149, 220 or 5000 HP drew only melee. With a Forest Troll Berserker beside the golem, both
the paused and disarmed Footmen drew a throw at 220 only. Run these fights separately (#1174).

`ai_boulder_target` requires support for an opener even after Move ends. `ai_boulder_reply` checks
the attacker on the hit itself, without requiring support. The automatic Attack cannot cancel the
pending throw. On the midnight shore the native Footman hit and drew the order at 6.000 s, with the
effect at 6.400. The first melee hit still depends on the chase (#1149).

For a non-Hero the opener requires a camp mate that acquired the target itself. A paused troll
or one occupied with a different enemy gave no help. Put a Berserker 100 east and 100 south of the
golem, with a paused Footman 200 east and 300 south damaging it two seconds before the Peasant
arrives. Kill the Footman at arrival or 0.45, 0.90, 1.35 or 1.80 s earlier. At noon all five cases
and a sixth without the Footman gave a throw. Explicitly ordering the troll to attack the Peasant
gave none in all six. At midnight the troll was asleep at arrival in all twelve trials.

From 585 east, walking northwest, west or southwest gave the same split at noon. A Paladin on
each route drew a throw even with an explicit order on the troll. Both units walking east out of
contact drew none; native creeps still acquire them (#1201). Prior alertness is still approximated from the hour and sleep permission.

**Reacquisition after a camp alert (#1247).** Run
`python3 tools/oww.py parity tools/parity/probes/golem-reacquire.j --record --timeout 120`.
On Lost Temple at noon, the Berserker stands (100, −100) from the Rock Golem. Both have acquisition 500.
A Peasant appears on Hold Position 0.5 s later. Count only the golem's acquisitions of that Peasant, target
orders 852252 on it and attack starts against it over 3.5 s. Check the actual spawn offsets first.

| Peasant offset east | Retail 1.29.2 acquisitions / orders / swings | Engine before | Engine after |
| --- | --- | --- | --- |
| 450, 500 | 1 / 0 / 2 | 2 / 1 / 1 | 2 / 1 / 1 |
| 475, 525 | 2 / 1 / 1 | 2 / 1 / 1 | 2 / 1 / 1 |
| 550, 575 | 1 / 1 / 0 | 2 / 1 / 1 | 1 / 1 / 0 |

Two independent paths caused the distant chase. A golem alerted by a camp mate waited for its own scan
and could walk into range before throwing. `S_TryCampOpener` gives Hurl Boulder its turn at first contact.
Even without moving, the golem's next `G_CreepGuardTick` could treat the Peasant's unreachable Hold Position
attack as an assault on its camp. `creep_guard_is_assailant` now checks weapon reach for held attackers.
The ordinary post-cast acquisition scan still runs. See `t_camp_boulder_acquire.c`.

The original report saw throws at 450 and 500 too. Both retail repeats here went straight to melee there.
These rows do not establish a distance rule for choosing the opening spell.

**A creep's Sleep (#1247, #1684).** Both ROC and TFT list `ACsl` with implementation code `AUsl`
(`python3 tools/oww.py data slk AbilityData ACsl code`, repeat with `--roc`). The AI used to compare
only that implementation with `ACsl`, so stock creeps bypassed the check and slept a lone enemy on
acquisition. `ai_cast_enemy_unit` checks the ability ID too. The hero spell itself keeps its ordinary
target selection. Test: `wc3_creep_sleep_alias.*`.

In `creep-sleep-acquire.j`, a lone Storm-hag and a lone Dark Troll Shadow Priest both acquired a
held Footman at 350 without casting in either engine. A free Footman at 200 hit the priest twice
in retail without drawing Sleep. The priest now ignores the isolated hits here too.

Two separate 1.29.2 runs of `creep-sleep-rifle.j` gave identical probe rows, including acquisitions
and all eleven Sleep orders. Reversing the loop in `Cs_Tick` (last index first for both creations)
changed the first caster from g to c at 1.46 s. The same sites a, b and e never cast in either order.
Those are exactly the sites with no Rifleman 750 west. That second enemy enables a cast on the
attacker. Searching other fights instead sent the spell to the neighbouring Rifleman.

A Neutral Hostile caster's `ACsl` follows the boulder's two triggers, without its life
band. It sleeps an enemy as that enemy's hit lands on it (`ai_hit_reply`, from `S_TryUnitAIHitCast`), or an enemy a
camp mate already fights (`ai_camp_support`, the boulder's support check). The engine used to sleep every enemy at
acquisition. Probes: `tools/parity/probes/creep-sleep-ai.j` and `creep-sleep-support.j` (Harpy Storm-hag `nhrh`, noon,
map units removed). In 1.29.2:

| Case | Sleep |
| --- | --- |
| lone Footman, Paladin or Rifleman, at acquisition | never (about 12 trials) |
| Paladin a Gnoll of the camp fights | at once, 0.01 s after acquisition |
| Gnoll fighting a Footman beside the hag, five copies | 2 (at acquisition, mid-fight), none in 12 s in 3 |
| nine hags shot by Riflemen for 20 s | eleven orders, all on the attacker in the frame of a hit |

Run `python3 tools/oww.py parity tools/parity/probes/creep-sleep-pairs.j --record --timeout 90`.
Repeat with `creep-sleep-range.j` and `creep-sleep-interval.j`. At noon on Lost Temple:

- Fifteen scripted hits from one held Footman drew no Sleep from either caster, including beside
  a Gnoll. Add another held Footman 350 or 750 west and the first hit draws Sleep on the attacker.
  Varying the western distance with the attacker 200 or 400 east gave the same last positive
  distance of 1031 and first negative of 1032. `ai_sleep_company` checks 1000 to the collision edge.
- In fights 4400 apart the priest could answer 1000 ms after the hag ordered Sleep. At 999 ms
  it could not. The neutral player's cooldown uses `S_CastTime()` so those callbacks remain distinct
  inside one frame. Manual orders and the caster's own six-second cooldown stay independent.
- The range sweep agrees on all sixteen cast decisions. With Gnoll support five orders still come
  before the scripted hit here. The nine-hag replay gives eleven replies here too, from five hags
  against six in retail. Acquisition and hit times differ. Tests: `wc3_creep_sleep_gate.*` and
  `wc3_creep_sleep_trigger.*`.

The Dark Troll Shadow Priests in `unit-creep-spells.j` (#2267) can fight before the order at 1 s.
[Setting acquisition to zero](neutral-creep-guard.md) leaves the type's range in place. Retail refuses both
orders. In particular, `r=-1` means the scene has yet to log its own caster's first effect. A buff
on the target alone does not identify the caster. Log the acquired unit and issued target for
`ub_c[9]` and `ub_c[10]`. Both priests acquire the Footman at x=750 before the first 0.1 s poll.
The priest at x=1650 orders Sleep on it and lands the effect at tick 8. Here that priest acquires
the Paladin at x=1776 instead, leaving the Footman's scripted order legal. `wc3_troll_sleep_order.*`
isolates a hit with a second enemy present and compares a legal acquisition range of 100.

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
| `AI_AREA_CASTER`, no target | radius `Area` around the caster | Stomp (`AOws`, `Awrs`, `Awrh`, `Awrg`, `AOw2`), Thunder Clap (`AHtc`, `ACtc`, `ACt2`), Fan of Knives (`AEfk`), Howl of Terror (`ANht`, `Acht`), Taunt (`Atau`, `ANta`), Locust Swarm (`AUls`, `AOls`), Bladestorm (`AOww`), channelled Starfall (`AEsf`) |
| `AI_AREA_POINT`, point target | radius `Area` around the cast point | Flame Strike (`AHfs`, `ANfs`, `ACfs`), Silence (`ANsi`, `ACsi`), Cluster Rockets (`ANcs`), Cloud (`Aclf`), Inferno (`AUin`, `ANin`); channelled Stampede (`ANst`, `Arsp`), Blizzard (`AHbz`, `ACbz`), Rain of Fire (`ANrf`, `ACrf`, `ACrg`), Death and Decay (`AUdd`), Earthquake (`AOeq`), Monsoon (`ANmo`, `ACmo`), Volcano (`ANvc`) |
| `AI_AREA_LINE`, point target | from the caster through the cast point, `Area` to each side | Shockwave (`AOsh`, `ACsh`, `ACst`, `AOs2`, `ANsh`), Carrion Swarm and Crushing Wave (`AUcs`, `ACca`, `ACcv`, `ACc2`, `ACc3`), Breath of Fire (`ANbf`, `ACbc`, `ANcf`), Impale (`AUim`, `ACmp`) |

A unit counts for the area (`ai_area_target`) when it is a live enemy, the row's `targs` let an area effect reach it
(`S_SpellAllowsAreaTarget`: land, air or structure, organic or mechanical, magic immunity, invulnerability), the
caster's player can see it, and it does not carry one of the spell's buffs yet.

Where the cast goes:

- **Around the caster**: where the caster stands (`S_CastNoTargetSpell`).
- **A point**: for the unit the caster is attacking, and only when that unit counts and stands inside the cast range
  `Rng` (`S_CastPointTargetSpell`). A round area is put on the unit's position. A line is cast toward the unit:
  `S_ShockwaveExecute` sends the wave its full `DataC` distance along that direction, wherever the cast point lies,
  as retail's wave does.

How many units retail wants in an area differs per spell, and no data or script states it (`ai_area_worth`): the
area holds the class's `units` that count, or one hero. War Stomp (`CAbilityStomp`, `CAbilityWarStompCampaign`) wants
`AI_CAST_STOMP_UNITS` (3), measured (#674); Flame Strike `AI_CAST_AREA_UNITS` (2), measured. `BZ_COMPAT_GUESS`: the
classes not measured take `AI_CAST_AREA_UNITS`, and the lone hero, which is what a creep's War Stomp on a lone hero
shows in play; one footman is not worth a Thunder Clap. For a line the count is taken in the corridor of length `Rng`.

Five spells burn the caster's side too and are marked `own` in `ai_area_classes`: Flame Strike (`CAbilityFlameStrike`,
`CAbilityFlameStrikeNeutral`), Blizzard, Rain of Fire, Death and Decay and Volcano. For them `ai_area_worth` also
counts the live units of the caster's side, the caster included, that the row's `targs` let the effect reach
(`ai_area_own`), and casts only when the units that count outnumber them. Measured in 1.29.2 (#582, a Neutral Hostile
rank 3 Blood Mage beside a melee of Footmen, units counted within 300 of the target): Flame Strike on 6 enemies beside
2 of its own and on 3 beside 2; none in 35 s on 2 enemies fighting 6 of its own. Before, the own side was not counted
and a Blood Mage burned his Footmen with the enemy's. The other classes (War Stomp, Shockwave, Starfall, ...) hurt
enemies only and ignore the own side.

What this keeps from being wasted, all through the rows' own data:

- War Stomp, Shockwave, Impale and Flame Strike (`targs` without `air`) are not cast for flyers; Cloud
  (`vuln,invu,structure`) only for structures.
- An effect that is still on its victims is not cast on them again: silenced units do not count for a second
  Silence, units under Howl of Terror not for a second Howl.
- Earthquake's row is not structure-only in 1.29.2 (`ground,structure,debris,tree`: it slows land units and damages
  buildings), so it is counted like the other point areas: two land units or a hero.

### Supporting spells (`ai_cast_support`)

Heals, buffs, summons, dispels and self-preservation. The data cannot name these either: in 1.29.2's
`Units\AbilityData.slk` Holy Light's and Death Coil's `targs` are `notself` with no side, Water Elemental's, Feral
Spirit's and Berserk's are `_` like Far Sight's, Dispel Magic's names no side, and `friend` is Invisibility's as much
as Rejuvenation's; Dark Ritual and Death Pact (`player,nonhero`) look like buffs and kill their target. So the class
is the registered procedure again: `ai_support_classes` lists `{ procedure, target type, rule }`, and an alias whose
registry row has another target type is not cast.

| Rule | Procedures (stock rows) | When, on whom |
| --- | --- | --- |
| `ai_cast_holy_light`, unit target | Holy Light (`AHhb`) | as `ai_cast_heal`, but the friend must have lost the whole heal, `DataA` (`ai_heal_whole`, measured, #675) |
| `ai_cast_healing_wave`, unit target | Healing Wave (`AOhw`, `ANhw`, `AChv`) | as `ai_cast_heal`, but any wound is enough (`ai_heal_any`, measured, #676) |
| `ai_cast_heal`, unit target | Death Coil (`AUdc`, `ACdc`), Rejuvenation (`Arej`, `ACrj`, `ACr2`) | a friend (the caster too where `targs` allow it) that has lost `AI_CAST_HEAL_MISSING` (a quarter) of its life (`ai_heal_share`), picked as [who gets the heal](#who-gets-the-heal) says. A row that names no side is for enemies too: with no friend to heal, the attack target takes it when the ability's validation lets it (Holy Light hurts the undead, Death Coil all others) |
| `ai_cast_buff`, unit target | Anti-magic Shell (`Aams`, `Aam2`) | the nearest of the caster and the friends that are attacking a live unit, that does not carry the buff |
| `ai_cast_ally_buff`, unit target | Spirit Link (`Aspl`), Unholy Frenzy (`Auhf`, `ACuf`) | the nearest friend other than the caster that is attacking a live unit and does not carry the buff. 1.29.2's creeps cast both again and again in a fight, never on themselves (#581) |
| `ai_cast_self`, no target | Berserk (`Absk`), Roar (`Aroa`, `ACro`), Battle Roar (`ANbr`), Avatar (`AHav`), Divine Shield (`AHds`, `ACds`) | while the caster does not carry the row's buff; Avatar has no `BuffID` in 1.29.2 and its own validation refuses a second one. Divine Shield goes up as the fight starts, at full life (measured, #677) |
| `ai_cast_save`, no target | Wind Walk (`AOwk`) | the same, only at or under `AI_CAST_SAVE_LIFE` (a third, measured, #678) of the caster's life |
| `ai_cast_summon`, no target | Water Elemental and Lava Spawn (`AHwe`, `ACwe`, `ANwm`/`Aslp`, `ANlm`), Feral Spirit (`AOsf`, `ACsf`, `ACs7`, `ACs9`), Spirit Beast (`ACs8`), Summon Bear, Quilbeast, Hawk (`ANsg`, `ANsq`, `ANsw`), Phoenix (`AHpx`), Spirit of Vengeance (`AEsv`), Mirror Image (`AOmi`) | when none of the caster's summons from this ability is out (`ai_summon_of`: `summon_ability` is the code; the Phoenix is the row's `UnitID` with the caster as owner; an illusion carries a status whose `source_ability` is the code) |
| `ai_cast_dispel`, point | Dispel Magic (`Adis`), Disenchant (`Adcn`), Devour Magic (`Advm`) | centred on the nearest unit in cast range, reachable by the area (`S_SpellAllowsAreaTarget`) and visible, for which `S_DispelSense` holds: a positive dispellable buff on an enemy, a negative one on a friend, or an enemy summon the dispel hurts. That is Abolish Magic's autocast sense (`s_campaign_abilities.c`), shared |
| `ai_cast_heal_ward`, point | Healing Ward (`Ahwd`, `AChw`) | on the friend in cast range (`Rng`, 500) that has lost `AI_CAST_HEAL_MISSING` of its life and has the least left, while none of the caster's wards from the ability lives (`ai_summon_out`). The row has no cooldown in 1.29.2: only the live ward holds a second one back |
| `ai_cast_enemy_ward`, point | Serpent Ward (`AOwd`, `Arsw`), Stasis Trap (`Asta`) | on the unit the caster is attacking, when it stands inside cast range, while none of the caster's wards from the ability lives. Stasis Trap has no cooldown and a 150 s ward |
| `ai_cast_heal_area`, no target | Tranquility (`AEtq`), channelled | when `AI_CAST_AREA_UNITS` (2) units of the caster's side inside `Area`, the caster included, have lost `AI_CAST_HEAL_MISSING` of their life |
| `ai_cast_heal_spray`, point | Healing Spray (`ANhs`), channelled | on the friend in cast range, the caster too, that the spray reaches (`targs`) and has less than `AI_CAST_SPRAY_LIFE` (60%, measured, #581) of its life, the one with the least left |
| `ai_cast_raise`, no target | Resurrection (`AHre`), Animate Dead (`AUan`, `ACad`) | when the spell's own choice of corpse (`S_CorpseSpellTargets`, `s_requested_abilities.c`) finds as many as one cast raises (`DataA`, six): 1.29.2's creeps never raised five (#581) |
| `S_AIAncestralSpirit`, ability update | Ancestral Spirit (`Aast`) | every two seconds with a raisable Tauren or Spirit Walker in range. The immediate order precedes a target order and revival if the corpse fits the food cap |
| `ai_cast_corpse`, no target | Cannibalize (`Acan`, `Acn2`) | every two seconds at half life when idle or a quarter in combat. A hit also triggers a check at half life. The ability's own command handles approaching the corpse |
| `ai_cast_stone`, no target | Stone Form (`Astn`) | every second at 100 HP missing while idle or 150 HP left in combat. Leave at full life |
| `ai_cast_walker`, no target | Corporeal Form (`Acpf`) | every two seconds while ethereal and off cooldown |
| `ai_cast_bear`, no target | Bear Form (`Abrf`) | in combat with another nearby Druid of the same owner still in caster form. The code check matches the shared Metamorphosis procedure |

A ward is a summon (`S_SummonAbilityAt` sets `owner` and `summon_ability`), so `ai_summon_of` finds it as it finds a
Water Elemental.

Both Spirit Walker forms list `Acpf`. In 1.29.2, ethereal Walkers ordered `corporealform` two seconds
after creation, with or without a corpse, Master Training or mana. A Footman, Rifleman or Sorceress 180
away made no difference, even when attacking. Ethereal units cannot start a weapon attack, so the idle turn
must run even with a hostile unit nearby. The shared spell handles the transformation and cooldown.

The reverse is a damage reaction. Hold a solid Walker at 99, 100, 101 or 102 HP and apply a scripted hit.
At both 500 and 1000 maximum life, a Footman or Rifleman triggered `uncorporealform` at 99 or 100 HP
before the hit. Even a scripted Magic attack from a Footman worked, while a Sorceress never provoked it.
Low life alone left the Walker solid. `wc3_ai_cast_walker.*` checks both directions and human control (#1109).

The class casts in a fight, where the turn is the attack's, so a healer heals while it attacks; its healing rules
also cast from an idle stand (above). An explicit order (move, hold, a player's order) is never interrupted. The waste rule (`ai_cast_wasted`) holds as for the other classes:
a unit under Rejuvenation is not rejuvenated again, a caster under Berserk does not go berserk again.

`BZ_COMPAT_GUESS`: `AI_CAST_HEAL_MISSING` is a simple, data-free rule for the heals not measured; the tests assert only
"casts when of use, not when not". `AI_CAST_SAVE_LIFE` is measured (a third, below).

### Toggles (`ai_cast_toggle`)

A toggle (`AB_TOGGLE`) is switched on with its own order (`S_ToggleOrder`, "defend", "immolation"), so the order
events fire and the order checks the research and the mana, while it is off (`A_TOGGLE_ON`) and the rule of its row
in `ai_toggle_classes` holds. Activation requires a fight. Either turn can end Immolation.

| Rule | Procedures (stock rows) | When |
| --- | --- | --- |
| `ai_toggle_pierced` | Defend (`Adef`) | a live unit attacks the caster with a Piercing weapon (`attack1` or `attack2`, whichever is enabled). 1.29.2's creep Footmen switched it on at a Rifleman's first shot and never against Footmen (#581) |
| `ai_toggle_crowd` | Immolation (`AEim`, `ACim`) | `AI_CAST_IMMOLATION_UNITS` (3) enemies the effect reaches (`ai_area_target`) stand inside `Area` around the caster. 1.29.2's creep Demon Hunter lit it beside three and six Footmen, never beside one or two (#581) |

1.29.2's creep Footmen kept Defend on to the end of the fight (retail re-issued "undefend" and "defend"
at the same instant a few times, which is left out). Immolation needs a hit. Three paused Footmen stood beside
a Demon Hunter without lighting it. A single scripted hit lit it immediately, then `unimmolation` came exactly
5 s later even with all three still there. Removing active attackers at different times gave the same 5 s
from the last damage event. One attacker continuing to hit kept it lit for 40 s. The AI checks `hurt_time`
on its next cast turn, so an order can arrive later than the damage event or the five-second mark.

Mana Shield waits for an enemy hit. `S_TryUnitAIHitCast` checks the life just **before** the hit on a survivor.
A level 10 Sea Witch, with 925 or 2000 maximum life and full mana, raised it at 97 through 100 HP, never at
101 through 104. A paused Footman and a paused Sorceress dealing a single scripted hit gave the same result.
Neither low life alone nor attacking the paused enemy triggered the order.

`games/warcraft-3/game/tests/t_ai_cast_toggle.c` (`'wc3_ai_cast_toggle.*'`): a creep Footman shot by a Piercing
attacker switches Defend on and fights on, one fighting Normal attackers does not, nor does a human player's; a creep
with Immolation does not light it beside two enemies and lights it beside three.

### What counts as wasted

- **The target already carries one of the spell's buffs.** The row's `BuffID` list is compared with the retail buff
  of each status on the target (`G_UnitStatusBuffCode`, which reports the engine's stun status `Bstu` as `BPSE`). A
  stunned unit is not stunned again, a hexed one not hexed again. The area class counts such a unit as not there.
- **The ability's own validation.** What the order refuses is never cast: Possession and Devour above their level
  cap (`DataA`), Control Magic on a unit that is not summoned or costs more mana than the caster has, and Mana
  Burn on a unit without a mana pool. The last one was missing: 1.29.2 answers that order with `Targetmanauser`,
  "Must target a unit with mana." (`Units\CommandStrings.txt`), and `mana_burn_validate` (`s_ability_stubs.c`) now
  refuses it for players too.

### Thresholds measured in 1.29.2

`tools/parity/probes/ai-cast-thresholds.j` and `ai-cast-thresholds-b.j` (#584) put one Neutral Hostile caster, with no
AI script anywhere, into 40 s scenes against player 0's Footmen (1500 life where one or two fight) and logged every
spell effect with the life of caster and target. Heroes were level 10 with rank 3 of the spell. In the heal scenes a
paused Footman of the caster's side stood 300 from the fight with its life set, the caster fighting one Footman.

| Guess | Engine | Retail | Issue |
| --- | --- | --- | --- |
| `AI_CAST_STOMP_UNITS`, War Stomp (`AOws`) | 3 units | none on 1 or 2 Footmen in 40 s; on 3, 4 and 5 at once (0.9 s in), then every 7 s | matches (#674) |
| `AI_CAST_AREA_UNITS`, Flame Strike (`AHfs`) | 2 units | none on 1 Footman; on 2 at once (1.7 s in) | matches |
| `ai_heal_whole`, Holy Light (`AHhb`, heals 600) | the whole heal lost | none on a Footman stepped from 94% to 29% (298 missing at most), nor on a 2000-life Footman at 80% (400 missing); at once on one at 60% (800 missing): the friend misses the whole heal | matches (#675) |
| `ai_heal_any`, Healing Wave (`AOhw`) | any wound | at once on a Footman at 95%, then on itself at 94% and 95% each 9.5 s | matches (#676); retail chose itself at 94%, hit last, over the Footman stepped down to about 80%: [who gets the heal](#who-gets-the-heal) |
| `AI_CAST_HEAL_MISSING`, Rejuvenation (`Arej`, heals 400) | a quarter lost | only on itself, at 36%; never on the Footman down to 29% | not settled |
| `ai_cast_self`, Divine Shield (`AHds`) | as the fight starts | at full life, 1.2 s into a fight with six Footmen and with one | matches (#677) |
| `AI_CAST_SAVE_LIFE`, Wind Walk (`AOwk`) | at or under a third | at 32%, four Footmen around; then (below) at 33.1-33.2%, never at 33.5% or 34% | matches (#678) |

So retail has no single threshold per guess: the count and the heal differ per spell.

### Who gets the heal

`ai_cast_heal_if` (Holy Light, Healing Wave, Death Coil, Rejuvenation) takes, among the friends in cast range and the
caster, the one an enemy hit last while still in a fight (`edict_t.hurt_time`, set by `T_Damage`, and
`unit_affectingcombat`), when its rule says it is worth the heal and the spell can take it. Otherwise it takes the
friend created first that is (`edict_t.serial`), the caster after every other. Healing Ward and Healing Spray still
take the one with the least life: not measured.

Measured with `tools/parity/probes/ai-heal-pick.j`, `-2.j`, `-3.j` and `-4.j` (#804): a creep Paladin (Holy Light rank
1) or Shadow Hunter (Healing Wave rank 1) in a fight, two paused creep Ogres of 2000 life beside it, X created before
Y, 30 scenes, each heal logged with every unit's life.

- With no friend hit, every heal went to X: at 50% before Y at 30%, 600 away before Y 200 away, at 80% before Y at
  51% of a smaller pool, twice in a row. So neither life, distance nor what is missing decides; the order of creation
  does. The first heal of every fight went to X, though Y had taken its first hit by then in 7 scenes (the decision
  came before that hit).
- A friend under attack took the later heal at 47%, 67% and 37% against X at 60%, 50% and 67%, and the Shadow Hunter,
  hit by its own Footman, waved on itself at 99% over X at 37% and Y at 50%.
- Hit last, a Paladin cannot light himself (`notself`): he lit X at 50%, not Y at 57% whom another Footman was
  hitting. Of two friends both under attack either took the later heal (Y at 37% once, X at 62% once): whoever was
  hit last.
- With X and Y at 50% and no enemy near, the Shadow Hunter cast nothing in 12 s; the engine healed from an idle
  stand until #904.

A computer player's caster takes that friend nobody hit only at its full mana; Neutral Hostile's at any mana (#1548).
Measured with Holy Light, a Paladin hit by a Footman beside a friend at 70% (or 40%) that nobody hit:

| Paladin | Mana | Lit the friend nobody hit |
|---|---|---|
| computer (`ai-hero-restoration.j`, #1548 run 1) | 155 of 155 | every cooldown, friend paused or not, at 70% or 40% |
| computer (#1548 runs 1 and 2) | 70, 100, 125, 135, 145 of 155; 125, 135, 155, 200 of 310 | never in 45 s |
| creep (`ai-heal-unhit-creep.j`) | 255 of 255, 70 of 255 | at once, Paladin hit or not, friend paused or not, Ogre or Knight |

Run 3 put a computer Death Knight (Death Coil) beside a Ghoul at 70% and a computer Shadow Hunter (Healing Wave)
beside a Knight at 70%, each hit by a Footman, at 155, 140 and 100 of 155 mana. The Death Knight coiled nobody in
45 s at any of them, not the Footman either, so Death Coil never takes the un-hit friend for a computer's caster
(`t_ai_heal_unhit_coil.c`). The Shadow Hunter waved on itself, the friend hit last, every cooldown at all three, so
Healing Wave never reached the un-hit friend and keeps the Paladin's rule unmeasured. Paladins beside it lit at 155
and not at 140 again.

A friend an enemy hit is lit at any mana by both (run 3 of #580). Whether the computer's Paladin must itself be hit is
not settled: one attacking a paused Footman left it for another scene's fight. Test `t_ai_heal_unhit_mana.c`.

1.29.2 decides a heal on each hit a friend takes once the spell is ready (`ai-heal-timing.j`: each later wave and
light was ordered at the instant of a hit, 0.0 to 0.01 s after it), the first at the fight's start; the engine decides
on the cast turn (300 ms) and takes the friend hit last, which is the same unit unless two were hit within one turn.
The engine's first turn of a fight came after the enemy's first hit, so the probes' native runs sent the first wave on
the caster (or a friend hit first) where 1.29.2 healed the friend created first; it now comes as the fight starts
(#912, [When a unit gets its turn](#when-a-unit-gets-its-turn)). Native after #804: probe 1 had 7 differences (was
12), 2 had 6 (6), 3 had 9 (9), 4 had 9 (12), all of them first heals, which of two units hit within a turn, and the
idle heal of #904.

`tools/parity/probes/ai-cast-wind-walk.j` (#678) set a creep Blademaster's life lower in steps while he fought
Footmen of 50000 life, which outlast a scene (a first try with 1500-life Footmen lost them before the low steps):

| Scene | Steps | Wind Walk |
| --- | --- | --- |
| One Footman | 40% down in 1% every 3 s | 0.3 s after the step to 33.0%, at 33.1% (his regeneration); none in the 3 s at 34% |
| Three Footmen | the same | at 33.2%, 1.6 s after the step to 36%, their hits having taken the rest |
| One Footman | 34.5% down in 0.5% every 3 s | at 33.1%, 2 s after the step to 33.5%, a hit having taken it under a third; none at 33.5% before |

So the line is a third of his life, whatever the number of enemies. The probe's 30 s form for
`python3 tools/oww.py parity tools/parity/probes/ai-cast-wind-walk.j --record` gave the same twice (33.1%, 32.9%,
33.1%). The engine's Blademaster once got his cast turn only as a fight started (#819): his swing animation outlasts
his weapon cooldown, so `attack_melee_cooldown` starts the next swing from the animation's end and the "stand ready"
move, where the turn was, never ran. The turn now also comes in the swing once its hit is dealt (`ai_melee`), which is
time between two swings as well; a swing's windup, before the hit, still has none (not measured). Ranged attackers
enter "stand ready" at release (`throw_missile`) and always had it. Test: `t_ai_cast_swing_chain.c`.

After the cast, `tools/parity/probes/ai-cast-wind-walk-after.j` (one Footman, the Blademaster held at 30%, recorded
twice): 1.29.2's Blademaster lands one more hit in that second and then, for the 33 s left, has no order, keeps the
Wind Walk buff, stands where he was, hits nothing and casts nothing. The engine's took his attack up again, broke
the Wind Walk and cast it again each 5 s cooldown, until the cast ended his attack and Wind Walk held his acquisition
([invisibility](invisibility.md#wind-walk-lifecycle), #875). `tools/parity/probes/wind-walk-acquire.j` found the
same of a player's Blademaster: no order after a Wind Walk cast mid-attack, and no attack on a creep Footman that came
150 from him while it lasted.
The same probe has the engine's Blademaster missing a hit every sixth second, his swing waiting for its animation
([#874](https://github.com/saschb2b/open-work-work/issues/874)); and 1.29.2 publishes each AI cast as an issued
order first (`order windwalk`), the engine does not ([#872](https://github.com/saschb2b/open-work-work/issues/872)).

## After the cast

The cast interrupts the attack: the caster turns, waits out its cast point and holds its backswing
([spell cast phases](spell-cast-phases.md)). `S_TryUnitAICast` wraps the cast in `S_SpellInterrupt`, so the cast
thinker keeps the attack's move and goal and puts them back after the backswing, while the target lives; the next
swing follows and a creep stays in `CREEP_GUARD_COMBAT`. A move the spell gives the caster, such as Devour's walk to
its victim, is the spell's own and stays. Before the cast phases (issue #587) the attack was put back by hand over
the cast poses of Thunder Bolt and Holy Light, which are gone.

A cast can end the caster (Possession) or take the target out of the fight (Cyclone, Devour, Charm); the attack then
ends through its usual target check and the unit acquires again.

### The order it issues

Each cast, in a fight or idle, issues the spell's order before the cast begins, as a player's click does
([issued-order events](issued-target-order-events.md#command-card-spell-clicks)). `ai_cast_any` wraps its turn in
`S_SpellIssues`, so `spell_cast_begin` (`s_spell.c`) publishes the immediate, target or point event with
`S_AbilityOrder`'s order, once the cast is accepted. 1.29.2's creep Blademaster logged `order windwalk` and then
`cast Wind Walk` at one instant, three times (`tools/parity/probes/ai-cast-wind-walk.j`). Its creep Paladin,
Shadow Hunter and Shadow Priest logged `holybolt`, `healingwave` and `creepheal` at their targets, 0.3 to 0.9 s
before each heal took effect (`tools/parity/probes/ai-heal-timing.j`). Before (#872), only the spell's own events
fired, so a trigger on `GetIssuedOrderId` missed every computer's and creep's spell. A toggle goes on through its
order native, which publishes its own event. Not measured: what `GetUnitCurrentOrder` reads once the caster has
taken its attack back up. Here it reads the spell's order until the unit stands idle.

### Holding a channel

A channelled spell (`AB_CHANNEL`) puts its caster to stand (`spell_begin_channel` in `s_spell.c`), which ends the
attack the cast turn belongs to; `S_TryUnitAICast` leaves that stand alone (it thinks `ai_stand`, not `ai_idle`). The
channel then lasts until its thinker ends it, or until the unit is stunned, silenced or killed or moves
(`spell_run_frame`), or is ordered (a player's or a script's order cancels it). Nothing automatic re-tasks it:

| Path | What holds the channel |
| --- | --- |
| Acquisition and the cast turn (`ai_stand`) | `G_ShouldAcquireThisFrame` answers no while the unit channels (it did before) |
| Retaliation to a hit (`T_DamageInternal`), a creep camp's and a player's call for help (`G_CreepGuardCallForHelp`, `G_UnitCallForHelp`), a sale's or a building's aggro, a lure, a creep's re-target | `order_attack_internal` (`s_attack.c`) starts no automatic attack on a channelling unit. `S_OrderAttack`, the player's and the script's Attack, cancels the channel first and is not affected |
| A creep camp's leash (`G_CreepGuardTick`) | a channelling creep stays in `CREEP_GUARD_COMBAT`; the tick used to see a standing creep, end its combat and walk it home |
| A computer's army orders (`AttackMoveKill`, `CaptainAttack`, the assault fallback, the defense of an ally in `g_bot.c`) | `G_BotAttackMove` skips a channelling member, which takes the next refresh. A retreat or a flee is a move order and still interrupts it |

A computer's or a creep's area channel (a channelled row of `ai_area_classes`: Blizzard, Rain of Fire, Death and
Decay, Earthquake, Monsoon, Volcano, Stampede, Starfall) also ends once no unit that counts for its area (`ai_area_target`)
stands in it: `S_AIChannelSpent` (`s_ai_cast.c`), asked by `spell_run_frame` every frame, looks around the channel's
point, or around the caster for Starfall. Measured in 1.29.2 (#582): a Neutral Hostile Archmage's rank 3 Blizzard (10
waves, one a second) ended 5.4 s after its first wave, 3.4 s after the six Footmen under it ran off.
`BZ_COMPAT_GUESS`: how often retail looks is not known; the engine looks every frame. Before, the caster channelled
over nobody until the spell ran out. A human player's channel is the player's to end.

Before, the first hit a channelling unit took started a retaliation under the live channel: it swung at its
attacker, or walked to it and lost the channel at the first step. That reached a human player's channelling hero too,
and is fixed for every unit. When the channel ends the unit stands; its next acquisition takes up the fight again
and a creep's guard follows its ordinary combat end.

## Left out

For the sessions that add the next classes. Each needs a rule of its own and is listed with why the rule above does
not cover it.

| What | Stock examples | Why not yet |
| --- | --- | --- |
| A summon at a point | Tornado (`ANto`) | 1.29.2's creep Sea Witch never cast it (#581), so it stays left out |
| Channelled support spells | Big Bad Voodoo (`AOvd`) | 1.29.2's creeps never cast it (#581) |
| Other summons at a point | Sentry Ward (`Aeye`), Force of Nature (`AEfn`, `ACfr`), Rain of Chaos, Dark Portal, Pocket Factory | Sentry Ward is for scouting, not a fight; Force of Nature needs trees to turn |
| Point spells for no one | Detonate (`Adtn`, which kills its Wisp), Far Sight, Flare, Blink | no enemy and no friend in need |
| Buffs whose use needs judgement | Invisibility (`Aivs`), Lightning Shield (`Alsh`, `ACls`), Dark Ritual (`AUdr`), Death Pact (`AUdp`) | 1.29.2's creeps never cast Invisibility or Lightning Shield (#581); Dark Ritual and Death Pact kill their own unit |
| Unit spells whose `targs` name no side, not yet classed | Frost Nova's `ACbf` and `Afrb` | each needs its procedure checked before it becomes a row of `ai_hostile_classes`; Purge, Finger of Death, Banish, Drain and Doom are rows now |
| Purge on a friend | Purge (`Aprg`) on an ally under a negative buff | `purge_execute` strips a friend's negative buffs without slowing it, but the hostile class casts on enemies only; a rule for when freeing an ally is worth the mana is not written |
| Transforms | Metamorphosis (`AEme`) | Even groups of eight level 10 creep Demon Hunters never used it against a Rifleman (#581) |
| Item spells | wands, scrolls | carried as items, not in the unit's ability list; `G_BotUpdateHeroItems` (`g_bot.c`) has its own policy |

### Measured in 1.29.2

`tools/parity/probes/ai-cast-left-out.j` (#581) put Neutral Hostile casters, with no AI script anywhere, into eight
40 s scenes against player 0's Footmen (1500 life) or Riflemen and logged every spell effect and order of theirs.
Heroes were level 10 with the spell learned. The initial probe omitted Cannibalize research (`Ruac`).

| Spell | Retail | Engine |
| --- | --- | --- |
| Bladestorm, Stampede | cast 1.2 s and 0.5 s into a fight with six Footmen | area class (above) |
| Doom | cast 10 s in, on a Footman at 9% of its life | `ai_hostile_classes` |
| Spirit Link, Unholy Frenzy | cast every 2 to 3 s on fighting friends (Footmen, heroes, Skeletons, a Doom Guard), never on the caster | `ai_cast_ally_buff` |
| Healing Spray | cast once, 34 s into a fight beside four Footmen that started at half life | `ai_cast_heal_spray` |
| Resurrection, Animate Dead | cast 2 s in, beside four dead Footmen and two dead Tauren | `ai_cast_raise` |
| Ancestral Spirit | ordered 2 s in beside the dead Tauren | `S_AIAncestralSpirit` |
| Immolation | turned on 4 s into a fight and stayed lit under attack | `ai_toggle_crowd` (below) |
| Defend | turned on and off again and again against Riflemen | `ai_toggle_pierced` (below) |
| Bear Form | cast 4 s into the fight | `ai_cast_bear` |
| Stone Form | cast by a Gargoyle at 33% of its life | `ai_cast_stone` |
| Spell Steal | autocast turned on at once (`spellstealon`); then stolen every 3 s from Footmen under Inner Fire | `auto=Asps` enables the existing Spell Steal autocast |
| Tornado, Metamorphosis, Invisibility, Lightning Shield, Big Bad Voodoo | never in 40 s (Big Bad Voodoo also not beside four friends at a quarter of their life) | not cast |
| Mana Shield | never in this scene. The low-life hit probe above found the trigger | `ai_cast_hit` |
| Cannibalize | never without research. With `Ruac` and a corpse, Ghouls and Abominations ate at 170/340 and 587.5/1175 when idle or hit, at 85 and 293.75 while fighting a paused enemy, never one HP higher. A ready corpse triggered at 2 s and a freshly killed Footman at 4 s | `ai_cast_corpse` and `ai_cast_hit` |

`tools/parity/probes/ai-cast-left-out-2.j` (#581, part 2) puts one rule at a time to the test: 23 scenes of 10 to
30 s, the same creeps and enemies, and life stepped down where a threshold is sought.

| Spell | Retail | Engine |
| --- | --- | --- |
| Defend | two creep Footmen: on 0.5 s into a fight with two Riflemen, at the first shot, and kept on for 25 s; never in 25 s against two Footmen | `ai_toggle_pierced` |
| Immolation | a creep Demon Hunter: lit as three or six Footmen reached him (1.1 s and 1.3 s in), never in 15 to 20 s beside one or two | `ai_toggle_crowd` |
| Resurrection | a creep Paladin, level 10: cast 2.0 s in beside six dead Footmen of its camp, in a fight and out of one; never in 20 s beside one to five | `ai_cast_raise` |
| Animate Dead | a creep Death Knight, level 10: the same, 2.0 s in beside six, never beside one to five | `ai_cast_raise` |
| Healing Spray | a creep Alchemist, level 10, beside paused Footmen of its camp: in a fight, sprayed within 1 s of a Footman stepped to 59% (alone, from 61% or 62%) or 55% (one of four, from 90% in steps of 5), never while it stood at 60% for 3 s; then again every 6 to 9 s while one stayed under 60%. Out of a fight, at 10.0 s and 21.7 s with the Footman under 60% since 6 s: the idle turn is slower | `ai_cast_heal_spray`; the engine's idle turn runs at the acquisition cadence |
| Ancestral Spirit | Give a Master Spirit Walker 600 mana and kill a friendly Tauren 120 away. Set the food cap a second later, once used food settles. At one to four spare, immediate order 852490 every two seconds with no mana lost. At five and six, the same order also targeted the corpse that instant and the effect followed 0.681 s later. No order without training, at 100 mana or for a Footman | `S_AIAncestralSpirit` checks [the corpse edge and retry time](ancestral-spirit.md) |
| Stone Form | Hold Gargoyles at fixed HP with 410 or 1000 maximum. At 1 s idle, 310 and 900 transformed, 311 and 901 did not. With an enemy Rifleman 220 away both transformed at 150 and stayed aloft at 151. Heal a statue to 410 three seconds later and it immediately orders `unstoneform`. Eight statues healed to 354–410 all waited for full HP | entering leaves no cooldown ([Stone Form](stone-form.md#cooldown)), so the inverse is available |
| Bear Form | One to seven trained Druids spaced 70 apart beside a Rifleman gave zero to six bears, leaving one caster. A paused partner counted at 332 but not 333. Setting both Druids’ collision to 16 moved those limits to 316 and 317. Two Druids alone stayed casters | `ai_cast_bear` uses 300 plus collision. Both Druids have the same unit type in these controls |

Known rough edges of the channels and wards:

- A channel ends as soon as its area holds no enemy, where retail's lasted 3.4 s past that in the one measurement.
- Serpent Ward and Stasis Trap are placed one at a time; a retail Shadow Hunter keeps several wards up.

Known rough edges of the area class:

- The own side is counted only against the enemies at the attack target: the caster does not look for a point where
  fewer of his own stand.
- The point is the attack target's position, not the best point of the fight, and a caster whose attack target does
  not count (a flyer for Flame Strike) casts nothing although land units stand beside it.
- A line is counted along `Rng`, not along the wave's own distance (`DataC` for Shockwave, `DataB` for Carrion
  Swarm).
- Stomp's execute hits land units only whatever its row says, and Thunder Clap's hits flyers although its row says
  `ground`: the count follows the row.
- Taunt and Locust Swarm leave no buff on their victims; only the cooldown spaces their casts.

Known rough edges of the supporting class:

- Out of a fight only the healing rules run; a buff, a summon or a dispel waits for the next attack.
- A healer that stands idle out of cast range of the wounded does not walk to them, as in 1.29.2 (#582): a Neutral
  Hostile Paladin left a Footman of its side at 30% of its life 800 away for 35 s, and a computer's Paladin healed a
  Phoenix in range instead of walking to that Footman. The creep Paladin did not heal the Footman 800 away either,
  although that is Holy Light's `Rng`; the engine's range check would.
- Dispel Magic's area also strips the buffs of the caster's own units beside its target, and Anti-magic Shell
  dispels its bearer's own positive buffs before it shields; neither is weighed.
- After a Wind Walk the caster stands invisible, as 1.29.2's creep Blademaster did
  ([invisibility](invisibility.md#wind-walk-lifecycle)); the computer's retreat (`g_bot.c`) decides whether the hero
  then flees.
- Holy Light's and Death Coil's hostile use is tried only on the attack target, after no friend needs healing.
- A summon's "out" check reads `owner`, which a recycled caster slot could match; the Phoenix's own replacement uses
  `phoenix_owner_spawn_time` for that.

Known rough edges of the first class:

- The caster does not walk into cast range; it casts on what is in range from where it fights or chases.
- A computer player's Sleep is cast on the unit the caster is attacking, and its next hit wakes it. Nothing in the
  data says that a buff breaks on damage. A creep's waits for a hit or a camp mate
  ([a creep's Sleep](#one-enemy-unit-ai_cast_enemy_unit)).
- Mana is not saved for anything: the first usable spell in the unit's list is cast as soon as it can be.

## Extending

Add a function with the class's rule and one row to `ai_cast_classes`; `ai_cast_usable` (owned, researched, ready,
affordable) has already passed when it is called. Keep the cast on the ordinary path (`S_CastUnitTargetSpell`,
`S_CastPointTargetSpell`, `S_CastNoTargetSpell`) and reuse `ai_cast_wasted` for buffs. A new procedure whose effect is
an area of enemies is one row of `ai_area_classes`, and a new supporting procedure one row of `ai_support_classes`
with the rule it follows (a new rule is a function beside `ai_cast_heal`). A unit spell whose row names no side but
whose effect is hostile is one row of `ai_hostile_classes`. A channelled spell needs nothing more: its channel is
held as [Holding a channel](#holding-a-channel) says. A spell whose execute replaces
the caster's move is already put back into its attack by `S_TryUnitAICast`. A unit that is not attacking reaches the policy only through
`S_TryUnitAIIdleCast` from `ai_stand`, which casts the rules `ai_cast_idle` names; a new idle rule is one more name
there.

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

- a Neutral Hostile Centaur Khan with three enemy land units inside its War Stomp stuns all three, pays the row's cost
  and stays in `CREEP_GUARD_COMBAT` with its attack;
- a computer's Tauren Chieftain sends Shockwave through the hero he fights: the unit 310 behind the hero on the same
  line takes the row's damage, the unit beside the line none;
- with only flyers in the fight neither War Stomp nor Shockwave is cast;
- a human player's Khan casts nothing;
- one ordinary unit is not stomped, one hero is;
- Silence lands on the attack target and its neighbour inside `Area`, and is not cast again while they are silenced,
  with its cooldown over;
- a creep's channelled Blizzard is cast and held instead of its attack.

`games/warcraft-3/game/tests/t_ai_heal_first.c` (`'wc3_ai_heal_first.*'`): a creep Shadow Hunter orders its first
Healing Wave, on the friend created first, before anyone is hit when a Footman beside him attacks, and while the
Footman walking in from 700 away is still more than 300 away.

`games/warcraft-3/game/tests/t_ai_cast_order_event.c` (`'wc3_ai_cast_order_event.*'`): a creep Blademaster's Wind
Walk, a creep Paladin's Holy Light and a creep Archmage's Blizzard each fire their immediate, target or point
issued-order event, with the spell's order and target, before the spell's effect.

`games/warcraft-3/game/tests/t_ai_cast_area_count.c` (`'wc3_ai_cast_area_count.*'`): a creep Tauren Chieftain does
not stomp two Footmen and stomps three; a creep Blood Mage casts Flame Strike on two.

`games/warcraft-3/game/tests/t_ai_cast_divine_shield.c` (`'wc3_ai_cast_divine_shield.*'`): a creep Paladin at full
life raises Divine Shield within 3 s of meeting an enemy, and none without one.

`games/warcraft-3/game/tests/t_ai_cast_healing_wave.c` (`'wc3_ai_cast_healing_wave.*'`): a creep Shadow Hunter
waves on a friend at 95% and sends no wave while no one is wounded.

`games/warcraft-3/game/tests/t_ai_heal_pick.c` (`'wc3_ai_heal_pick.*'`): the first Holy Light and the first Healing
Wave of a fight go to the friend created first, though another or the caster has less life; the caster takes its own
wave with no friend wounded; a friend hit last takes the light at 70%, the caster hit last its wave at 99%; hit last
himself, or with the friend hit last nearly whole, the Paladin lights the friend created first.

`games/warcraft-3/game/tests/t_ai_cast_holy_light.c` (`'wc3_ai_cast_holy_light.*'`): a creep Paladin does not light
a friend missing 150 of 400 (more than a quarter, less than the heal) and lights one missing 220 of 5000.

`games/warcraft-3/game/tests/t_ai_cast_forms.c` (`'wc3_ai_cast_forms.*'`) covers the life, group and food
boundaries above through the ordinary idle and combat thinkers, including human control.

`games/warcraft-3/game/tests/t_ai_cast_raise.c` (`'wc3_ai_cast_raise.*'`): a creep Paladin beside five corpses casts
no Resurrection and beside six raises all six, in a fight and out of one; a creep Death Knight's Animate Dead the same.

`games/warcraft-3/game/tests/t_ai_cast_spray.c` (`'wc3_ai_cast_spray.*'`): a creep Alchemist does not spray a friend
at 62% and sprays one at 58%, in a fight and out of one.

`games/warcraft-3/game/tests/t_ai_cast_wind_walk.c` (`'wc3_ai_cast_wind_walk.*'`): a creep Blademaster held at 34%
of his life for 3 s of a fight casts no Wind Walk, and at 33% casts it at once.

`games/warcraft-3/game/tests/t_ai_cast_swing_chain.c` (`'wc3_ai_cast_swing_chain.*'`): with a swing animation longer
than the weapon cooldown, so the swings chain, a creep Blademaster whose life is set to 33% mid-fight casts Wind Walk
within 0.6 s, and at 34% none in 3 s; a creep Paladin heals a fellow creep wounded mid-fight by 400.

`games/warcraft-3/game/tests/t_ai_cast_support.c` does the same for the supporting class
(`python3 tools/oww.py test wc3-engine 'wc3_ai_cast_support.*'`):

- a computer's Paladin heals a friend at half life with Holy Light for the row's amount and goes on with his attack;
  a friend at full life, one with a scratch and the (not undead) enemy hero get nothing;
- the same Paladin of a human player heals nobody;
- a computer's Archmage summons one Water Elemental, no second one while it is out, and a new one once it is gone;
- a Neutral Hostile Furbolg Shaman rejuvenates a wounded Furbolg with `ACr2` (an alias without a cooldown), stays in
  `CREEP_GUARD_COMBAT` and does not cast again while the Furbolg carries `Brej`;
- a computer's Paladin raises Divine Shield as his fight starts, at full life, and not again while it lasts;
- Dispel Magic is not cast while nothing would be removed, and is once the enemy carries a positive buff;
- Berserk is cast once and not again while it lasts.

`games/warcraft-3/game/tests/t_ai_cast_ultimates.c` and `t_ai_cast_ally_buffs.c` cover the spells measured above
(`python3 tools/oww.py test wc3-engine 'wc3_ai_cast_ultimates.*'`, `'wc3_ai_cast_ally_buffs.*'`):

- a computer's Blademaster and Beastmaster cast Bladestorm and Stampede among two Footmen and not beside one; a
  computer's Pit Lord dooms the Footman he fights and not an enemy hero;
- a computer's Spirit Walker and Necromancer link and frenzy the Footman fighting beside them, and nobody when they
  fight alone;
- a human player's casters cast none of them; creep casters cast no Tornado, Big Bad Voodoo, Invisibility or
  Lightning Shield.

The casting tests failed before these rows.

`games/warcraft-3/game/tests/t_ai_cast_channel.c` covers channels, wards, the side-less class and the opening cast
(`python3 tools/oww.py test wc3-engine 'wc3_ai_cast_channel.*'`):

- a computer's Archmage channels Blizzard over the Footman he fights and holds it for all six waves (6 s, [wave spell timing](wave-spell-timing.md))
  while both Footmen hit him and his computer's `AttackMoveKill` is refreshed: he neither strikes back nor moves, the
  second Footman takes every wave, and after the storm he attacks again;
- the same Blizzard on a Neutral Hostile caster keeps its guard in `CREEP_GUARD_COMBAT` through the channel;
- a computer's Witch Doctor places no Healing Ward while nobody is hurt, one on the ally at half life, and no second
  one while it lives (the row has no cooldown);
- a computer's Shaman leaves its ally's positive buff alone and Purges the one on the enemy it fights;
- a computer's Mountain King throws Storm Bolt at an enemy hero while still more than 300 away, and the chase goes on;
- a computer's Keeper of the Grove channels Tranquility once two friends around him are at half life, not before;
- the same Archmage, Witch Doctor, Shaman and Mountain King of a human player cast nothing.

The Blizzard test failed before this change on the retaliation (`order_attack_internal`) and on the army refresh
(`G_BotAttackMove`), the creep test on the leash (`G_CreepGuardTick`).

`games/warcraft-3/game/tests/t_ai_cast_friends.c` covers the caster's own side
(`python3 tools/oww.py test wc3-engine 'wc3_ai_cast_friends.*'`):

- a computer's Blood Mage casts no Flame Strike on one enemy Footman beside three of his own, and casts it on four
  enemies beside himself alone;
- a computer's Archmage ends his Blizzard within 2 s of the Footmen walking out of it, a human player's storms on;
- an idle computer Paladin does not walk to a wounded ally 1200 away, nor does a human player's.

The first two failed before this change.

`games/warcraft-3/game/tests/t_ai_heal_idle.c` covers the idle turn
(`python3 tools/oww.py test wc3-engine 'wc3_ai_heal_idle.*'`):

- after a fight is won, a computer's Paladin lights the ally that came out of it wounded once, and spends nothing more
  once that ally is above three quarters of its life;
- the same Paladin on a move order walks on past a wounded ally, and a human player's Paladin heals nobody by himself;
- an idle Neutral Hostile Furbolg Shaman leaves the wounded Furbolg of its camp be and stays where it is.

`games/warcraft-3/game/tests/t_ai_creep_idle_heal.c` (`'wc3_ai_creep_idle_heal.*'`): a creep Shadow Hunter sends no
Healing Wave in 12 s to a camp mate at half its life (it did before #904), and a creep Paladin lights one at 40%.
`t_ai_creep_idle_mana.c` (`'wc3_ai_creep_idle_mana.*'`): the creep Paladin at nine tenths of its mana lights nobody,
at full mana lights the mate once in 12 s, and lights it again once its mana is full again; all three failed before
#946.
`t_ai_idle_beat.c` (`'wc3_ai_idle_beat.*'`): a creep Paladin lights its mate 3 s after it was made and not before,
also when the mate was wounded at 1.5 s, lights again on the 9 s beat after the cooldown and not at 8 s, and, paused
until 4 s, lights at 7 s and not at 6; all four failed before #946. A fifth round-trips `unitState_t.unpaused`.
`t_ai_computer_idle_heal.c` (`'wc3_ai_computer_idle_heal.*'`): a computer's Shadow Hunter and Furbolg Shaman heal
nobody in 14 s beside its Footman at 40%, and its Paladin lights the Footman once at full mana and not at half; all
four failed before #904's last part.

The same file holds the computer heroes' regeneration items ([player AI](player-ai.md#heroes-use-their-items)).

`wc3_ai_cast.spells_not_meant_for_an_enemy_are_left_alone` now also asserts that Anti-magic Shell goes on its
fighting caster and Invisibility on nobody.

The rows are 1.29.2's shapes (`targs`, `BuffID`, `Area`, range, cooldown, durations) with costs that are not the
stock ones. The support fixture's Water Elemental summons a Footman: the fixture data has no `hwat`. Killing the summon beside
the test's heroes was seen to reset the Archmage to 1 life and 0 mana a few frames later (a hero refresh from data
the fixture does not have, not followed further), so the test takes the Elemental away with `G_FreeEdict` instead. Not covered by a test: the cast animation over the cooldown move, which needs a model with a `spell`
sequence.

See also: [autocast](autocast.md), [neutral creep guard](neutral-creep-guard.md), [player AI](player-ai.md).
