# Race-specific construction lifecycles

Part of [Building construction](../building-construction.md).

The spawned building now records an explicit construction strategy. Human remains Repair-driven and paused; Orc, Undead, Night Elf, and Naga buildings use the shared autonomous construction clock in `G_RunConstructionFrame()`. Orc Peons, non-Ancient Night Elf Wisps, and Naga Mur'gul builders are hidden/paused/invulnerable while inside construction. Undead Acolytes remain visible for the short summon-work window and are then released while the structure continues: 1.0 s in 1.29.2, where the Acolyte's order reads 0 exactly then (`site-cancel.j`, [#3273](https://github.com/saschb2b/open-work-work/issues/3273); it was Warsmash's 2.267 s here). Night Elf structures classified `ancient` consume their Wisp on successful completion. A cancel releases the Wisp and restores its authored Food Used, destruction kills it ([what dies and what comes out](spawned-construction-cancellation.md#what-dies-and-what-comes-out)).

The building owns temporary-worker state (`construction.worker` plus `spawn_time`) separately from Human `construction.primary_builder`. Completion, cancellation, combat death, and direct `G_FreeEdict()` all use the same worker-release path. Human Repair rejects active autonomous construction, so it cannot become a second construction clock. The per-player `instant build`/`warpten` cheat is checked only by this shared construction state before the normal Human paused-strategy gate, so every started standard-race structure completes through `G_CompleteConstruction()` on its next entity frame regardless of worker update order while preserving the ordinary worker-release, event, food, sound, and UI lifecycle. `AGbu` (including custom aliases whose base resolves to `AGbu`) selects explicit Naga worker-inside construction before race fallback. The older self-linked legacy Repair construction path remains for custom/unknown workers that do not expose a recognized build style. Its initial zero health is a construction state: the worker may repair it only while the building self-link is active, then it completes through `G_CompleteConstruction()`.

**Life at CONSTRUCT_START** ([#1762](https://github.com/saschb2b/open-work-work/issues/1762),
`tools/parity/probes/construct-life.j`). 1.29.2 runs `EVENT_PLAYER_UNIT_CONSTRUCT_START`'s triggers while the new
structure still has its full life: a Farm read 500 of 500, a Moon Well and a Burrow 600 of 600. A 0 s timer started in
that trigger read the start life (50, 60), so the start life is set right after the triggers, in the same frame.
Every race strategy sets the start life when it attaches the construction, so `build_publish_construct_start`
(`skills/s_build.c`) gives the site its full life, publishes the event, runs the triggers at once
(`G_RunEventsNow`) and puts the start life back unless they removed the site. Before, triggers read 10%. A trigger
that sets the life itself (`SetUnitState` or `SetWidgetLife` to 300) reads 300 back, and in 1.29.2 the start life
replaced it too: the 0 s timer read 60 for a Burrow and a Moon Well set to 300. The restore does the same. After the
start, retail raised a Farm's life every 0.05 s tick (+0.65) and the engine every 0.1 s (+1.3), the same rate.

See [Race Mechanics](../race-mechanics.md) for the clean-room comparison, state ownership, save/load requirements, and deferred race-specific economy/terrain mechanics.
