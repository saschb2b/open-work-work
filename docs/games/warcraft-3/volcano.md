# Volcano

## Contract

`ANvc` is TFT-only `CAbilityVolcano` (parent `AAsm`). ROC `AbilityData.slk`
has no row. It is a point-target channeled hero spell (`AB_SPELL | AB_CHANNEL`,
`SPELL_TARGET_POINT`). The Firelord must keep channeling; movement or stun
ends the channel through the shared `spell_run_frame` / `S_SpellChannelActive`
path, and the rocks still waiting to leave never leave. Rocks already in flight land.

WorldEdit `AbilityMetaData` labels (`WESTRING_AEVAL_NVC*` / `NVCU`):

| Field | Stock TFT | AbilityMetaData | Runtime use |
| --- | ---: | --- | --- |
| `DataA` | 3 | Rock Ring Count | rings of rocks a wave throws around a centre rock |
| `DataB` | 8 | Wave Count | waves; the channel lasts `DataB` x `DataC` |
| `DataC` | 5 | Wave Interval (seconds) | between waves; also how long `BNva` guards a hit unit |
| `DataD` | 2 | Building Damage Factor | a rock's damage x `DataD` on a building |
| `DataE` | 100 | Full Damage Amount | a rock's damage near it |
| `DataF` | 0.5 | Half Damage Factor | a rock's damage farther out: `DataE` x `DataF` |
| `Dur` / `HeroDur` | 2 / 1 | — | the rock's **stun** (`Bstu`) |
| `Area` | 500 | — | where the rings lie: ring k at k x `Area` x 0.87 / `DataA` |
| `UnitID` | `Volc` | Destructible ID | volcano doodad at the channel point (`G_CreateDestructable`) |
| `BuffID` | `BNvc,BNva` | — | `BNva` (second token) marks a unit a rock hit; it takes no other rock while it lasts |
| `targs` | ground,structure,notself,tree,debris | — | living ground/structure + tree/debris destructibles |

The rocks come from the XNvc effect row: `Missileart` `VolcanoMissile.mdl`, `Missilespeed` 400, `Missilearc` 0.8.

## Rocks

Measured in 1.29.2 (#1833) with `tools/parity/probes/volcano-grid.j` (one Volcano, all eight waves) and
`volcano-grid4.j` (four Volcanoes, first wave). Each places a grid of 529 enemy Footmen (collision 31), which the
game spaces about 64 apart: use the probe's `u` lines, not the nominal 50 grid.

- **A wave is rocks in rings.** One rock lands 0–25 from the point, then rings at about 145, 290 and 435 (117–179,
  250–312, 366–475 seen) with at most 1 / 5 / 6 / 10 rocks seen. Every `DataC` from EFFECT, for `DataB` waves.
- **When.** A wave's rocks leave between 0.93 and 2.67 s after it starts (impact time minus distance / 400) and fly
  to their point; the first wave's hits ran from EFFECT + 1.17 s to EFFECT + 3.74 s.
- **Reach.** A rock deals `DataE` to a Footman whose centre is within about 101 of the impact and `DataE` x `DataF`
  out to about 171; the engine reads these as 70 and 140 plus the unit's collision (`S_SpellInArea`), as other area
  spells reach (area-spell-reach.md). Only Footmen were measured, so whether the reach adds collision is open.
- **One rock a wave.** A hit logs two 0-damage `EVENT_UNIT_DAMAGED` (the `BNva` and stun buffs, #1788) before the
  damage. While `BNva` lasts the unit takes nothing from other rocks. It ended 4.95–5.0 s after the hit for three of
  five polled units and 5.8 s for two. The engine gives it `DataC`; renewing it with every rock that reaches a unit
  spared half of each later wave, far more than 1.29.2 did. A guard of 5.2 s would fit 1.29.2's later waves best.
- **The channel** ends with FINISH and ENDCAST at EFFECT + `DataB` x `DataC` (40.67 s for EFFECT 0.67), after the
  last wave's rocks have landed.

`volcano_ring_rocks` reproduces 1 / 5 / 6 / 10 at `DataA` 3. Other ring counts are a guess (#2152).

| Per wave, `volcano-grid.j` | Hits | Full | Damage |
| --- | ---: | ---: | ---: |
| 1.29.2, first wave | 229 | 85 | 15,700 |
| 1.29.2, waves 2–8 | 143–170 | 52–65 | 9,750–11,750 |
| Ours, first wave | 230 | 79 | 15,450 |
| Ours, waves 2–8 | 145–187 | 50–70 | 9,750–12,850 |
| Ours before #1833, every wave | 202 | 47 | 12,450 |

## Data Flow

```text
AbilityData.slk (ANvc, TFT only)
  -> DataA..F, Area, Dur/HeroDur, UnitID, BuffID, targs
CAbilityVolcano + S_SpellChannelThinker
  -> G_CreateDestructable(UnitID) at point (Volc doodad, Birth rises from below ground)
  -> volcano_think: every DataC while S_SpellChannelActive, volcano_wave spawns one thinker per rock
     -> volcano_rock_launch: at its launch time, unless the wave thinker's serial changed (channel over),
        sends the presentation missile and waits its flight (distance / Missilespeed)
     -> volcano_rock_land_wait -> volcano_rock_land: the blast
        -> units: S_SpellDamageUltimate (spell damage, pierces immunity), Bstu stun, BNva for DataC
        -> trees/debris: G_DestructableApplyDamage by the same reach (not measured in 1.29.2)
  -> DataB x DataC after EFFECT: removes the incarnation-checked doodad, ends the channel
```

## Known Pitfalls

A prior “finish Volcano coverage” test was reverted because it invented field
meanings (notably treating `DataF=40` as damage). Always map fields from
`AbilityMetaData` / the ubertip, not from guessed numeric coincidences.
Do not treat `Dur` as channel lifetime.

The per-kind factors once seen (an Archmage taking 70 or 35, a Footman 100 or 50) are the rock's distance and the
0.70 Spells-on-Hero factor, not unit kinds (firelord.md).

## Diagnostic Workflow

```sh
build/bin/ability_audit -mpq War3.mpq -mpq War3x.mpq -raw ANvc
python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/volcano-grid.j --retail --native --timeout 400
```

## Verification

```sh
python3 tools/oww.py test wc3-engine 'wc3_volcano*'
python3 tools/oww.py test wc3-engine 'wc3_spell.volcano*'
```

`t_volcano_rocks.c` covers one rock's reach (`DataA` 0 throws the centre rock alone), the stock rings, one rock a
wave in a crowd, the channel's length and a save with a waiting rock. `t_volcano.c` (non-stock `DataB` 2,
`DataC` 3, `DataE` 40, `DataD` 3, `DataF` 0.25, `UnitID` `Vtst`) covers damage, building factor, half damage,
`Bstu` Dur vs HeroDur, trees/debris, the doodad and a move cancelling the waiting rocks.
