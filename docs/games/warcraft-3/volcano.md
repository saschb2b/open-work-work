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
| `Area` | 500 | — | ring k at k × `Area` / (`DataA` + 0.5) |
| `UnitID` | `Volc` | Destructible ID | volcano doodad at the channel point (`G_CreateDestructable`) |
| `BuffID` | `BNvc,BNva` | — | `BNva` (second token) marks a unit a rock hit; it takes no other rock while it lasts |
| `targs` | ground,structure,notself,tree,debris | — | living ground/structure + tree/debris destructibles |

The rocks come from the XNvc effect row: `Missileart` `VolcanoMissile.mdl`, `Missilespeed` 400, `Missilearc` 0.8.

## Rocks

Measured in 1.29.2 (#1833) with `tools/parity/probes/volcano-grid.j` (one Volcano, all eight waves) and
`volcano-grid4.j` (four Volcanoes, first wave). Each places a grid of 529 enemy Footmen (collision 31), which the
game spaces about 64 apart: use the probe's `u` lines, not the nominal 50 grid.

- **A wave is rocks in rings.** Every `DataC` from EFFECT for `DataB` waves. At stock settings a centre rock
  and 5, 7 and 9 rocks on rings at about 143, 286 and 429. Overlap hid rocks in the original sample.
- **When.** A wave's rocks leave between 0.93 and 2.67 s after it starts (impact time minus distance / 400) and fly
  to their point; the first wave's hits ran from EFFECT + 1.17 s to EFFECT + 3.74 s.
- **Reach.** Full damage extends half a ring spacing and reduced damage one spacing, plus collision.
  At one, two and three rings the median farthest Footman hit was 366, 230 and 171 away. Only Footmen
  were measured. Zero rings retains the previous single rock with 70/140 reach.
- **Guard.** The damage callback already sees `BNva`. A half hit can refresh once, when a rock first reaches
  the unit with its full-damage core. Even a rock from a later wave can do this. That overlap deals no damage
  and adds no stun. A full hit starts with no refresh available. The status payload records whether a half
  hit can still upgrade, so dispelling the guard clears it and a save retains it.
- **The channel** ends with FINISH and ENDCAST at EFFECT + `DataB` x `DataC` (40.67 s for EFFECT 0.67), after the
  last wave's rocks have landed.

For #2152, pack `volcano-grid4.j` with `UnitRemoveAbility(GetTriggerUnit(),'BNva')` after logging positive
damage. Apply `maptool -objects` with `-obj ANvc.Nvc1:1=N` and run each map through
`python3 tools/oww.py retail MAP --result volcano-grid4.txt --timeout 100`. Group hits by caster and time,
separating simultaneous blasts by spatial clusters in event order. Average each cluster's actual unit positions.
At N = 1, 2, 3, 4 the four casts gave 6, 13, 22, 32 rocks each. Mean ring radii were 333, 201/403,
140/288/427 and 113/227/337 respectively. N = 5 through 8 compressed the four rings without adding a fifth.

For #2165 run `volcano-grid.j` twice, polling rows and columns −11 through 11 every 0.05 s and finishing
at 19 s to fit the trace. Log zero damage and the guard level in the control. In the second run log only
positive hits and remove the guard as above. Match by unit and impact time. All 398 observed expirations
fell within 0.06 s of the first full impact plus five seconds (159 initial full hits and 111 upgrades)
or the first half hit plus five seconds (128 without an upgrade). Unit 260 took 50 at 2.15 s, overlapped
half blasts at 2.88 and 3.61 and a full blast at 4.10, then lost the guard at 9.10.

| Per wave, `volcano-grid.j` | Hits | Full | Damage |
| --- | ---: | ---: | ---: |
| 1.29.2, first wave | 229 | 85 | 15,700 |
| 1.29.2, waves 2–8 | 143–170 | 52–65 | 9,750–11,750 |
| Ours, first wave | 216 | 72 | 14,400 |
| Ours, waves 2–8 | 128–183 | 41–75 | 8,450–12,900 |
| 1.29.2, whole cast | 1,321 | 484 | 90,250 |
| Ours, whole cast | 1,308 | 452 | 88,000 |
| Ours before #2165 and #2152, whole cast | 1,447 | 513 | 98,000 |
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
