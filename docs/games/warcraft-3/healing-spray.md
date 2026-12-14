# Healing Spray

## Contract

`ANhs` is TFT-only `CAbilityHealingSpray` (parent `ANcs` Cluster Rockets).
ROC `AbilityData.slk` has no row. It is a point-target channeled hero spell
(`AB_SPELL | AB_CHANNEL`, `SPELL_TARGET_POINT`). Waves heal friendlies in
`Area` while the Alchemist keeps channeling; movement or stun cancels remaining
waves through `S_SpellChannelActive`.

Ubertip: sprays `DataF` waves; each wave heals `DataA` to all friendly units in
an area. WorldEdit / Hive OE labels (`gainedHP; frequency; missiles;
maxGainedHP; buildDmgReduction; waves`) map DataA–F.

| Field | Stock L1/L2/L3 | AbilityMetaData / OE | Runtime use |
| --- | ---: | --- | --- |
| `DataA` | 40 / 55 / 70 | gainedHP | heal per unit per wave |
| `DataB` | 1 / 1 / 1 | frequency (seconds) | delay between waves |
| `DataC` | 6 / 6 / 6 | missiles | presentation; unresolved |
| `DataD` | 280 / 385 / 490 | maxGainedHP | per-wave shared heal budget |
| `DataE` | 1 / 1 / 1 | buildDmgReduction | unused (targs exclude structure) |
| `DataF` | 3 / 4 / 5 | waves (Nhs6, "Wave Count") | number of heal pulses |
| `Area` | 250 | — | blast radius |
| `BuffID` | `BNhs` | — | presentation; heal does not require it |
| `targs` | friend,self,ground,air,organic | — | living friendlies in area |
| `Dur` / `HeroDur` | 0 | — | unused; channel length is the wave schedule |

The first wave heals 0.79 s after EFFECT, then one more every `DataB` seconds for `DataF` waves. The channel ends
`DataB` + 0.48 s after the last heal, which is EFFECT + 1.27 s + `DataF` × `DataB`: 4.27 s for stock L1. Do **not**
treat `Dur` as channel life. Measured in 1.29.2 (issue #1385, `build/retail/hspray.j` and its variants). An Alchemist
ordered by script sprayed a paused Footman at 120 life. With `DataB` 1 the heals came at EFFECT + 0.79, 1.79 and
2.79 s and ENDCAST at 4.27 s. With `DataB` 2 (`-obj ANhs.Ncs2:1=2`) they came at 0.79, 2.79 and 4.79 s and ENDCAST at
7.27 s. With the Footman 700 away instead of 212, the times were the same, so the 0.79 s is no bottle flight.
`CLUSTER_WAVE_FIRST_MS` and `CLUSTER_WAVE_TAIL_MS` (`s_skills.h`) hold the two constants, which Cluster Rockets, the
parent class, shares ([Goblin Tinker](goblin-tinker.md#cluster-rockets)). Before, the engine
healed at EFFECT and ended the channel with the last heal (2 s after EFFECT). The bottles still fly at each heal; when
retail throws them is unmeasured. Test: `wc3_healing_spray_waves.*`.

The hero probe (`build/retail/heroprobe.py neutral`, round 18) showed a late CHANNEL natively, 1.9 s after the order.
That came from the round before: after Beastmaster's Stampede round the probe's Footman was created about 1000 away
from its spot, out of the 800 range, so the Alchemist walked first. Round 18 run alone starts at 0.10 s natively and
0.11 s in retail.

When `DataA * hit_count > DataD`, per-target heal scales down so the wave total
equals `DataD` (same shape as Blizzard / Cluster Rockets max damage per wave).

`DataC` missiles and `DataE` build factor are intentionally unimplemented until
a correct presentation or negative-heal path is wired.

## Data Flow

```text
AbilityData.slk (ANhs, TFT only)
  -> DataA/B/D/F, Area, targs, Cost, Rng
CAbilityHealingSpray + S_SpellChannelThinker
  -> healing_spray_think pulses while S_SpellChannelActive
S_SpellHeal
  -> friend/self organic units in Area (via S_SpellAllowsTarget)
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw ANhs
```

ROC prints `AbilityData: not found`; TFT prints the row above.

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.healing_spray*'
```

Focused tests use non-stock `DataA`/`DataB`/`DataD`/`DataF` so they cannot pass
on hardcoded retail constants. They cover first-wave heal, max-heal scaling,
second pulse via `G_RunEntities`, caster-move cancel, and enemy/mechanical miss.
