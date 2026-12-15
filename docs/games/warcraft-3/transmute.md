# Transmute

## Contract

`ANtm` is TFT-only `CAbilityTransmute` (parent `AAsm`). ROC `AbilityData.slk`
has no row. Unit-target hero ultimate (`AB_SPELL`, `SPELL_TARGET_UNIT`).
On missile impact it kills the target and credits gold equal to `goldCost * DataA` (stock 0.8).
Custom definitions without missile art resolve at EFFECT.

Ubertip: cannot be used on Heroes, or creeps above level `DataC`. WorldEdit /
Hive OE labels (`goldCostFactor; lumberCostFactor; maxCreepLv; allowBounty`)
map DataA–D.

| Field | Stock TFT | AbilityMetaData / OE | Runtime use |
| --- | ---: | --- | --- |
| `DataA` | 0.8 | goldCostFactor | `floor(UnitBalance.goldCost * DataA)` gold |
| `DataB` | 0 | lumberCostFactor | lumber credit when non-zero |
| `DataC` | 5 | maxCreepLv | reject when `UnitBalance.level > DataC` |
| `DataD` | 1 | allowBounty | authored; normal death bounty now exists, but DataD-specific suppression remains unimplemented |
| `BuffID` | `BNtm` | — | impact presentation |
| `targs` | air,ground,enemy,neutral,nonhero | — | living enemy/neutral non-heroes |
| `Cost` / `Cool` / `Rng` | 150 / 45 / 650 | — | mana, cooldown, range |

Gold income goes through `G_CreditResourceIncome` so Low/High Upkeep applies
(same as Liquipedia). Critters with `goldCost=0` yield no gold.

`nonhero` is not enforced by `S_SpellAllowsTarget`; `A_VALIDATE` rejects heroes
explicitly (same pattern as Possession / Charm). Allies fail `targs` enemy/
neutral. Over-level creeps fail `DataC`.

In retail 1.29.2 an ordinary and a spell-immune Footman at the same distance both took the cast (EFFECT at
0.900 s, death at 1.260 s in the matched probe). Inside their death callbacks, both were dead with
`IsUnitHidden` false. The next 0.010 s poll read both as hidden, with the original owner and type intact.
Open Work Work resolves those impacts at 1.300 s in this probe (#1822). In `transmute_resolve`,
`unit_die` queues the death triggers. Run them with `G_RunEventsNow` before setting `RF_HIDDEN` so
drop scripts can still inspect the visible victim. Recheck the serial, death and removal state after
the callbacks because a script can remove the unit or replace it.

Summoned / Resistant Skin counters from wiki are not in AbilityData targs and
are left unresolved unless a later brief proves them.

## Data Flow

```text
AbilityData.slk (ANtm, TFT only)
  -> DataA/B/C, targs, Cost, Cool, Rng
CAbilityTransmute A_VALIDATE
  -> alive, non-hero, enemy|neutral, level <= DataC
CAbilityTransmute A_EXECUTE
  -> G_CreditResourceIncome(goldCost * DataA [, lumber])
  -> G_SetHealth(0) + die
```

## Diagnostic Workflow

```sh
build/bin/ability_audit -data 'data/Warcraft III' -raw ANtm
```

ROC prints `AbilityData: not found`; TFT prints the row above.

## Verification

```sh
make test-wc3-engine WC3_PATTERN='wc3_spell.transmute*'
```

Focused tests use non-stock `DataA=0.5` / `DataC=3` / `goldCost=200` so they
cannot pass on hardcoded retail constants. They cover gold credit, kill, hero /
over-level / ally rejects without mana spend, and lumber when DataB is set.
