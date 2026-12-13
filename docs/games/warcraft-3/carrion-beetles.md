# Carrion Beetles

## Contract

Crypt Lord Carrion Beetles (`AUcb`, `CAbilityCarrionScarabs`) targets one
raisable ordinary corpse and consumes it to create permanent beetle summons.
The spell supports manual corpse targeting and right-click autocast. Autocast
chooses the nearest valid corpse within authored range. Each Crypt Lord is
limited to its authored maximum of living beetles; dead beetles no longer count.
A script cannot order it: 1.29.2 refuses `carrionscarabs` from every order native
([Raise Dead's script orders](raise-dead.md#script-orders)).

## Object data

The local ROC and TFT `AUcb` rows agree:

| Field | Stock value | Runtime meaning |
| --- | ---: | --- |
| `Cost` | 30 | Mana per successful cast |
| `Cool` | 6 | Cooldown |
| `Rng` | 900 | Corpse target range |
| `Dur` | 0 | Permanent beetle life |
| `targs` | `dead` | Corpse target category |
| `DataA` | 1 | Beetles created per consumed corpse |
| `DataC` | `ucs1` / `ucs2` / `ucs3` | Summoned unit by ability rank |
| `DataE` | 5 | Maximum living beetles per Crypt Lord |

These fields are read from the concrete ability row, so map-authored aliases
retain their own cost, range, beetle type and cap. The `AUcb` unit ability data
does not enable autocast by default; the player can toggle it with the command
button's right-click autocast control.

## Runtime flow

`s_skills.c` registers `AUcb` as a unit-target spell with `AB_AUTOCAST`.
`CAbilityCarrionScarabs` validates corpse eligibility, range and remaining
beetle capacity. Manual casts use the shared unit-target spell approach. The
autocast callback finds the nearest eligible corpse and submits the same spell
through `S_CastUnitTargetSpell`.

On execution, `DataA` beetles of the rank's `DataC` unit type are created at the
corpse location with `S_SummonAbilityAt`. A corpse is removed only after at
least one beetle was successfully created. `DataE` counts living beetles whose
`summon_ability` belongs to this Carrion Beetles ability and whose summoning
owner is the Crypt Lord. A zero-duration summon receives no timed-life status.

## Tests

`games/warcraft-3/game/tests/t_carrion_beetles.c` drives the ordered cast, the
`DataE` cap and switched-on autocast through the real scheduler with
off-stock `DataA`, `DataC` and `DataE`, in ROC and TFT. `DataC` names the
peasant there because the fixture archive has no beetle stats, and a summon
with no life is dead at once. `t_autocast_default_on.c` checks that autocast
starts off.

## Maps that replace it

A map can give its Crypt Lord another ability in place of `AUcb` through the
hero's `uhab` field in `war3map.w3u`. Retail shows the same replacement, so it
is the map's design and not an engine fault. Two Footman Frenzy maps do it:

| Map | Crypt Lord | Replacement | Base | What it does |
| --- | --- | --- | --- | --- |
| Footman Frenzy v5.0 AI | `U005` | `A01C` "Summon Beatels" | `ANsq` Summon Quilbeast | No target or corpse: 2–15 beetles (`ucs1`–`ucs3`) by rank |
| Footmen Frenzy Solo v1.7-4 | `U005`, `U019` | `A029` | `ACs7` Feral Spirit | No target or corpse: 3–9 custom beetles for 50 s |

v5.0 also changes the `AUcb` row (6 ranks and custom beetles), but no hero in
the map carries it. To check a map, extract `war3map.w3u` with `mpqtool -mpq
<map> cat war3map.w3u` and read the hero's `uhab` modification.

## Data inspection

The local rows were inspected with:

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw AUcb
build/bin/mpqtool -data 'data/Warcraft III' cat Units/UnitAbilities.slk
```

`ability_audit` reports the same `AUcb` rank values in ROC and TFT. `Ucrl` has
`AUcb` in its hero ability list, and the unit ability row leaves its autocast
default off.
