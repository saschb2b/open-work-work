---
name: root-sweep
description: Trace a bug report or custom-map symptom down to its systemic root and sweep connected siblings, tables, and callers before fixing. Use whenever investigating a parity bug, custom-map discrepancy, or user playthrough report so hidden gaps beneath the tip of the iceberg are fixed or filed together.
---

# Root sweep (tip of the iceberg)

A player report names one visible symptom on one map, unit, shop, or button. Treat it as the tip of an
iceberg: before fixing the narrow case, ask **what general Warcraft III 1.29.2 contract failed here,
and what else shares the same broken assumption?**

Never patch around one custom map or one unit rawcode. Uncover the underlying mechanism, fix every
connected caller that shares that root, and file focused follow-ups for adjacent submerged ice.

## 1. Identify the real contract first

1. Map the reported symptom to the engine contract that should have satisfied it (object-data table
   override, target-mask parser, subgroup dispatch, command-card lifecycle, movement/pathing policy,
   death/decay transition, network/lobby teardown).
2. Read the local implementation and ask *why* it diverged — missing table row, RoC-only wiring,
   hardcoded stock rawcode, unguarded state transition, or an unmeasured `BZ_COMPAT_GUESS` / `TODO`.

## 2. Sweep the relevant axes

Batch quick read-only searches across the axes that apply to the bug:

- **Data & object-editor tables:** If one `war3map.w3*` field or SLK column failed, audit *every*
  sibling field in the same table/loader: RoC vs. TFT dual-table rows, case sensitivity, `TRIGSTR_`
  indirection, per-level lists, explicit empty/zero clears (`uhot=""`, `ubdg=0`) vs. unset defaults,
  and custom rawcodes vs. base codes (`G_AbilityCode`).
- **Sibling abilities, items, and commands:** Never fix only the named ability or building. Check
  every peer sharing the same base class, target filter, order handler, or command-card producer
  (e.g., Town Portal → Mass Teleport / Staffs / Dark Summoning; Stampede → all wave/line spells;
  Summoning Shrine → item shops, `Trains`, `Researches`, and building upgrades).
- **Hardcoded stock assumptions:** Search the subsystem for literal stock `class_id`, ability code,
  or race checks (`== MAKEFOURCC(...)`, `strcmp`, `RACE_*`) that break on custom copies, non-melee
  races (`creeps`, `naga`, `other`, `commoner`, `demon`), or abilities inside Spell Books (`Aspb`).
- **Lifecycle & state transitions:** Trace all boundaries around the entity or UI — spawn, preview,
  construction, cancel, upgrade, morph, death, decay, pause/stun, Fog of War snapshots, save/load,
  and command-card submenu / placement-mode preservation.
- **Multiplayer, subgroup, and edition symmetry:** Check host vs. guest, multi-selected subgroups
  and mixed busy/idle cards, shared control, socket/lobby teardown, and both Classic (ROC) and TFT.

## 3. Measure positive and negative controls in retail 1.29.2

When running `oww retail` / `oww parity`, bundle adjacent controls into the same probe so one run
establishes the exact boundary of the rule:

- The reported case + 2–3 sibling abilities/units/shops from the sweep.
- Custom `war3map.w3*` overrides (e.g. non-default rawcode, empty/zero override, `TRIGSTR_`).
- At least one **negative control** (a near-miss case that should stay blocked, silent, or
  unchanged) so the fix does not over-generalize.

## 4. Fix together vs. file cleanly

- **Fix in the same PR** every sibling that shares the same root cause, helper, or table and keeps
  the diff cohesive and well-tested.
- **File focused follow-up issues** for real submerged gaps discovered in *other* subsystems or
  needing their own design/measurement (proper labels, `priority:high|medium|low`, `needs-measurement`
  if unverified, exact file/line pointers). Never leave discovered gaps silent.
- **Record durable findings** once in the subsystem doc and link the reproducer/probe so later work
  builds on measured 1.29.2 rules.
