# Pandaren Brewmaster (TFT)

The active Warcraft III dataset governs the normal (`ANbf`, `ANdh`, `ANdb`,
`ANef`) and campaign (`ANcf`, `Acdh`, `Acdb`, `Acef`) skill aliases. Gameplay
belongs in the Warcraft III game module. All rank numbers below are from the
reported active TFT data and are **not** hardcoded in the implementation.

## Breath of Fire and Drunken Haze

Breath of Fire uses `DataA` initial damage, `DataB` total initial-damage budget,
`DataC` length, `DataD` terminal cone width, and `DataE` ignition damage per
second. `ANbf` inherits from `AUcs`. The point chooses the direction for the
shared Carrion Swarm wave in `s_area_spell.c`. Its first circle leads the
caster by `Area`, then widens from `Area` to `DataD` over `DataC` travel.
The radius includes target collision. Clipping the target centre at `DataC`
missed a Scout Tower at (420, 260) with a 375 travel distance (#1824).
The wave records hits and the remaining budget across saves. At impact,
`S_BrewmasterBreathHit` checks for `BNdh` and starts the `BNbf` burn without
consuming Haze.

Without Haze, the wave's saved hit record exposes `BNbf` to `GetUnitAbilityLevel` until the
wave retires. This does not create an ignition or overwrite an existing burn. The Footman in
`tools/parity/probes/neutral-spell-markers.j` first showed the marker at 0.94 s and lost it at
1.26 s in 1.29.2, against 1.00 and 1.40 s here. Test: `wc3_neutral_spell_markers.*`.

Ignition is owned by a dispellable `BNbf` status and a saveable one-second
thinker keyed to the status instance. New applications replace the previous
status: its old thinker retires without applying extra damage. Dispel, target
death and expiration stop damage. `BNbf` target art is owned by the status.
`ANbf`'s `BreathOfFireMissile.mdl` travels with the wave at the profile's
`Missilespeed` (1050). Missing art leaves the damage wave active.
The persistent `BreathOfFireDamage.mdl` target effect appears on ignited units.

The Breath of Fire round of `tools/parity/probes/hero-effects-neutral1.j`
aims 250 ahead. At ranks 1/2/3 the tower took 65/125/170 at 0.60/0.70/0.60 s
in 1.29.2 and 0.70/0.70/0.60 s natively. The Gryphon took damage at 0.50 s
in both. `wc3_brewmaster.breath_wave_reaches_tower_after_near_units` saves
after the Gryphon hit and checks that the tower still takes damage.

Drunken Haze (`ANdh`, `Acdh`) launches the authored homing bottle and samples
its `Area` at impact. The resulting `BNdh` status owns its duration, target art,
DataC movement-speed reduction and DataB attack miss chance. The slow uses the
shared strongest-negative status modifier policy and does not require bespoke
movement logic. The miss roll occurs on the **attacker**, after the defender's
ordinary evasion roll. Campaign `Acdh` keeps its separate DataB/C values.

The 1.07 AbilityData schema omits `BuffID`; with `BZ_COMPAT_WORKAROUNDS`, the
stock `ANdh`/`Acdh` and `ANbf` families resolve to `BNdh` and `BNbf`. These
fallbacks are only used when the active row has no usable status ID, so custom
BuffID data remains authoritative.

## Drunken Brawler

The shared critical and evasion calculations also accept campaign `Acdb`.
Normal `ANdb` has critical chance `DataA=10%`, damage multiplier `DataB=2/3/4`,
and dodge chance `DataD=7/14/21%`. Campaign rank 4 uses its authored 6x
critical and 30% dodge. Existing combat timing and critical/evasion behavior
remain shared; stacking with other critical passives requires retail comparison.

## Storm, Earth and Fire

The `ANef`/`Acef` spell **does not have a UnitID**. Its `DataA` (`Nef1`) field is a
comma-separated `unitList` (`npn1,npn2,npn3` for stock `ANef` / `Acef` level 1,
`npn4,npn5,npn6` for campaign `Acef` level 2, or arbitrary custom `w3u` lists such
as `n001,n002,n003` or `n001,n002`). Retail 1.29.2 measurements (#2824) confirmed
that custom `w3a` `ANef` abilities spawn every unit listed in `DataA` and reform the
hero at the last surviving entry in reverse list order (`n003` -> `n002` -> `n001`,
matching Earth -> Storm -> Fire for stock data). The ability creates all authored
elementals atomically, registering ordinary summon ownership/events/abilities. If
spawning one fails, previously created elementals are retired and the hero is not
hidden (`wc3_custom_unit_skills.custom_brewmaster_split_uses_authored_unit_list`).

A live controller maintains the original hero's entity/JASS identity and a
`Dur` countdown (45 seconds normally, 60 seconds for campaign). While active
it hides, unlinks, pauses and suspends the original hero from world interaction
using the same game-owned hidden-unit contracts as other off-world effects.
Players selecting the hero receive the three elementals instead. Inventory,
hero skill ranks, experience and attributes remain stored on the hidden hero;
the elemental units never copy them.

The controller checks its linked elementals while the ultimate is active. If
all die, the hero is unhidden and killed. At expiry, the hero returns near the
highest-priority survivor (Earth, Storm, Fire). Surviving elementals die in the
order Fire, Storm, Earth. In 1.29.2 their death callbacks already see zero life
and hidden units. The dead handles remain readable for about 2.5 seconds before
the corpses are removed (#1792). The same controller persists in saves via the registered function
pointer and shared incarnation-safe owner identity. No new edict fields are
required. Elementals receive the authored `UnitAbilities` of their own form
(Storm: Dispel/Cyclone/Wind Walk/Resistant Skin; Earth: Spell Immunity,
Pulverize, Taunt, Resistant Skin; Fire: Permanent Immolation, Resistant Skin).

## Remaining retail parity / limitations

- Exact cone edges, target order at the damage cap and ignition tick phase
  remain unverified. The rank-one tower hit is one native frame late.
- Drunken Haze impact after primary target death and exact bottle arc/audio
  are not yet retail-verified.
- The linked hero is suspended rather than moved to an explicit separate realm.
  Suspension of active buffs, inventory cooldown ticks, shared selections and
  JASS event ordering should be checked in campaign and multiplayer.
- Storm/Earth/Fire vanish and return animations and exact return selection
  policy remain to be compared against MDX event metadata and retail.
- Existing elemental secondary ability implementations need their normal
  per-ability tests; their behavior is not automatically proven by this patch.

The provided report did not inspect the pending combined baseline or extracted
MDX event tracks. The behavior changes above should be tested against the
active source archive and retail, rather than inferred from model durations.

## Focused verification

Check normal and campaign rank ultimate cast, individual and simultaneous
elemental death, expiry with one survivor, full-death outcome, save/load during
split, hero inventory and level preservation, repeated casting, controller
cleanup on hero removal, as well as Haze/Breath interactions with nonstock
values, immune/air/organic targets, dispel and multiple casters.

## Merge hardening (November 2026)

Brewmaster split and JASS `PauseUnit` have independent pause ownership. A scripted pause applied during a split remains active on return, while clearing that script pause does not resume the hidden hero before the split finishes. This flag is serialized in save format 141.
