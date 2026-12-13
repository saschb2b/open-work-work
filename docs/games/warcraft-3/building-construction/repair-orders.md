# Repair orders

Part of [Building construction](../building-construction.md).

`Arep`, `Aren`, and `Arst` all have a real entity-target Repair command. The exact ability rawcode is retained on the worker's Repair state so custom aliases and the three base Repair definitions read their own `AbilityData` row; Repair data is not kept in shared globals.

For completed Repair targets (structures and authored mechanical units), total repair duration scales by `DataB` (`Repair Time Ratio`, 1.5 in stock rows):

```text
total_time = repair_time * DataB
HP/sec = max_life / total_time

gold/sec = (goldRep * DataA) / total_time
lumber/sec = (lumberRep * DataA) / total_time
```

`repair_time` is `UnitBalance.reptm` when populated. Current ROC/test rows can leave that field at zero, so the implementation has a documented compatibility TODO that retains the previous `buildTime` duration for those rows until normalized unit-data import always exposes authoritative repair time.

Gold and lumber use per-worker floating-point accumulators; only whole accumulated resources are deducted. Affordability is checked before the corresponding HP/progress update. The `wc3_build_all` override continues to suppress incremental **power-build** cost only; it does not make ordinary completed-target Repair free.

Repair range comes from ability `Rng`. Buildings retain footprint-aware contact through `CM_DistanceToPathingFootprint()` when authored pathing exists, with the legacy collision-circle distance as a no-footprint fallback. Repairable mobile mechanical units instead remain a live entity `goalentity`, use collision-edge range, and can therefore be followed while moving. Repair `DataE` is added to `Rng` only when the target's authored movement type is `float`, matching Warsmash's naval-range rule. When in range, the worker uses `stand work`. Leaving Repair through another order or death releases its Repair state and any primary-builder ownership.

Smart/right-click tries Repair on an otherwise non-enemy target before falling back to Move. A full-health target declines Smart Repair silently. Explicit Repair emits the stock `RepairHPmaxed` command error (`Target is not damaged.` with standard English data) for a completed full-health target and rejects standard Repair on construction.

Repair also participates in the generic autocast hooks documented in [autocast.md](../autocast.md). Right-clicking the Repair command button sends the secondary `autocast <rawcode>` command while left click remains ordinary target selection. `Arep`, `Aren`, and `Arst` share the persisted `AI_AUTOCAST_REPAIR` toggle. During an automatic acquisition opportunity, Repair scans the worker's `runtime.acquisition_range`, chooses the **nearest** target accepted by the same Repair validation used by an explicit order, then submits the normal `repair` entity order. The existing Repair behavior therefore remains authoritative for movement into `Rng`, building-footprint or mobile-unit collision contact, costs, work animation, construction contribution, interruption, and completion. Completing one target does not disable Auto Repair; a later idle/default stand acquisition pass may choose another damaged structure or mechanical unit. Repair cancellation clears `goalentity` only when it still names the Repair-owned target: Stop/stand therefore retires the old target, while a replacement Move/Attack goal installed before the behavior switch is preserved.

Explicit Repair target selection now submits through `G_IssueUnitTargetOrder("repair", ...)`, so Shift-queued Repair uses the ordinary per-unit FIFO and target `spawn_time` revalidation rather than a Repair-specific queue.

Repair now evaluates the high-confidence subset of WC3 `Targets Allowed` needed by the stock Repair family instead of hard-coding owned buildings. Sparse/custom rows with no `targs` retain the legacy building-only fallback. With authored targets, structures require `structure`; non-buildings require the `mechanical` unit classification **and** the `mechanical` target token; mobile units honor authored `ground`/`air`; `ancient` / `nonancient` constrain the unit classification; and `friend` / `allies` permits the owner or passive allies through the normal alliance helper. Allied completed targets can be repaired, but Human power building remains owner-only and an allied Repair attempt cannot take over or clear another player's `primary_builder`. Repair deliberately does **not** route this through `S_SpellAllowsTarget()` because that helper models a smaller spell-oriented subset and cannot express Repair's overlapping physical/classification groups safely. Destructibles and the rest of the general target-mask surface remain separate gaps.
