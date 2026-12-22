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

What the player is asked for, and when, is in [Payment](#payment). The `wc3_build_all` override suppresses the cost of **power building** only; it does not make ordinary completed-target Repair free.

## Payment

Measured in 1.29.2 with `tools/parity/probes/repair-cost.j` (orders and payments, on an empty map) and
`tools/parity/probes/input-repair-cost.j` (clicks), for #3322. `games/warcraft-3/game/skills/s_repair_cost.c` holds the
rules, `games/warcraft-3/game/tests/t_repair_cost.c` pins them.

**The order.** A repair order wants one of every resource the repair costs: a gold and a lumber for a Farm, a Siege
Engine or a Moon Well, a gold alone for a Lumber Mill (120 gold, no lumber), nothing for a Forest Troll Hut. It does not
matter how much will be needed: 1 gold and 1 lumber start a Draenei Haven at 31 gold a second. Without them the order
answers false, sends no event and leaves the worker at what it was doing. This holds for `repair`, `renew` and
`restoration` alike. Auto Repair gives itself no order then. A right-click is accepted and walks up to the building, as
on a building without damage. A click with the Repair cursor says `Nogold` ("Not enough gold."), or `Nolumber` when only
the lumber is missing, once for all the selected workers, and the cursor stays. `RepairHPmaxed` comes before both.

**The work.** The price is paid in advance, one gold or lumber at a time. The first of each is taken as the work begins,
inside the order's call for a worker in range, and the next one each time a whole one is owed at the rates above: a Farm
takes a gold every 1.875 s and a lumber every 7.5 s. Each worker at a finished target has a meter of its own.

**The end.** Two moments ask whether the player still has one of everything the repair costs:

- a payment falls due, of either resource; if one is missing, neither is taken;
- a full second has passed since a resource's last payment.

If not, the worker stops with order 0 and no message. A Farm on 1 gold and 1 lumber is worked on for 1.0 s, on 3 and 3 for
4.0 s: the last gold goes at 3.75 s, and the lumber paid at 0 s asks at its fourth second. A Castle takes 2.1 gold and
1.2 lumber a second, so none of its payments is a second old and only they ask: on 3 and 3 it stops at 1.45 s. A worker
whose player spends the money while it walks arrives and stops without having worked.

Only the same two moments see that the target is whole, less than one hit point missing included
([#3274](https://github.com/saschb2b/open-work-work/issues/3274), `work-spell-events.j`, `worker-ends.j`). A Farm 15
short, mended in 1.58 s, ends the work with its second gold at 1.89 s, and a Farm a script healed after 0.3 s ends it a
full second after the first payment. A repair that costs nothing ends with the last of the damage. A helper at a
building site stops as the building is done. Ours ended all of them at once. `workCast_t.finished` marks a repair whose
target was no site as it began, `S_RepairPay` answers `REPAIR_WHOLE`.

Ours took the order from a player with nothing, charged after the work it was for and named no missing resource.

**At a building site** see [power building](human-power-building.md).

## Range and targets

Repair range comes from ability `Rng`. Buildings retain footprint-aware contact through `CM_DistanceToPathingFootprint()` when authored pathing exists, with the legacy collision-circle distance as a no-footprint fallback. Repairable mobile mechanical units instead remain a live entity `goalentity`, use collision-edge range, and can therefore be followed while moving. Repair `DataE` is added to `Rng` only when the target's authored movement type is `float`, matching Warsmash's naval-range rule. When in range, the worker uses `stand work`. Leaving Repair through another order or death releases its Repair state and any primary-builder ownership.

Smart/right-click tries Repair on an otherwise non-enemy target before falling back to Move. A full-health target declines Smart Repair silently. Explicit Repair emits the stock `RepairHPmaxed` command error (`Target is not damaged.` with standard English data) for a completed full-health target and rejects standard Repair on construction.

Repair also participates in the generic autocast hooks documented in [autocast.md](../autocast.md). Right-clicking the Repair command button sends the secondary `autocast <rawcode>` command while left click remains ordinary target selection. `Arep`, `Aren`, and `Arst` share the persisted `AI_AUTOCAST_REPAIR` toggle. During an automatic acquisition opportunity, Repair scans the worker's `runtime.acquisition_range`, chooses the **nearest** target accepted by the same Repair validation used by an explicit order, then submits the normal `repair` entity order. The existing Repair behavior therefore remains authoritative for movement into `Rng`, building-footprint or mobile-unit collision contact, costs, work animation, construction contribution, interruption, and completion. Completing one target does not disable Auto Repair; a later idle/default stand acquisition pass may choose another damaged structure or mechanical unit. Repair cancellation clears `goalentity` only when it still names the Repair-owned target: Stop/stand therefore retires the old target, while a replacement Move/Attack goal installed before the behavior switch is preserved.

Explicit Repair target selection now submits through `G_IssueUnitTargetOrder("repair", ...)`, so Shift-queued Repair uses the ordinary per-unit FIFO and target `spawn_time` revalidation rather than a Repair-specific queue.

Repair now evaluates the high-confidence subset of WC3 `Targets Allowed` needed by the stock Repair family instead of hard-coding owned buildings. Sparse/custom rows with no `targs` retain the legacy building-only fallback. With authored targets, structures require `structure`; non-buildings require the `mechanical` unit classification **and** the `mechanical` target token; mobile units honor authored `ground`/`air`; `ancient` / `nonancient` constrain the unit classification; and `friend` / `allies` permits the owner or passive allies through the normal alliance helper. Allied completed targets can be repaired, but Human power building remains owner-only and an allied Repair attempt cannot take over or clear another player's `primary_builder`. Repair deliberately does **not** route this through `S_SpellAllowsTarget()` because that helper models a smaller spell-oriented subset and cannot express Repair's overlapping physical/classification groups safely. Destructibles and the rest of the general target-mask surface remain separate gaps.
