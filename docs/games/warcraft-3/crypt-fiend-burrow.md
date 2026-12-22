# Crypt Fiend Burrow (TFT)

The `Abur` ability is a researched, no-target transformation, not the neutral-creep
night sleep ability `ACsp`. The original unit `ucry` transforms into the burrowed
unit `ucrm`, and back again via `burrow`/`unburrow` orders. Research `Rubu`
permits the command only in TFT mode. Both forms use the same
`Units\\Undead\\CryptFiend\\CryptFiend.mdx` model. Burrowed presentation comes
from the model's `alternate` animation property, which selects `Stand Alternate`;
the transition uses the non-looping `Morph` and `Morph Alternate` sequences.
The alternate unit row provides movement, attack and regeneration properties;
the server uses the existing transform path rather than maintaining a separate
copy of those statistics.

## Invisibility

1.29.2's burrowed Fiend is invisible to enemies from the burrow's end (#1685; `tools/parity/probes/unit-stealth-cargo.j`:
Fiends ordered `burrow` read `IsUnitInvisible` for an enemy at 1.5 s, one ordered at 1 s at 2.5 s, to 30 s). Neither
form's data lists Permanent Invisibility (`ucrm` has `Aspa`, `Abur`, `Aiun`), so Burrow gives it.
`CAbilityCryptFiendBurrow` sets `UNIT_BALANCE_PERMANENT_INVISIBLE` on `A_UNIT_INIT` while the unit is the ability's
`UnitID` form. `SP_SpawnUnit` clears `runtime.flags` and sends `A_UNIT_INIT` on every type rebind, so the flag follows
the type: set at the burrow's end and for a unit placed burrowed, cleared when it rises. Detection then works as for any
invisible unit (`S_UnitIsInvisibleToPlayer`, `s_wards.c`). The flag is Permanent Invisibility's. With no `Apiv`, a cast
reveals the Fiend for good (`S_PermanentInvisibilityReveal`).

Run `python3 tools/oww.py parity tools/parity/probes/fiend-unburrow.j --record` for #1820.
With enemy vision over the map, both engines changed the enemy's `IsUnitInvisible` from true to false
and `IsUnitVisible` from false to true inside the 10.0 s timer callback that issued `unburrow`.
All 32 visibility samples matched through 13.0 s. The first `ucry` sample was at 11.5 s in 1.29.2
and 11.6 s in OWW. Visibility therefore precedes the change of type in both engines.

In `unit-stealth-cargo.j` a Sentry Ward placed at 1 s revealed Fiends 600 to 1000 away in the
engine, while 1.29.2 read all four invisible; that is #1813. Test: `games/warcraft-3/game/tests/t_burrow_invisible.c`.

## Verification and remaining fidelity

- Verify no Burrow command in RoC and a disabled command before Rubu in TFT.
- Research Rubu at the Crypt and verify Burrow/Unburrow on one and multiple Fiends.
- While burrowed check 5 HP/sec regardless of blight,
  disabled movement/attacks, damage from area spells, and save/load.
- Both orders keep the old type for the row's `Dur` (1.45 s) and turn the Fiend at `A_MORPH_END`. A click on the
  button gives the same orders (`S_FormCommand`, #3293); see
  [when a unit morph changes type](spell-cast-phases.md#when-a-unit-morph-changes-type).
- A Fiend a script creates burrowed lies under its mound from birth, see
  [units created in a second form](unit-animation-properties.md#units-created-in-a-second-form).
- The transform path relies on `ucrm` authored row for regeneration and visibility;
  compare those effects in actual loaded Warcraft data during manual verification.

Research references: Blizzard's classic Crypt Fiend page and TFT manual.
