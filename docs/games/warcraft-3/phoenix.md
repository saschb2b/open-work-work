# Phoenix, Phoenix Fire, and Egg Rebirth

## Scope and external evidence

Stock Warcraft III Phoenix: <https://classic.battle.net/war3/human/units/phoenix.shtml>.
The Blood Mage's Phoenix spell is `AHpx`; stock Phoenix and Egg unit rawcodes
are `hphx` and `hpxe`. A Phoenix loses 25 HP/sec, can be healed, and is **not**
classified as a summoned unit. With no life left it
[turns into a 200-HP, zero-armour egg](#a-phoenix-turns-into-its-egg), which hatches in ten seconds unless it is
killed. The normal Phoenix/Egg stats, armour type, flight, passive skill lists, and spell immunity
come from the map's unit tables and the shared simulation.

Phoenix Fire `Apxf` automatically sends a projectile to a hostile unit in its
Area. The ability data's `Area`, `Cool`, `DataA`, `DataB`, `Dur`, `BuffID`, `targs`
and `MissileArt` are authoritative for altered maps; no retail damage numbers are in C.

### Whom it shoots, and the burn

Measured 2026-12-19 in 1.29.2 with `tools/parity/probes/phoenix-fire.j`
([#3113](https://github.com/saschb2b/open-work-work/issues/3113)), four waves of five scenes, run with `--import
war3map.w3a=FILE` where FILE holds the five forms its header lists:

- A Phoenix leaves a unit that burns alone, whoever lit it, and shoots it again once the burn is over. A lone Footman
  took 20 and ten ticks of 2 each 10.5 s; here it took 20 every 0.5 s. A missile already in the air still lands.
- The clock beats once per `Cool`, with a target or without, from one `Cool` after the ability came. The first shot of a
  cannon with 1 s left 1 s after the carrier appeared, and a burn that ended between two beats was followed by the next.
- The burn's first tick falls with the hit, then one each second, so `Dur` 10 gives ten.
- A unit has one burn, also from carriers with different aliases and with another buff in `BuffID`. A hit whose burn
  would last as long as what is left, or longer, takes it over: the ticks are its damage and its source, at the old
  beat. After a shorter one the old burn goes on as it was.
- A Paladin burned for `Dur` (10 s), not for `HeroDur` (7 s).
- Naval maps give their cannons `Dur` 0.01: that burn is over before the next beat, so each cannon keeps its rhythm. One
  that shares a target with a real fire waits for the fire's burn like any other.
- Dispelling the burn frees the unit for the next beat. A paused unit keeps its burn without ticks (#3114).

Each Phoenix Fire of a unit beats by its own `Cool` (`edict_t.phoenix_fire_next_ms`, one clock for each of its forms,
#3191), so a ship with three cannons fires all three. One clock for all let only the first of them fire. A form listed
twice in `abilList` shoots twice here, which was not measured.

The slot is found by its ability's class, `phoenix_fire_burning`. Tests: `games/warcraft-3/game/tests/t_phoenix_fire.c`.

### A Phoenix turns into its egg

A Phoenix does not die in 1.29.2 ([#3077](https://github.com/saschb2b/open-work-work/issues/3077)): one unit turns into
its egg and back, by the ability `Aphx` (`skills/s_phoenix_egg.c`). Ours killed it, with
[a unit's death events](widget-death-events.md#a-units-death) and experience for the killer, and made a second unit the
egg, so a script lost its handle and a killer earned twice. Measured with `tools/parity/probes/phoenix-egg.j`,
`phoenix-egg-times.j` and, for rows with other numbers, `phoenix-egg-data.j` (its `.py` makes the two imports):

| Step | Begins | What a script reads |
|---|---|---|
| It burns up | with its last life: a blow, `KillUnit`, `SetWidgetLife`, its own fire, the end of a timed life, `KillUnit` of an exploding one | the order `phoenixmorph` (852482), `SPELL_CHANNEL`, `CAST` and `EFFECT` with the ability, all inside the call. Its own type, life 0, not dead, not hidden, a fly height of 0 |
| It is the egg | a flyer `DataC` + `Dur` later (0.5 + 0.5 s), a type that walks `Dur` later | `SPELL_FINISH` and `ENDCAST`, from the egg. The ability's `UnitID` with all its life and no order. Food 0 |
| It hatches | `HeroDur` after that (10 s) | the order, `CHANNEL`, `CAST` and `EFFECT` again, still from the egg. A flyer is its own type at once, with all its life and its full height, and keeps the order for `Dur` |
| It is back | `Dur` after the hatching | `SPELL_FINISH` and `ENDCAST`, no order. A type that walks changes only now, with an `ENDCAST` alone |

- It comes back as what it was, so a Footman given `Aphx` is a Footman again. An egg that a script made hatches
  `HeroDur` after it came, into `DataA`.
- Handle, user data and groups stay. There are no death events, no experience and no bounty, and whoever attacked it
  loses the order.
- The turn takes its buffs but the timed life, which goes on and kills the egg at its end.
- Above closed ground it is on a free spot at once: the nearest one that would hold the egg, as `CreateUnit` looks for
  one.
- A paused Phoenix dies like any unit. A stunned one has no life left and turns when the stun is over. A paused egg's
  clock stands still.
- The egg dies for good, with its events, 150 experience for a level 6 unit and its bounty.
- `DataD`, `Cast` and the row's flags changed nothing.

Both types have the model `Phoenix.mdx`. The bird burns up in the air in its `Morph` (2.5 s) and the egg drops out of the
fire, so the clip runs on over the change of type. The egg lies in `Stand Alternate` and breaks open in
`Morph Alternate` (0.83 s), under which the bird rises. The data's `PhoenixEgg.mdx`, which the egg showed here, is not
used. Film: `input-phoenix-egg.j`.

Not measured: an illusion of a Phoenix, one inside a transport and one that a Kodo Beast has swallowed. They die here.

## Current ownership

- `skills/s_requested_abilities.c`: `AHpx` routes to `S_SummonPhoenix`.
- `skills/s_phoenix.c`: uses the spell's authored `UnitID`, spawns an ordinary
  player-owned unit with no `summon_ability`/timed life/BTLF, and replaces
  only the casting Blood Mage's previous Phoenix or incubating Egg. The unit
  retains `owner` and `phoenix_owner_spawn_time` (caster incarnation) across
  Egg rebirth, so a different Blood Mage's Phoenix is never replaced, even
  when both belong to the same player. Slot reuse of a removed caster does not
  confer ownership. These identity fields are independent of magical summon
  classification and do not grant dispel/damage penalties.
- `g_phys.c`: negative `healthRegen` drains even a fully healthy unit and
  dispatches its death callback when the drain is lethal. This is a general
  correction for other negative-regeneration unit data, not a Phoenix tick.
- `skills/s_phoenix_egg.c`: the [turn into the egg](#a-phoenix-turns-into-its-egg) and back. `unit_die` asks
  `S_PhoenixTurns` first, which keeps the unit alive and gives it a `phoenix_t` with the step it is in. The hit clock
  (`skills/s_hit_clock.c`) runs each step at its moment inside a frame, and `G_TransformUnitType` changes the type.
  While it burns up `M_IsDead` is true, as its life is 0, so nothing hits, heals or aims at it. What tells a player or a
  script that a unit is dead asks `G_UnitDied` instead: the selection, the minimap, its sight and `IsUnitType`.
- `skills/s_phoenix.c`: `Apxf` uses the common homing spell missile, owns its
  clock per instance, reads target flags and visibility policy, and applies
  the target's one timed burn via the shared status scheduler. Taking it over
  does not restart the next one-second tick. Expiry and target death remove the
  burn; if the Phoenix disappears before its burn expires, ticks continue with
  an unattributed source rather than claiming a recycled edict.
- Items carry Phoenix Fire too: naval maps (BattleShips) build every ship weapon
  as an item whose `abilList` names custom `Apxf` aliases, sometimes one alias two
  to four times. Each entry is its own instance with its own clock,
  `item_t.phoenix_fire_next_ms[i]` by the entry's place in the list (save
  version 165). The unit's own `Apxf` uses `edict_t.phoenix_fire_next_ms`; a
  second innate alias on the same unit shares it (TODO in `CAbilityPhoenixFire`).
- `g_save.c`: saves the fire cooldown, the step of the turn (the pool of `phoenix_t`, save version 339) and the caster
  incarnation. In-flight spell missiles use the existing `F_MMOVE` offset contract.

In the stock `UnitAbilities.slk`, Phoenix Egg has `ACmi` and `ACrk`: the creep
aliases for `Amim` spell immunity and `Arsk` Resistant Skin. `S_UnitSpellImmune`
recognizes `ACmi`, and `S_UnitIsResistant` recognizes `ACrk` through its
`CAbilityResistantSkin` registration. The patch intentionally does not hardcode
200 HP, armour, or these passive abilities in C.

## Test coverage and remaining validation

`games/warcraft-3/game/tests/t_phoenix_egg.c` drives the turn, the egg and the hatching with their events, moments,
clips, pauses, stuns, closed ground and a save. `wc3_custom_unit_skills.custom_phoenix_morph_rebirth_and_recast` has a
map's own pair of types, the caster's identity through both changes, and a recast on the bird, on its egg and on one on
the way between them. Other tests check handler registration and negative full-health regen
with lethal transition. Phoenix Fire tests drive target
acquisition, missile impact, configured art, custom initial and periodic damage,
and a non-stock cooldown through the ability and status schedulers. A direct
production-summon regression with a non-stock `UnitID` covers two same-player
casters, replacement of only the caster's previous unit, slot-incarnation
mismatch and transferred ownership. The following
end-to-end behaviours still need coverage:

1. Cast Phoenix from Blood Mage; verify authored UnitID, flying motion, HP
   drain at full health, normal healing, and no generic summoned classification.
2. Test healing/negative effects on the egg and the loaded `Amim`/`Arsk`
   passives.
3. Verify the tested per-caster replacement contract in real stock gameplay:
   the second Blood Mage's Phoenix remains alive, recasting during egg
   incubation retires only the correct egg, and the replacement is controllable.
4. Place multiple eligible targets plus friendly, immune, out-of-range and
   Hero targets near the Phoenix. Check selection ordering and a destroyed
   source. Repeat using ROC-style
   Data11/Data12 columns.
5. Save and load with a Fire missile/burn active. Ensure no repeated instant
   damage, and timers resume.

**Data cross-check (1.29):** `AHpx` UnitID1 is `hphx`; `Aphx` UnitID1 is
`hpxe`; Phoenix Balance has 1,250 HP and `regenHP=-25` with `regenType=always`;
Egg Balance has 200 HP, zero armor, and `regenType=none`. `Apxf` has
`targs=ground,air,enemy`, Area 600, Cool 0.5, Dur 10, HeroDur 7, DataA 20,
DataB 2. `HumanAbilityFunc.txt` supplies `Apxf`'s Phoenix mini-missile at speed
900 and `Bpxf`'s Breath of Fire damage target art. These references are in the
War3.mpq and duplicated in the 1.29 War3x.mpq. The Phoenix unit's ability list
contains `Aphx,ACmi,ACrk,Apxf`; the Egg contains `Aphx,ACrk,ACmi`. This
feature is TFT-only: the inspected RoC 1.0 War3.mpq has no `AHpx`, `Aphx`, or
`Apxf` rows. Retail 1.29.2 measurements (#2824) confirmed that custom `w3u`/`w3a`
Phoenix/Egg pairs (`AHpx` `UnitID1` + `Aphx` `DataA1`/`UnitID1`) follow the same
turn, ten-second hatch, and recast-replacement lifecycle, and that
any non-egg unit carrying `Aphx` turns into its `UnitID1`. The engine
resolves `Aphx` and custom `w3a` aliases from `AbilityData` `DataA1`/`UnitID1`
instead of checking literal `hphx`/`hpxe`.
The referenced models are present in War3x.mpq as `Phoenix_Missile_mini.mdx` and
`BreathOfFireDamage.mdx` (the data's `.mdl` names resolve
through the MDX model path).

Other potential retail parity work includes
precise Fire missile re-targeting, stacked fire visuals, and the
ownership/event semantics of Phoenix creation and recasting.
