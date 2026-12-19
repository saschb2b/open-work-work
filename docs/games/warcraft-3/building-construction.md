# Warcraft III Building Construction

Construction is server-authoritative: `games/warcraft-3/game/units/g_building.c` owns the shared technology/requirement
checks, building resource availability, the structure-upgrade lifecycle and placement validation. Each topic has a
page of its own in the `building-construction/` folder; a new construction feature adds a
page there and a row here.

| Page | What it covers |
|---|---|
| [Build menu, training and technology availability](building-construction/build-menu.md) | The contract, `Builds` / `Trains` / `Upgrade` authority, `wc3_build_all`, button cells, tech maxima, training queues |
| [In-place structure upgrades](building-construction/structure-upgrades.md) | `uupt` upgrades such as Town Hall -> Keep, unit-to-unit upgrades, upgrade cancellation, occupant displacement |
| [Cancel refund rates](building-construction/cancel-refund-rates.md) | `G_CancelRefund`, the Misc refund keys, `ConstructionDamageRefundPenalty` measured in 1.29.2 |
| [Status-panel progress transport](building-construction/status-panel-progress.md) | `FT_BUILDQUEUE`, the build-timer bar, info-panel invalidation, command-card dirty flags |
| [Melee visibility versus campaign restrictions](building-construction/melee-visibility.md) | Hidden versus disabled buttons, transitive requirement counting, `DIS` button art |
| [Paying for a building](building-construction/build-cost-at-order.md) | The cost taken at the order, `unitOrders_t.build_paid`, refunds before the site starts, measured in 1.29.2 |
| [Placement](building-construction/placement.md) | Grid snapping, `G_EvaluateBuildPlacement` checks, Construction Site Indicators, arrival-time revalidation |
| [Unbuildable footprint texels](building-construction/unbuildable-footprint-texels.md) | The blue pathing channel and the 64-unit ring around halls, measured in 1.29.2 |
| [Clearing the site](building-construction/site-clearing.md) | Own units leave the place as the order is given and take their orders up again, measured in 1.29.2 |
| [JASS construction orders](building-construction/jass-construction-orders.md) | `IssueBuildOrderById`, building rawcodes as point orders, construct-finish events |
| [Placement cancellation and Shift chaining](building-construction/placement-cancellation.md) | Placement-mode teardown, Shift-queued sites and their indicators |
| [Placement grid preview](building-construction/placement-grid-preview.md) | The green/red per-cell plan under the ghost, the cursor's preview bits |
| [Spawned construction cancellation](building-construction/spawned-construction-cancellation.md) | `CmdCancelBuild`, the cancel lifecycle and refund, order 851976, footprint teardown |
| [Race-specific construction lifecycles](building-construction/race-lifecycles.md) | Human, Orc, Undead, Night Elf and Naga construction strategies |
| [Human construction and power building](building-construction/human-power-building.md) | Paused Human construction, the primary builder, `Arep` power building, construction HP |
| [Repair orders](building-construction/repair-orders.md) | Repair time and cost, range, Smart and Auto Repair, Repair target rules |
| [Known gaps](building-construction/known-gaps.md) | What construction and Repair still lack |
| [Verification](building-construction/verification.md) | Focused tests, runtime checks, campaign construction diagnostics |
| [Command-button active highlight](building-construction/command-button-highlight.md) | The ability sentinel `255` and the command-card glow |

## See Also

- [Shift Order Queue](order-queue.md) — Shift placement chaining, queued construction payloads, final-Shift release, and FIFO execution rules.
- [Building Damage Rendering](building-damage-rendering.md) — health-driven fire overlays are renderer presentation; construction Birth suppresses them even though construction starts at low HP.
- [Pathfinding](pathfinding.md) — static footprint baking and dynamic-unit obstacle handling used by construction placement and teardown.
- [Race Mechanics](race-mechanics.md) — Human/Orc/Undead/Night Elf construction state machines and remaining racial mechanic gaps.
- [Save / Load](save-load.md) — raw `edict_t` scalar persistence and `F_EDICT` fixups for `construction.primary_builder` and `construction.worker`.
