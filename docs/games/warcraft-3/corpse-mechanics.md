# Corpse Lifecycle, Cannibalize, and Raise Dead

## Contract

Open Work Work keeps corpse existence in authoritative unit state. `UnitData.deathType`
controls the stock authored policy: bit 0 means the dead unit may be raised and bit 1
means its remains use a decay lifetime. Runtime lifecycle flags may further remove a
corpse from eligibility (`AI_CORPSE_UNRAISABLE`) or temporarily reserve it for an
active consumer (`AI_CORPSE_RESERVED`).

A corpse is usable only while the edict is still live, is a dead monster, has the
authored raise bit, and is neither unraisable nor reserved. Ability-specific target
masks are then applied by `S_SpellAllowsCorpseTarget`; corpse checks deliberately do
not reuse the living-target spell-immunity/invisibility gate.

Corpses a script lays, holds or is told about are in [Corpses a script makes](script-corpses.md).

## Decay timing

For ordinary units, `UnitData.death` controls when the death period ends and corpse decay begins. The Death
clip can finish sooner and hold its final frame. The deadline runs during `PauseUnit` and uses simulation time
regardless of animation speed. A kill from a timer uses that timer's expiry within the simulation frame.
Authored zero ends at the first simulation opportunity. Missing values, Heroes and special death paths retain
their existing handling.

The fixed-model 1.29.2 control cloned one Flying Machine with death times 0, 0.04, 0.35, 1.0 and 4.2 s.
The first empty-handle polls were 0.010, 0.050, 0.370, 1.010 and 4.210 s after death, with 20 ms polls.
The 4.2 s clone also read 4.210 while paused or at double animation speed.

Buildings start `StructureDecayTime` when their authored death period ends.
`monster_think` must not run the new decay callback on that same frame.
Doing so spent 100 ms before any decay time elapsed. The Necropolis in
`tools/parity/probes/combat-death.j` has 3 s of death and 30 s of decay.
At 20 ms polls its handle first disappeared at 32.920 s before the fix and 33.020 s afterward,
versus 33.018 s in 1.29.2. The normal 250 ms poll runs before the entity
pass, so a deadline on the poll boundary can first appear one poll later.
For example, the Frost Wyrm and Wisp read 2.250 and 3.250 s here but 2.000
and 3.000 s in retail. With 20 ms polls both engines read 2.020 and 3.020 s.

When the death period finishes:

```text
ordinary unit with raise and decay bits (deathType 3)
  -> Misc.DecayTime flesh phase
  -> Misc.BoneDecayTime bone/remains phase
  -> remove edict

ordinary unit with only the decay bit (deathType 2)
  -> Misc.BoneDecayTime bone/remains phase
  -> remove edict

structure with decay bit
  -> Misc.StructureDecayTime
  -> remove edict

Hero
  -> Misc.DissipateTime
  -> persistent Hero revival state

AI_CORPSE_NO_DECAY or no authored decay bit
  -> remove after the death presentation
```

`DecayTime`, `BoneDecayTime`, `StructureDecayTime`, and `DissipateTime` are already
loaded from the active Warcraft misc data / map overrides. The simulation timers own
corpse existence. Presentation follows Warsmash's `RenderUnit` contract: `Decay Flesh`
is stretched across `DecayTime`, `Decay Bone` across the ending bone/structure decay
duration, and Heroes use `Dissipate` across `DissipateTime`. The model selector first
tries the requested secondary tag, then falls back within the same primary animation
family (so a lone generic `Decay` sequence can serve both phases). A model with no
usable Decay family does not block the authoritative corpse timer.
`AI_CORPSE_RESERVED` suspends either ordinary decay phase while a consumer owns the
corpse. The flag rides in persisted `aiflags`, so no new save pointer is required.

The Demolisher, Meat Wagon, Glaive Thrower and Siege Engine have authored `deathType` 2. In the 1.29.2
combat-death probe, the first three disappear at 91.50, 89.75 and 91.50 s after the kill. The bone timer
starts when death presentation ends. A runtime `AI_CORPSE_UNRAISABLE` flag can deny resurrection while
the unit's authored bits still select both decay phases. Saving during decay retains the active move and its
remaining time.

## Explosions and shadows

1.29.2 blows up a unit that an artillery weapon kills: the body and its handle are gone within one 50 ms poll, the
unit's Special Art plays and no corpse stays. Measured with `weapon-kill.j`, `artillery-blast.j` and
`explode-and-revive.j` in `tools/parity/probes/`:

| What kills or marks the unit | Result in 1.29.2 |
|---|---|
| `artillery` and `aline` weapons: Cannon Tower, Mortar Team, Demolisher, Meat Wagon, Glaive Thrower | blown up, the aimed unit and those beside it; Attack Ground too |
| `msplash`, `mline`, missile and instant weapons | an ordinary corpse |
| `UnitDamageTarget` with a Demolisher as the source | an ordinary corpse |
| `SetUnitExploded` | the same explosion for any kill |

Only a unit whose Death Type has the raise bit (1 and 3) blows up, with or without Special Art and whatever its
classification. Death Type 0 and 2, and every Hero, die as usual even under `SetUnitExploded`: Demolisher, Farm, Siege
Engine, Skeleton, Treant, Water Elemental, Wisp, Phoenix, Goblin Sapper. A Footman with Reincarnation came back from
both. `G_UnitBlowsUp` (`units/death_timing.c`) holds the rule. `resolve_splash_point_hit` arms the explosion around
each artillery hit and disarms a survivor, so nothing new is saved.

A unit loses its shadow with the killing blow (`RF_NO_SHADOW` in `unit_die`), buildings and Heroes included.
Resurrection, `ReviveHero` and a Hero's Reincarnation give it back. The Footman that Reincarnation brought back had
none, and Open Work Work copies that.

With the stock constants, `creep-death.j` reads the same lifetimes in both engines: Death Type 0 and 1 vanish when the
death time ends (3.05 s for a Footman, 0.35 s at a death time of 0.3), types 2 and 3 stay as a corpse. A tower
defense whose creeps vanish sets one of these, removes the dead unit, or kills with artillery.

Not measured: a script-exploded Phoenix still leaves its egg in 1.29.2 and leaves none here, and what a second Phoenix
cast does with the first bird.

## Cannibalize (`Acan`)

Cannibalize is a no-target channel. It searches `DataB` for the nearest non-Hero corpse
allowed by the ability's authored Targets Allowed field. Stored Meat Wagon corpses are measured
at the holder's current position; if the caster must approach one, movement targets the Wagon
while the consuming thinker continues to own the actual hidden corpse entity. A successful cast reserves the
corpse for the entire channel by setting `AI_CORPSE_RESERVED` and installing the
ability-alias targeting status used by the Warsmash behavior definition. Other corpse
consumers therefore cannot claim the same remains. A script cannot order it: 1.29.2 refuses
`cannibalize` from the order natives ([Raise Dead's script orders](raise-dead.md#script-orders)).

`DataA` is HP restored per second. Open Work Work applies that amount continuously on the
simulation cadence while the shared channel remains valid. The channel ends when:

- the caster reaches maximum life;
- the authored ability duration expires; or
- normal channel rules interrupt the caster (movement, stun, death, replacement order).

Every started Cannibalize channel consumes its reserved corpse when the channel ends,
including interruption. No valid corpse rejects before spell commitment and reports the
Warcraft `Cantfindcorpse` CommandStrings key. Warsmash confirms that the remaining cast
presentation belongs to the shared spell behavior (`Animnames`, unit cast point/
backswing, and the ability's looped sound) rather than an `Acan`-specific effect model;
Open Work Work does not yet have that complete generic cast-presentation scheduler.

## Raise Dead (`Arai`, `ACrd`, `AIrd`)

Raise Dead is an automatic corpse-target spell. Retail documentation states that it
preserves stronger corpses by choosing a lower-ranked eligible corpse first (for example,
a critter before a Ghoul); Open Work Work uses the same `UnitBalance.level` rank already used
for the inverse "most powerful corpse" ordering of Resurrection/Animate Dead, then distance
as the equal-rank tie-breaker. This intentionally differs from current Warsmash, which
selects the nearest corpse. `Arai` retains autocast; `AIrd` uses the same implementation
for the item alias.

Autocast is on from the start for a unit that carries `Arai` or an alias of it such as
`ACrd`, although `UnitAbilities.slk` leaves `auto` blank for the Necromancer: a trained
Necromancer, a computer player's included, raises the corpses in its acquisition range
without being told to ([On without an `auto` cell](autocast.md#on-without-an-auto-cell)).
How far it looks, edge to edge by the caster type's `acquire`, is in [Raise Dead's corpse search](raise-dead.md).
The item alias `AIrd` has a `code` of its own and is cast by hand.

On resolution, the ability reads the two stock Object Editor summon groups directly:

```text
DataA times DataC unit type
DataB times DataD unit type
```

This supports the stock two-Skeleton layout and data/upgrade variants without unit-ID
special cases. Each result:

- uses the consumed corpse location and facing, moving each summon to a distinct
  pathable position if the corpse location overlaps a building or another unit;
- belongs to the caster's player;
- records `summon_ability` so `UNIT_TYPE_SUMMONED` and shared summon consumers identify it;
- uses the common `BTLF` timed-life clock for engine lifetime semantics;
- also receives the ability-authored first `BuffID` for Warcraft buff identity/presentation;
- emits the authored ability `Effect` presentation at the created unit.

The installed TFT upgrade table identifies `Rusl` (Skeletal Longevity) as effect
`rrai`, base `15`, with the description “undead skeleton life span.” Raise Dead adds
that authored researched effect to its summon duration through the generic player-tech
lookup. `Rusm` (Skeletal Mastery) remains on the existing generic `rlev` path, which
raises `Arai` to its authored second level. The Necromancer's level-one `Arai` command
is available in TFT before research; mastery upgrades the second summon group to a
Skeletal Mage without acting as an unlock requirement.

`UnitID`/`Raiu` is not a summon-output field for this ability family: Warcraft metadata
labels it **Unit Type for Limit Check**. Stock Raise Dead limits that authored type to 25
living summoned units per player; after a cast crosses the cap, Open Work Work retires the
oldest matching summon first (stable `spawn_time`, then entity-number tie-break). Clearing
`Raiu` in a custom ability disables this check. Skeletal Mastery's second summon type does
not implicitly join the limit unless authored as the `Raiu` type.

The corpse is removed after the summon groups are created. If no valid corpse exists,
the cast rejects before cost/cooldown commitment with `Cantfindcorpse`.


## Graveyard Create Corpse (`Agyd`)

Measured in 1.29.2 with `tools/parity/probes/grave-slots.j` and `grave-corpses.j`
([#3076](https://github.com/saschb2b/open-work-work/issues/3076)). `DataA`/`Gyd1` is the number of places (5),
`DataC`/`Gyd3` (**Radius of Corpses**, 250) the circle they lie on, `Cool` (15 s) the time between two corpses and
`UnitID`/`Gydu` their type. `DataB`/`Gyd2` (200) is the **Radius of Gravestones** and places no corpse.

- The first place is due north, the others follow clockwise, evenly: (0, 250), (238, 77), (147, -202), (-147, -202) and
  (-238, 77). A blocked place gives way like `CreateUnit`'s.
- The corpses face 0 and belong to Neutral Passive.
- A Graveyard a script makes lays its first corpse at once, a built one a whole `Cool` after it is finished.
- Every `Cool` the first free place gets one. With all of them taken the clock stands: a corpse taken away at 70 s was
  replaced at 85.05 s, in its own place. Two taken at 100 s came back at 115.04 and 130.04.
- Only its own corpses count. Two dead Footmen within 250, or a second Graveyard 384 away, changed nothing.
- They do not decay while it stands. When it falls they all begin as fresh ones, with the decay event.

`skills/s_graveyard.c` keeps the places. `graveyard_think` is the clock (`freetime`, 0 while it stands). A corpse names
its Graveyard as `owner` and is `AI_CORPSE_SUSPENDED`. One that was raised, taken by a Meat Wagon or told to go on
decaying is no longer the Graveyard's and leaves its place free. Before, the building counted every Ghoul corpse nearby,
laid its own on a spiral of `DataB`, gave them to its player and let them decay.

1.29.2 lays a script's first corpse inside `CreateUnit`, ours in the Graveyard's first frame.

## Shared / deferred work

The high-confidence corpse-cargo follow-up resolves several earlier ambiguities:

- Meat Wagon cargo keeps the actual corpse edict hidden/paused, but its **effective gameplay
  position is the current holder position**. Cannibalize range and Raise Dead range/spawn
  position therefore follow a moving Wagon rather than the corpse's stale pre-load coordinates.
- Dropping a corpse that was already in the bone/remains phase restarts the map-authored
  `BoneDecayTime`, matching Warcraft's cargo/decay behavior. The generic cargo death path
  already spills stored corpses when the Wagon is destroyed.
- Raise Dead honors its authored `Raiu` limit-check unit type with the stock 25-per-player
  oldest-first cap.

Remaining work is deliberately limited to behavior that still lacks an exact contract:

- Blizzard's classic documentation confirms that a group Cannibalize order assigns corpses
  to the most injured units first and that ordinary group orders do not interrupt units
  already Cannibalizing. The exact injury comparator/tie order and the generic distinction
  between group orders and an explicit single-unit cancellation still need a shared
  multi-selection/group-order policy; do not add an `Acan` special case to generic orders.
- Cargo evidence establishes a bone-phase timer restart on unload. Exact behavior for a
  corpse picked up during the brief flesh phase, plus exact multi-corpse unload facing and
  placement, remains unresolved; Open Work Work keeps the generic unstuck placement path.
- Corpse state requests the standard model sequences `Decay Flesh` and `Decay Bone` at
  the matching simulation phase and maps model-frame progress across the authoritative
  gameplay duration. Missing secondary tags fall back within the same primary animation
  family; if no Decay sequence exists at all, lifetime correctness remains independent of
  presentation. Retail-vs-Warsmash differences for malformed custom models are still a
  visual-verification item, not a gameplay blocker.

## Death cleanup and missing animation clips

Measured in retail 1.29.2 (custom probe map with `Misc.DecayTime=1`, `Misc.BoneDecayTime=2`, `Misc.StructureDecayTime=2`, and custom Footmen using `LOSBlocker.mdl` with no `Death`/`Decay` clips and `Gyrocopter.mdx` with `Death` only):

- **Death thresholds:** `SetWidgetLife` kills unit widgets at `<= 0.405` (`0.4051` stays alive, `0.405` dies with life `0.0` and fires death triggers) while [destructables and items](widget-death-events.md#its-life) die with less than `0.401` (`0.405` stays alive). `BlzSetUnitRealField(..., UNIT_RF_HP, v)` uses the same `0.405` threshold. Unholy Frenzy (`Auhf`) kills at `0.0` HP and fires `EVENT_UNIT_DEATH` with its caster as the killer. Writing positive life to a dead unit (`SetWidgetLife(dead, 100.0)`) stores the number without reviving it or re-enabling attacks, mana regeneration, `Apxf` (Phoenix Fire), or `AIcf` (Cloak of Flames).
- **Paused corpses:** Killing a paused Footman (`hfoo`), Flying Machine (`hgyr`), or Scout Tower (`hwtw`) advances both death and decay on the exact same schedule as unpaused units (`2.750 s`, `4.500 s`, and `6.250 s` on `0.25 s` polls).
- **Models lacking `Death` or `Decay` sequences:** Both `LOSBlocker.mdl` (no `Death`/`Decay`, `udtm=2.0`, `udea=3`) and `Gyrocopter.mdx` (`Death` only, no `Decay`, `udtm=2.0`, `udea=3`) keep their authoritative handle for `death + DecayTime + BoneDecayTime` (`5.250 s` on `0.25 s` polls), while visually hiding (`RF_HIDDEN`) as soon as they enter a phase whose model has no matching sequence (`Death` for `LOSBlocker`, `Decay` for `Gyrocopter`). Dead units never wrap their `Death` or last sequence back to frame 0 (`M_MoveFrame`).
- **Looping sounds, combat state, and FOW:** On death (`G_UnitDeathClearActiveState`), `s.sound` and `EF_FRAME_CLOCK` are cleared unconditionally, movement loops are blocked for dead monsters, passive aura/regeneration/spiked-barricades/disease-cloud/Cloak-of-Flames effects stop immediately, stale combat/order state (`goalentity`, retained patrol/follow/attack-move/hold state, weapon deadlines) is cleared, `unit_stand` / `ai_stand` / `G_UnitAcquire` / attack thinks refuse `SVF_DEADMONSTER` units, and dead buildings are neither remembered nor shown as known fog-of-war ghosts (`g_fow.c`).

## Verification

Focused tests cover these contracts:

```sh
python3 tools/oww.py test wc3-engine 'wc3_dead_unit_lifecycle.*'
python3 tools/oww.py test wc3-engine 'wc3_unit.*corpse*'
python3 tools/oww.py test wc3-engine 'wc3_ability_lifecycle.cannibalize*'
python3 tools/oww.py test wc3-engine 'wc3_spell.raise_dead*'
python3 tools/oww.py test wc3-engine 'wc3_graveyard.*'
```
