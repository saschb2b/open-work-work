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
| `DataD` | 1 | allowBounty | above 0 the target's bounty is paid, [twice](#gold-and-bounty) |
| `BuffID` | `BNtm` | — | impact presentation |
| `targs` | air,ground,enemy,neutral,nonhero | — | living enemy/neutral non-heroes |
| `Cost` / `Cool` / `Rng` | 150 / 45 / 650 | — | mana, cooldown, range |

Critters with `goldCost=0` yield no gold.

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

## Gold And Bounty

Measured in 1.29.2 with `tools/parity/probes/upkeep-gains.j` and `insane-income.j` (#2139): the gold pays
[upkeep](food-and-upkeep.md#what-upkeep-takes) and does not count as mined. The bounty comes twice. Four Gnolls of the
creeps (84 gold, bounty 4 to 6) gave 93, 94, 94 and 96 at No Upkeep, three gave 66, 66 and 68 at Low Upkeep, and one of
a player that gives no bounty 59.

The [floating texts](resource-gain-text.md#which-number-it-shows) say which bounty is whose: `+89` and `+6` over a creep's
Gnoll that gave 95. The first is Transmute's own gold with a bounty in it, the second the ordinary bounty of the death.
Another player's Gnoll at Low Upkeep showed `+84` and gave 59, so the text is the amount before upkeep. Ours paid one
bounty, at the death, and showed what upkeep left.

## Data Flow

```text
AbilityData.slk (ANtm, TFT only)
  -> DataA/B/C, targs, Cost, Cool, Rng
CAbilityTransmute A_VALIDATE
  -> alive, non-hero, enemy|neutral, level <= DataC
CAbilityTransmute A_EXECUTE
  -> goldCost * DataA [, lumberCost * DataB], plus G_KillBounty's roll if DataD > 0
  -> G_CreditTaxedGain + G_BountyGainEvent
  -> G_SetHealth(0) + die, which pays a second bounty (G_AwardKillBounty) if DataD > 0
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
over-level / ally rejects without mana spend, lumber when DataB is set, and
upkeep, both bounties and their texts.
