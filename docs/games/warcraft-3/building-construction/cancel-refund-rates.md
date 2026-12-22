# Cancel refund rates

Part of [Building construction](../building-construction.md).

Every player cancel refunds through one function, `G_CancelRefund(key, stock, paid)` in `g_building.c`: the Misc rate named by `key` times what was charged, rounded down per resource (a 0.0001 epsilon keeps a decimal rate such as 0.29 from losing one resource to binary rounding). A map's `war3mapMisc.txt` lands in the same `[Misc]` table, so it overrides each key; data without the key gets the stock rate (`BZ_HARDCODED_DATA_FALLBACK`). The keys are 1.29.2's `Units\MiscGame.txt` "// refund rates" block; their World Editor labels are `WESTRING_MISCVAL_RR*`, "Cancel Refund Factor - ...":

| Key | 1.29.2 | Comment in the file | Applied in |
| --- | --- | --- | --- |
| `ConstructionRefundRate` | 0.75 | for cancelled construction | `G_CancelStructureConstruction` |
| `TrainRefundRate` | 1.0 | currently applied regardless of location in queue | `S_TrainingRefund` (`skills/s_train_refund.c`), every queue slot |
| `ResearchRefundRate` | 1.0 | for cancelled research of spells or unit improvements | `RefundResearchCost` |
| `ReviveRefundRate` | 1.0 | for cancelled hero revival | `RefundHeroRevive` |
| `UpgradeRefundRate` | 0.75 | for a cancelled structure upgrade | `G_StopBuildingUpgrade` |

A hero bought with a hero token gives the token back, not a share of it. Before these were read, the engine used constants equal to the stock rates, so only a map that changes one played differently. Tests: `wc3_refund_rates.*` (`t_refund_rates.c`).

When a player cancels training paid in gold or lumber, the train-cancel callbacks see the purse before the refund. The cancelled
entry has already left the queue, so issuing another Cancel inside the callback cannot refund it again. The refund
adds to the balance left by the callbacks. In `econ-production.j` the Rifleman callback reads 18770 gold and 19635
lumber, and the next sample adds 205 gold and 30 lumber. The Keep's upgrade-cancel callback reads the refunded purse.

`ConstructionDamageRefundPenalty=1` (a `bool` in `Units\MiscMetaData.slk`, "Gameplay - Construction Damage Refund Penalty") makes a damaged site refund less. The data gives no formula; 1.29.2 measures it (`tools/parity/probes/construct-refund.j`, Barracks of 160 gold, 60 lumber and 1500 life, Altars of 180, 50 and 900):

`refund = floor(paid * ConstructionRefundRate * (1 - float(damage / max life)))`

| Site | Damage | Refund |
| --- | ---: | --- |
| Barracks | none, or its life set to half by `SetWidgetLife` | 120 gold, 45 lumber |
| Barracks | 150 | 107, 40 |
| Barracks | 300, or two hits of 150, or 300 then its life set back | 95, 35 |
| Barracks | 750 | 60, 22 |
| Barracks | 900 | 47, 17 |
| Barracks | 100 at 10 s, cancelled at 47 s | 111, 41 |
| Altar | 175 | 108, 30 |
| any, map key at 0 | any | 120, 45 (Altar 135, 37) |

- **Damage is what the site lost to damage while it was built** (`construction_t.damage`, added in `T_DamageInternal` through `G_ConstructionDamaged`). Healing does not give it back and life a script takes does not count; the life the site gains by building does not matter.
- **The share is a single-precision division and the product is rounded down once**, in `construction_refund` (`units/construction_cancel.c`): 300 of 1500 is `0.200000003`, so 120 * 0.79999999 = 95, not the exact 96, and the Altar's 37.5 lumber becomes 30, not 37 first and then 29. Without damage the refund goes through `G_CancelRefund` as before (with its epsilon).
- **A map's `war3mapMisc.txt`** sets the key: 0 refunds as if undamaged. The penalty scales whatever `ConstructionRefundRate` the map sets.

Tests: `wc3_construction_damage_refund.*` (`t_construction_damage_refund.c`).
