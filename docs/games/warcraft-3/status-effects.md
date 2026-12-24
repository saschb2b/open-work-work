# Warcraft III status effects

## Removal lifecycle

`unit_removestatus(unit, slot, reason)` dispatches `A_STATUS_REMOVE` while the
old slot is live, then clears it. Removal reasons distinguish expiry, dispel,
steal, replacement, death, source loss, transform, and script cancellation.
`unit_expirestatus()` remains a compatibility wrapper. Replace retires its
previous owner; Refresh and Stack retain their existing status instance.

On death, `unit_statusdeath` dispatches all live marks' `A_STATUS_DEATH` callbacks
before removing remaining buff slots with `STATUS_REMOVE_DEATH`. Previously only
the art was destroyed, so `GetUnitAbilityLevel` could still see Bloodlust after
`KillUnit` (#1717, `unit-mana-regen.j`). This also retires a Water Elemental's
`BHwe` on death regardless of how its timed life ended. Learned ranks live separately.

Storm Bolt, Fire Bolt and the creeps' bolts deal their damage with the stun already present, after the
[hit for nothing](#the-hit-for-nothing-before-a-spell) that opens every spell at a unit. War Stomp deals damage
before stunning and skips the initial zero. What takes the unit out of the fight keeps the caster and its spawn
time on the status and sends a closing zero at natural expiry alone, after slot cleanup so the callback reads no buff
and can reapply it: the bolts, War Stomp, Cluster Rockets, Inferno, Banish, Hex, Sleep, Entangling Roots, Purge and, with
two, Cyclone (`tools/parity/probes/buff-expiry.j`, twenty-five buffs at once on an empty map). The other buffs end
silently, and so does a stun after which the unit goes on with an order: that one raises
[the order's event](held-orders.md#what-a-stun-leaves-of-an-order) instead (`stun-events.j`, #3368). The ability lists
live in `skills/s_disable_events.c`. Run `wc3_disable_events.*` (#1788) and `wc3_spell_touch.*` (#3103).

Frost Wyrm Frost Breath (`Afrb`) sends its zero **after** each primary hit. In
`tools/parity/probes/frost-breath-events.j` the first hit reads `Bfro` level 0 and
its zero reads 1. Both callbacks read 1 on each of the next two hits. The Wyrm
is the source of all six. Keep the ability and rank on the attack stack through
damage resolution, then apply or refresh the slow before notifying the map.
An existing `Bfro` alone does not qualify a later hit. Run `wc3_frost_breath_events.*`.

Slow's opening zero interrupts a shot that has yet to reach its damage point: `wc3_slow_event.*` checks the
source, zero amount, absent buff inside the callback and unchanged life after that shot.

The #1786 hero-effect probes read buffs every 0.2 seconds. With 0.03-second
polls and a lookup inside the damage trigger, Blizzard's second token (`BHbz`)
is already present at impact and lasts one wave interval. Computer casters must
still count those targets for the next wave. Flame Strike's `BHfs` follows
each phase's pulse interval, including the gap before the embers. Shockwave
refreshes `BOsh` while the wave overlaps a hit unit without dealing damage twice.
Timers can run before status cleanup, so these markers check their deadlines.

Big Bad Voodoo puts the second token (`BOvc`) on the caster. An ally's `BOvd`
outlasts a completed channel by 0.8 seconds. Leaving the area or interrupting
the channel clears protection immediately. Bladestorm keeps its immunity
internally while `GetUnitAbilityLevel` reads zero for `BOww`. Run
`wc3_hero_rows.*` and the Human and Orc rounds of `tools/parity/probes/hero-effects-run.py`.

## The hit for nothing before a spell

Measured 2026-12-19 in 1.29.2 with `tools/parity/probes/buff-events.j` (105 casts by an enemy, an ally, a player who
is only passive and the target's own player) and `tools/parity/probes/buff-splash.j`
([#3103](https://github.com/saschb2b/open-work-work/issues/3103),
[#3120](https://github.com/saschb2b/open-work-work/issues/3120)). A spell aimed at a unit whose owner shares no spells
with the caster's begins with a hit of 0 damage by the caster, as `UnitDamageTarget` with 0 gives:

- the owner gets the attack alert and the red ping,
- `EVENT_UNIT_DAMAGED` reads 0 before the buff is on and before the spell's own damage, a Heal's before the life,
- the unit, if the spell leaves it free, and its friends go for the caster.

It comes as the spell takes effect, or as its missile lands. Only five spells raised the event here, and none of the
others alerted anybody or was answered.

| | 1.29.2 |
|---|---|
| Slow, Sleep, Hex, Curse, Cripple, Faerie Fire, Aerial Shackles, Entangling Roots, Cyclone, Banish, Soul Burn, Doom, Unholy Frenzy, Lightning Shield, Charm, Possession, Devour, Spell Steal, Mana Burn, Siphon Mana, Life Drain, Finger of Death, Transmute, Storm Bolt, Fire Bolt, Frost Nova, Forked Lightning, Death Coil, Holy Light at an undead unit, Phoenix Fire | one zero first |
| Channel (`ANcl`) at a unit, the base of most maps' dummy spells | one zero |
| Acid Bomb and Drunken Haze on each unit they reach, Shadow Strike, Ensnare | one zero first, another once the buff lies |
| Purge and Anti-magic Shell at a foe | two zeros first |
| Parasite, Web | two zeros first, a third once the buff lies |
| Chain Lightning; Shockwave and Carrion Swarm ordered at a unit | none, their damage alone |
| Howl of Terror, Silence, Taunt, Roar, Earthquake, Dispel Magic, Devour Magic, Thunder Clap: no unit is aimed at | none |
| Any of them by an ally or the unit's own player | none, no alert |
| By a player who is only passive, a Heal or an Inner Fire as much as a Purge | the zero, no alert |

`S_SpellTouch` gives the hit, and `S_SpellCastTouch` calls it for each unit-target cast but those whose handler does so
where the missile lands. A trigger on it can remove either unit or order the caster elsewhere; the spell then ends
without its effect, and a channel with its order. Tests: `games/warcraft-3/game/tests/t_spell_touch.c`.

A net, Entangling Roots and Purge raise it by `S_SpellHoldTouch`, without the answer. That comes from `S_SpellHoldAnswer`
once the hold lies, as [a held unit answers](bound-units.md#whom-it-fights).

Howl of Terror and Earthquake raise nothing and are answered all the same: a victim and its friend outside the area go
for the caster as the buff comes (`buff-events.j`, [#3178](https://github.com/saschb2b/open-work-work/issues/3178)).
A silenced unit stands.

## Source identity and application

`unit_applystatus(unit, &app)` accepts a `status_application_t` and returns the
live slot or `NULL` for invalid input or capacity exhaustion. The legacy
insertion functions return `false` for invalid input or a full bounded
container, so callers can propagate allocation failure. The generic spell
wrapper returns the exact slot produced by insertion rather than re-looking up
a rawcode after failure. Producers that spend mana, start cooldowns, or make
irreversible changes still need a preflight in validation and must handle a
failed final application. `source_ability` identifies the owning procedure
separately from `data`, which remains a legacy rawcode or ability payload.
Callbacks prefer `source_ability`, falling back to legacy `data` while older
ability families are migrated. Replacement sets the new identity and payload;
Refresh and Stack keep the existing owner and payload while changing lifetime
or count. Source pointers retain their spawn generation for safe validation.

Adding the serialized source identity changes the save layout; save format 79
rejects earlier versions.

## Composable categorical contributors

`status_application_t.state_mask` installs categorical contributors on an
individual status slot. `unit_hasstatusstate(unit, state)` accepts one state
bit and returns true if any live slot supplies it; expired slots are ignored
before cleanup. Removing or replacing a slot retires only its contribution.
Refresh and Stack retain the existing owner and state mask.

The state vocabulary includes STUNNED, ROOTED, SILENCED, SLEEPING,
MAGIC_IMMUNE, INVULNERABLE, and ETHEREAL. These are separate from ability
rawcodes and do not imply innate unit classifications or script-controlled
flags. Existing rawcode-derived stun remains supported alongside explicit STUNNED
contributors. Gameplay queries live status records directly; there is no
`ent->stunned` cache. Scripts do not see the state: `IsUnitType(UNIT_TYPE_STUNNED)` reads
only what `UnitAddType` set, and a stun is the `BPSE` buff (see
[the JASS contracts](custom-map-script-contracts.md#jass), #1785). Expired records stop contributing before
the cleanup tick, and overlapping contributors remain independent. Explicit pause
is `UNIT_FLAG_PAUSED`, separate from all status contributions. See
[unit switches](state-review.md#unit-switches-and-derived-stun).

Adding serialized `state_mask` advances save format 79 to 80; prior formats
remain rejected.

## Ethereal and status invulnerability

`BHbn` contributes ETHEREAL. Ethereal attackers cannot make ordinary attacks;
physical attacks cannot damage Ethereal targets, while Magic attacks and spell
damage receive the Warcraft 66% bonus. Banish slows movement by 50%. Queries
ignore expired statuses, restoring normal eligibility as the slot expires.
An ethereal unit is drawn additive at half alpha ([ghost draw](ghost-draw.md)).

`BHds` contributes INVULNERABLE, and the damage gate checks status contributors
alongside the historical entity boolean. Divine Shield retains its existing
thinker and boolean restoration for save and script compatibility; both end with
the buff ([a spell that is still on](command-card-layout.md#a-spell-that-is-still-on)). Integer
damage rounding and cross-family parity should be checked against retail data.

## Status-owned numeric modifiers

Each live status slot may own up to four typed numeric contributions. The
resolver adds independent values and selects the strongest value once for each
nonzero family and modifier type. Strongest policies require a family ID;
family zero is reserved for independent additions. Ability code still decides
which gameplay values and stacking families apply.

Removal and expiry stop contributions with their owner. Refresh retains its
existing descriptors; Replace clears the old slot before initializing the new
one. Phase 6 introduces the resolver without wiring it into existing combat or
movement arithmetic, avoiding double application during the migration.

The serialized modifier descriptors advance save format 80 to 81.

## Held item and ability modifiers (save v171)

A bonus that belongs to something the unit holds, not to a buff, is a passive modifier: an entry in
`unitState_t.passive` (`unitPassiveModifier_t`: the alias rawcode that added it plus a `wc3_status_modifier_t`).
`unit_status_modifier_total` folds those entries into the same channel totals as the status slots, with the same
policies, so a strongest-only family competes across items and buffs alike.

| Ability (code) | Stock rows | Channel | Policy | Consumer |
| --- | --- | --- | --- | --- |
| Item Attack Speed Bonus (`AIas`) | `AIsx` Gloves of Haste 0.15, `AIs2` 0.2 | `ATTACK_SPEED_PERCENT` | add: copies add up | `attack_speed_divisor` in `s_attack.c` |
| Item Move Speed Bonus (`AIms`) | `AIms` Boots of Speed 60 | `MOVE_SPEED_FLAT` | strongest per code | `unit_effective_speed` in `s_move.c`, added to the base before percentages |
| Item Life Steal (`AIva`) | `AIva` Mask of Death 0.5, `SCva` | `LIFE_STEAL_PERCENT` | strongest whose `targs` allow the target | `S_ItemLifeSteal` after a landed hit, melee or ranged, times the damage really dealt |
| Item Sight Range Bonus (`AIsi`, save v172) | `AIsi` 500 (no stock item; BattleShips' spyglass `A01W` 1000) | `SIGHT_RANGE_FLAT` | add: copies add up, as `AIas` (two copies not checked against retail) | `G_FowEntitySightRadius` in `g_fow.c`, added to day and night sight |
| Item Mana Regeneration (`AIrm`) | `AIrm` Sobi Mask 0.5, `AIrn` 0.25 | `MANA_REGEN_PERCENT` | add: copies add up | the mana step in `G_RunEntity` (`g_phys.c`): normal regeneration times (1 + total) |

- `BZ_ITEM_PASSIVE_PROC` in `skills/s_item_stats.c` makes each procedure: DataA of the actual alias is the value,
  `G_AbilityCode(alias)` the family, so a map's custom Boots (`A0xx`, code `AIms`) compete with stock Boots.
- `A_ITEM_ADD`/`A_ENABLE` add an entry (`unit_addpassivemodifier`); `A_ITEM_REMOVE`/`A_DISABLE` take back one equal
  entry (`unit_removepassivemodifier`). Drop, sell, give and `UnitRemoveAbility` therefore remove the bonus. Death does
  not: a revived Hero keeps its items and their bonuses.
- `MAX_UNIT_PASSIVE_MODIFIERS` is 24. A unit past it logs `unit_addpassivemodifier: ... gives nothing`.
- A new held bonus adds a channel above `WC3_STATUS_MOD_COUNT`, which bounds the checks
  in `modifier_valid` and `unit_status_modifier_total` (`m_unit.c`), and adds one `BZ_ITEM_PASSIVE_PROC`
  line, a registry row and a consumer that reads the channel total. A new channel value changes no saved layout.
- `AIrm` DataA is "Mana Regeneration Bonus (as fraction of normal)" (`WESTRING_AEVAL_IMRP`). Normal regeneration is
  the unit's applicable `umpr` plus its Intelligence term, 0.05 per point. A Hero needs an
  [authored mana pool](regeneration-auras.md#authored-hero-mana-pools) for `umpr` to contribute. Natural regeneration
  can also be blocked, such as for a Moon Well by day. Flat bonuses (`mana_regen_bonus` from upgrades), Brilliance
  Aura and the Mana Regeneration Aura are added after the scaling. Copies add up, like Gloves of Haste. The
  authored data names no other rule, and retail's stacking of two Sobi Masks has not been measured. Re-check
  against 1.29.2 when a retail capture is possible.
- Ring of Regeneration (`Arel`, `Arll`) is not a passive modifier: its flat hit points per second go through the
  `health_regen_bonus` ledger (`CAbilityLifeRegenBonus`, `BZ_ITEM_BONUS_PROC`). The Healing Salve family (`AIrl` and
  every alias of code `AIrg`) is a timed buff (`CAbilityItemRegeneration`), not a held bonus.
- Not modelled: retail's rule that only one orb effect applies does not cover Mask of Death against other orbs.
- Item Illusions (`AIil`, Wand of Illusion) is not a held bonus: it makes an illusion whose buff carries its damage
  factors ([illusions](illusions.md)).

Tests: `retail_item_effect.gloves_of_haste_*`, `boots_of_speed_*`, `mask_of_death_*`, `held_speed_bonuses_*` and
`sobi_mask_*` in
`games/warcraft-3/game/tests/t_retail_item_effect_regression.c` (stock rows from `ability_audit -raw` plus non-stock `A0xx` aliases), and
`wc3_save.held_item_passive_modifiers_round_trip`.

## Owned authored modifier migration

Cripple, Bloodlust, Slow Poison, Inner Fire, and Faerie Fire populate the
status-owned descriptors. Movement, attack speed, attack damage, and armor
consumers use the shared resolver for those contributions and remove their
previous ability-specific adds to prevent double application. Contributions
are combined before the shared speed multiplier; other ability bonuses retain
their existing consumers. Retail stacking and rounding still need parity
verification.

## Shared periodic deadline consumption

Poison Attack, Disease Cloud, and Entangling Roots consume one-second pulses
through `unit_status_take_due_tick()`. It advances the deadline before ability
damage, preventing recursive status updates from repeating the same pulse.
It rejects unscheduled and expired deadlines, while retaining catch-up timing
after skipped simulation frames. Ability code continues to own source checks,
damage values, and removal semantics. Existing `next_tick` serialization is
unchanged; tests cover due, catch-up, recursion, expiry, and invalid deadlines.

Rejuvenation (`Arej`, `ACrj`, `ACr2`, buff `Brej`) heals the same way: DataA / Dur once a second, the first step
a second after the effect. 1.29.2 (`unit-buff-timers.j`, row `rejuv`, Footman at 100/420, 400 over 12 s) reads 134,
201, 269, 336 and 403 at 2 to 10 s. Until #1662 it was continuous regeneration from the effect, a step ahead of
retail. The sweep expires a status before the pulse due at its expiry, so the twelfth step is given by the
`A_STATUS_REMOVE` of an expiry when `next_tick <= timestamp`. A recast restarts the count. Tests:
`wc3_rejuvenation_ticks.*`.

Damage over time ticks the other way round: **the first tick falls as it takes hold**, then one a second, and none at
the expiry (#1816). 1.29.2 (hero-effects probes): Entangling Roots level 1 (15/s, 9 s) ticked at 0.71, 1.71 ... nine
times for 135; Doom dealt its first 40 at 0.77 s as it landed; Soul Burn level 1 (7.81/s, 16 s) dealt 16 ticks for
125, each keeping its fraction. Entangling Roots (`s_entangling_roots.c`) and Doom (`doom_execute`) set `next_tick` to
the cast time; Soul Burn's own schedule in `status->data` starts at the cast (`status_execute`, `S_SoulBurnTick`),
and its tick deals `DataA x DataB` unrounded. Each used to wait an interval for the first tick (Soul Burn also
rounded every tick to a whole number). Tests: `wc3_dot_first_tick.*`.

**Unholy Frenzy** (`frenzy-ticks.j`, #3115) is such a burn too: DataB as spell damage by its caster at the cast and each
second after, 45 hits of 4.0 in 45 s, 2.8 on a Hero. It raises the damage event, names the caster as the killer, raises 0
on an invulnerable unit, and goes on with no source once the caster is removed. Another caster's takes over the time and
the source and keeps the beat. The engine took the life away a little each frame, without an event or a killer.

## A paused or hidden unit

What `PauseUnit` and `ShowUnit(false)` keep from a unit (#3114). Measured in 1.29.2 with `held-buffs.j`, `held-ticks.j`,
`held-beats.j`, `held-area.j`, `held-phase.j` and `held-lift.j`; before, both took every hit here.

| On the unit | Paused | Stunned | Invulnerable | Hidden |
| --- | --- | --- | --- | --- |
| Time of every buff and of a timed life | stands still | runs | runs | runs |
| Slow Poison, Envenomed Spears, Shadow Strike, Entangling Roots, Acid Bomb, Parasite, Disease Cloud, Doom, Unholy Frenzy, Phoenix Fire, Liquid Fire, Burning Oil, Breath of Fire's and Rain of Fire's burn | wait | hurt | raise 0 | hurt |
| Soul Burn, Rejuvenation, healing items | go on | go on | go on | go on |
| Immolation (all three), Bladestorm, Lightning Shield, Rain of Fire, Blizzard, Flame Strike, Volcano, Earthquake | hit once, then no more | hit | spare it | spare it |
| Death and Decay, Starfall, Monsoon, spells that strike once | hit | hit | spare it | spare it |
| Life Drain, Siphon Mana | go on | go on | end | end |
| Tranquility, Healing Ward, Fountain of Health | heal | heal | heal | do not |

- **The beats** (`S_HoldPausedBuffs`, `S_HoldPausedBurn`, `s_paused_buffs.c`). After the unpause a whole interval passes
  before the next hit, whatever was left of the old one. A buff laid during the pause hurts as soon as it is over.
- **The area pulses.** A hit leaves a buff on the unit until the next pulse, and a unit that carries it is not hit. A pause
  keeps the buff, so one hit is all. Blizzard, Flame Strike, Rain of Fire, Volcano and Earthquake name that buff in their
  rows. Immolation, Lightning Shield and Bladestorm use the carrier's own code, which here means that the unit burns or
  spins itself. Their victims carry it with a small first letter instead (`bEim`, `S_PulseDamage`), and
  `GetUnitAbilityLevel` answers 1 for the real code.
- **One source of a kind.** The mark keeps a second source of its kind away from a free unit too, until the first
  source's next pulse (#3202, `s_pulse_marks.c`, `pulse-stack.j`, `pulse-ranks.j`). Every Immolation (the toggle, the
  permanent one, a Cloak of Flames) is one kind, Lightning Shield and Bladestorm one each (`pulseKind_t`,
  `S_PulseDamage`). Two Blizzards, Flame Strikes, Rains of Fire, Earthquakes, Starfalls or Volcanoes hit as one as well
  (`S_WaveLands`). A second source of the same or a lower rank deals nothing while the first goes on. One of a higher
  rank takes the unit over: the pulse that finds the mark hurts nobody, and all further ones are its. So a rank 3
  Blizzard 0.7 s after a rank 1 hit first at 2.31 s, not at 1.31 s. Ours let every source hit.
- **The check grid.** A Fountain and a Healing Ward heal a paused unit twice as fast within 2 s of the pause (#3236): the
  time of the instances it holds stands still too, while new ones come ([check grid](regeneration-auras.md#check-grid)).
- **The carrier.** A paused unit's Lightning Shield strikes nobody and lasts longer by the pause.
- **Impale.** A paused unit hangs in the air. Its damage falls when the rest of the air time is over.
- **Hidden units** are left out where an area is searched: `S_SpellInArea`, `S_SpellAllowsAreaTarget`,
  `S_SpellHurtsSide`, or `S_SpellAreaReaches` for a search that uses none of them. A spell aimed at the unit itself
  (`S_SpellAllowsTarget`) still reaches it.

The pause of a stun, a transport, a mine or training is another flag and holds nothing. Tests: `wc3_paused_buffs.*`,
`wc3_impale_landing.a_paused_unit_lands_after_the_pause`.

## The buffs a script takes

`UnitCountBuffsEx`, `UnitHasBuffsEx` and `UnitRemoveBuffsEx` ask seven questions of each buff (`buffFilter_t`,
`units/buff_filter.c`). 1.29.2 answered them for a timed life, Inner Fire, Slow and the four fires of Immolation
(`life-filters.j`, `fire-filters.j`, #3216):

- **Side.** Positive and Negative each ask for theirs. A count that asks for neither takes both, a removal nothing.
- **Kind.** The buff must be of every kind asked for, so Magic and Physical together find nothing. Neither asks nothing.
- **Timed life.** `BTLF` is a positive buff of neither kind, and it answers only when this is set.
- **Aura.** The virtual aura buffs count and leave when it is set with no kind and without Auto Dispel.
- **Auto Dispel** leaves out timed lives, auras and the fires.

A unit's own fire (`Bpig`, `BNpi`, `BEim`, `BIcf`) is positive and of neither kind.
[It comes back](ability-and-item-effects.md#the-fires-of-immolation) at certain events. `UnitRemoveBuffs(u, pos, neg)` asks
for no kind, with Timed life and Aura set. Taking a timed life away, by a filter or by `UnitRemoveAbility(u, 'BTLF')`,
kills the unit inside the call (`life-removal.j`, `life-removal-end.j`). Ours counted nothing but timed lives with that
option and took nothing without a kind. Tests: `wc3_fire_relight.*`, `wc3_expiry_lifetime.*`.

**Heal and Healing Spray** leave a positive buff of neither kind, out of Auto Dispel's reach (`s_heal_buff.c`, #3180,
`heal-once.j`, `heal-buffs.j`, `spray-buff.j`). Their rows give it no time. Heal's `Bhea` stays 2.0 s after a heal, the
creeps' Heal (`Anhe`) leaves none. The spray's `BNhs` stays from the first wave to the last, 0.8 s to 2.8 s after the
order for three waves. A unit that leaves the area loses it 0.4 s after the next wave. Tests: `wc3_heal_buff.*`.

## Dispel and transfer policy

`buff_flags` explicitly classifies positive/negative, magical/physical,
undispellable, and transferable status semantics. Zero flags preserve the
existing timed-status dispel rules, including Timed Life and authored Cyclone
exceptions. Purge and Dispel Magic share `unit_status_can_dispel()`.

A status's side is `unit_status_side()` (`g_buff_side.c`): the positive or
negative bit its producer set, else the buff's own side, `G_BuffSide(code)`,
read from the target lists of the AbilityData rows that apply the buff, with a
short table for caster buffs. Abolish Magic and its autocast and AI sense read
it; the rule, the table and what has no side are in
[Buff sides](dispel-magic.md#buff-sides). The side is computed when it is
read, so nothing is saved and producers need not set it. Spell Steal still
needs an explicit side plus `WC3_STATUS_BUFF_TRANSFERABLE`.

Spell Steal transfers only statuses explicitly marked positive or negative
and transferable, with direction checked against the source unit's relation
to the caster. Supported families are Inner Fire, Bloodlust, and Faerie Fire;
nearby allies receive positive effects and nearby enemies receive negative
effects. The receiver slot is allocated before removing the original, so
capacity failure leaves the source untouched. The transfer preserves level,
remaining duration, source ability, payload, state and numeric modifiers,
while attributing the new application to the stealing caster. Slow, Frost
Armor, Unholy Frenzy, Rejuvenation, and Anti-Magic Shell remain unsupported:
their periodic callbacks, healing/drain schedule, vision or absorption state,
and TargetArt ownership are not all reconstructible from a status snapshot.

A unit that already has the buff is a receiver too, after every unit with a free slot; its copy is replaced by the
stolen one, remaining time included (#1698). 1.29.2's Spell Breaker, alone beside an enemy Footman a Shaman kept
Bloodlusted, stole at 3.3, 6.6, 9.9 s and every 3.3 s after (`Cool1` 3), and the Footman had no Bloodlust at 30 s
(probe `unit-autocast-idle.j`, rows `spellsteal`); the engine stole once, because the Spell Breaker carried the first
Bloodlust and only a free slot was accepted. Whether 1.29.2 keeps the longer of the two remaining times is not
measured. Test: `t_spell_steal_repeat.c`.

The serialized classification advances save format 81 to 82.

Modifier queries now combine strongest families in bounded stack storage while
visiting statuses once. Categorical-state lookup remains a bounded linear scan
of the fixed status array.

## Persistent status TargetArt

`WC3_STATUS_BUFF_TARGET_ART` opts a status into lifecycle-owned TargetArt.
`unit_status_enabletargetart()` marks an applied slot and creates the effect;
status application reuses the existing buff-target deduplication helper, and
removal destroys it after the inverse callback, regardless of removal reason.
The flag reuses serialized `buff_flags`, so this addition does not change the
save layout.

Entangling Roots uses this shared owner instead of managing its TargetArt in
ability callbacks. Other effects remain independently owned until explicitly
migrated. Persistent effects are deduplicated by buff and target incarnation;
per-source multiplicity and looping sounds need separate lifecycle handling.

## Bounded status capacity preflight

`unit_status_checkapplication(unit, &app)` classifies without mutation:
`INVALID`, `REUSE`, `FREE_SLOT`, or `FULL`. Producers that cannot safely spend
mana or resources without applying a status should check before committing
effects, and still check `unit_applystatus()` because capacity can change.
Same-rawcode applications reuse their slot even when the array is full; a ninth
distinct rawcode returns `NULL` without evicting an existing status. The legacy
void wrappers remain available, while explicit callers can handle failure.

The bounded status array now carries a per-unit generation identity and an
explicit `DEFAULT` or `INDEPENDENT` policy. Independent applications reuse only
the same source incarnation; another source receives its own duration and tick
record. `unit_findstatus()` remains the deterministic first-by-rawcode lookup;
`unit_findstatussource()` addresses a specific source. Instance IDs and policy
are serialized in save format 83. No ability family is opted into independent
stacking yet: current reviewed poison/status handlers rely on rawcode-wide
refresh/removal semantics, so enabling one without changing its callbacks
would be unsafe. HUD and TargetArt remain rawcode-deduplicated presentations.

## Status integration safeguards

Generic application only refreshes authored numeric modifiers for the status
that was applied. Unknown/custom status modifiers remain intact. Default
applications do not reuse independently owned slots; independent sources
retain their instance and timer even when a legacy same-rawcode buff is added.
Spell Steal passes a terminated buff ID and refuses to replace a recipient's
existing same-code status. Its existing limited transfer-family allowlist remains.

## Integration hardening after patches 12–15

All `unit_removestatus()` callers now receive immediate derived-state and HUD
refresh after the removal callback. Abolish Magic applies the shared dispel
eligibility predicate, preserving protected timed statuses. Source-specific
lookup ignores expired records awaiting cleanup. Spell Steal considers other
nearby eligible recipients if an earlier candidate has no free status slot or
already carries the buff; transfer still remains opt-in for reviewed families.
Rejuvenation validates status capacity against the caster's ability level.
Delayed and multi-target status applications remain impact-time decisions;
resource/cooldown refund policies require per-ability evaluation rather than
a blanket rollback. Independent stacking remains opt-in only.

## Follow-up integration hardening

Avatar expiry called by status removal performs its stat inverse without recursively
removing the same status. Explicit Avatar disable still removes its buff.
Attack profile selection prioritizes an eligible Magic attack against Ethereal
targets, matching the target gate for dual-weapon units. Expired statuses no
longer receive A_STATUS_REFRESH callbacks. Cast preflight treats INVALID as a
failure as well as FULL. These changes have source-level validation only.

## Removal batching and callback guard

`unit_removestatus_deferred()` performs the same status callback and visual
cleanup as ordinary removal, without reconciling derived state after each slot.
The expiry loop and multi-buff dispels reconcile once after the group, while
replacement reconciles after the new record is installed. A per-call removal
stack rejects attempts to recursively remove a slot already being retired.
Status authored modifiers are installed only when the slot has no preexisting
descriptors, preventing refresh from erasing externally owned contributions.

This work does not enable independent stacking on normal ability families or
make delayed multi-target spell outcomes transactional. Those paths still need
ability-by-ability review.

## Status application follow-up

Targeted authored statuses now pass the actual applying ability code to
`unit_applystatus()` before installing stock modifier descriptors; this avoids
prematurely populating a stock-alias modifier before custom Data is known.
Generic `ROOTED` contributors block translation and new Move orders, while
Roots-specific disarm behavior stays separate. An exhausted Anti-Magic Shell
uses the normal status-removal lifecycle. Incinerate's death-triggered mark
consumption is intentionally separate to avoid duplicate explosions.

Remaining work includes ownership-aware replacement of modifiers already held
on retained stock statuses, ability-specific capacity checks for delayed and
area spells, and expanded safe Spell Steal reconstruction. No retail parity
verification was performed for these changes.


## Authored numeric modifier ownership (save v84)

Each modifier descriptor has a serialized `owner`: zero means an external/custom
provider and `WC3_STATUS_MOD_OWNER_AUTHORED` identifies a stock AbilityData
contribution. Applying a stock buff refreshes its authored contributions by
(type, owner), without overwriting or clearing external descriptors in the
same status. New authored descriptors append into available slots. When all
four modifier positions belong to other providers, authored installation
fails closed rather than evicting a custom modifier; the general capacity
limit still requires separate design if more than four contributors per buff
are needed. This is intentionally separate from spell-cast capacity preflight.

Save format 84 rejects prior saves because modifier descriptor layout changed.

## Targeted capacity follow-up

Anti-Magic Shell (`Aams`, `Aam2` and corresponding creep/item handlers)
checks the target's actual ROC/TFT buff identity and status capacity during
`A_VALIDATE`, before the shared cast pipeline commits resources. `REUSE` is
allowed; `FULL` and `INVALID` are rejected. At execution the application can
still fail if the target changes between validation and impact.

Possession Two additionally checks both target and caster status capacity
before creating its channel thinker; this is an impact-time defensive check,
not a complete two-target transactional allocation. Area Roar continues to
allow partial recipient success rather than rejecting the entire cast when
some nearby units are full.

## Spell Steal eligibility hardening

Spell Steal now validates a transferable source and a receiver with a free
status slot before the cast commits. The same selection policy runs at impact:
it searches later eligible source statuses when earlier ones have no receiver.
A post-validation change can still cause a no-op, as with other delayed spells.
Transfer remains restricted to the reviewed simple status families; arbitrary
ability callback state and visual reconstruction are not newly supported.

## Incinerate death consumption

Incinerate records the originating ability explicitly on its hit mark. Its
`A_STATUS_DEATH` callback consumes the mark through deferred lifecycle removal
before immediate explosion damage, preventing nested death dispatch from
spawning another blast. Invalidated sources also retire the mark through the
shared lifecycle without creating an explosion. The dying unit is not refreshed
during death dispatch; ordinary expiry and dispel continue to use their normal
removal paths.

## Explicit magical dispel eligibility

Dispel Magic, Purge and Abolish Magic use `unit_status_can_magic_dispel()`.
It preserves historical handling for unclassified legacy timed statuses,
removes explicitly magical statuses when otherwise eligible, and skips
explicitly physical-only or ambiguously dual-classified statuses. Explicit
undispellability and authored special cases still take precedence. The more
general `unit_status_can_dispel()` continues to define baseline status
eligibility for non-magical lifecycle consumers. New status producers must set
the correct classification to opt into the stronger distinction.

## Classified existing spell families

The following application sites now tag their known stock buff identities as
magical without adding transfer eligibility: Rejuvenation (`Brej`) and Roar
(`Broa`) are positive; Curse (`Bcrs`), Unholy Frenzy (`BUhf`/`Buhf`),
Cripple (`Bcri`) and Soul Burn (`BNso`) are negative. These tags are applied
only when the returned slot has the expected buff identity; a custom BuffID is
left unclassified. Existing transferable flags on Bloodlust, Faerie Fire and
Inner Fire are unchanged. Physical-only families are listed below.

## Independent Disease Cloud infections

Disease Cloud (`Aapl`, including alias `Aap1`) now uses independent `Bapl`
status instances keyed by source incarnation. Each emitter owns its own duration
and one-second damage schedule; re-exposure to the same source refreshes
only that instance without resetting its pulse deadline. Dispel or expiry
of one instance does not remove another source's infection. Allocation
failure leaves existing infections intact; the generic HUD remains
rawcode-deduplicated. Other poison families remain legacy/rawcode-owned.

## Physical-only Warcraft ability statuses

Stock Ensnare/Web binds (`Bens`, `Bena`, `Beng`, `Bwea`, `Bweb`), poison
attack tokens (`Bpoi`, `Bpsd`, `BIpb`, `BIpd`) and Disease Cloud infection
(`Bapl`) are classified as negative physical statuses at their owning
application sites. Magical dispel abilities leave them in place, while generic
status removal remains available for expiry, scripted removal and death.
Custom BuffIDs remain unclassified so stock semantics are not imposed on map
content. These physical classifications do not make the effects eligible for
Spell Steal.

## Possession Two status allocation transaction

`Aps2` validates that both channel status records have free slots before
committing resources. It does not replace existing `Bpos`/`Bpoc` ownership.
Execution rechecks capacity, applies target then caster status, and removes
the newly installed target status if the second application fails. The channel
thinker and target invulnerability are created only after both succeed. If
capacity changes between validation and execution, the cast may already have
committed its cost before execution detects the failure.

## Lightning Shield capacity safeguard

Lightning Shield validates the authored target buff before committing a cast.
Its execution path rechecks by applying the status first; if insertion fails,
it does not create or refresh a damage thinker. Existing instances may be
reused according to the normal status stacking policy. Area buffs such as Roar
retain per-target partial-success semantics, and Purge may dispel even if its
subsequent slow status cannot be allocated; these have separate ability-level
failure semantics.

## Lightning Shield reach and ticks

Measured in 1.29.2 with `tools/oww.py parity tools/parity/probes/lightning-shield.j` (issue #1546): a Wand of
Lightning Shield (`AIls`: Area1 160, DataA1 20) on a Footman at Lost Temple's sleeping centre camp.

- **Reach:** a unit is hit when its centre is within Area1 plus its own collision (UnitBalance `collision`, 31 for a
  Footman): Footmen 174 and 190 from the carrier were hit, one 204 away was not. The carrier's own size does not count.
- **Sleepers:** a creep in natural sleep is never hit. The one 100 away woke in the same tick, untouched (the camp's
  call for help from the hurt awake Gnoll), and was hit from the next tick on.
- **Ticks:** DataA1 is per second, dealt as two halves 0.5 s apart (10, 10, ...), the first when the buff lands.
- Every other unit is hit: own, allied, enemy and Neutral Hostile, never the carrier.
- **Source:** the shielded unit deals the damage: `GetEventDamageSource` named the Footman, not the Paladin who used
  the wand (`tools/parity/probes/lightning-shield-sleep.j`, which also places Paladins 188 and 196 from the Footman:
  188 hit, 196 not). Area1 and DataA1 come from the cast's own alias (`AIls`, `ACls`), not Alsh's row.

`lsh_think` (`skills/s_orc_abilities.c`) applies these. The tests are in `t_lightning_shield_reach.c`.

## Area status partial-success regression coverage

Roar remains a best-effort area cast: when one friendly target has no status
capacity, other eligible friendly targets still receive the authored buff and
damage bonus. Purge dispels eligible effects before installing its slow; a full
array of undispellable statuses remains intact, while removing a dispellable
status may free a slot for the slow. Tests exercise the production spell
handlers with authored fixture data rather than introducing global capacity
rollback or all-or-nothing area semantics. They do not cover every area spell
or projectile impact-time capacity change.

## Delayed-status producer allocation safeguards

Aerial Shackles preflights the victim's authored target buff before cast commit,
then requires successful insertion before activating its channel thinker or
first damage tick. It reserves the thinker first and frees it if status
insertion fails. Item Defense AoE counts only recipients whose timed status
was successfully applied; an entirely full area does not report successful
status application. Other multi-target spells retain their individually
documented best-effort behavior.

## Channelled status instance ownership

Aerial Shackles captures the applied target status `instance_id` in its
channel thinker. Periodic damage and cancellation cleanup verify that exact
instance rather than relying on the buff rawcode alone. Dispel or replacement
ends the old thinker without damaging the target or clearing its replacement
buff. Shackles remains a single rawcode-owned ability family; independent
simultaneous sources are not enabled.
