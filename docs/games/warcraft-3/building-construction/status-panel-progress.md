# Status-panel progress transport

Part of [Building construction](../building-construction.md).

The selected building's `SimpleBuildTimeIndicator` is driven by the client-side
`FT_BUILDQUEUE` updater, not by the FDF panel shell alone. The server's
`UI_WriteBuildQueue()` therefore always emits one `FT_BUILDQUEUE` payload for
an active construction, an in-place structure upgrade, or ordinary training.
That payload references the serialized build-timer frame and carries the
active item's `starttime`/`endtime`; `client/cl_scrn.c` converts the elapsed
time into the bar value each frame.

Construction and in-place upgrades hide the authored waiting-queue backdrop
and repeated queue slots, but this is only a presentation choice. Suppressing
the entire `FT_BUILDQUEUE` frame also suppresses the progress update and makes
the status-panel bar disappear. The regression is covered by
`wc3_building.construction_and_upgrade_keep_progress_queue_transport`:

```sh
build/bin/openwarcraft3-tests -data build/tests +dedicated 1 \
  +test 'wc3_building.construction_and_upgrade_keep_progress_queue_transport'
```

The info-panel cache treats the queue sentinel as serialized-state cache, not
as proof that the layer can never change. Invalidating a selected building
marks that sentinel dirty, and the next refresh rebuilds the panel when
construction or an in-place upgrade starts or changes state. This keeps the
selected building's status panel present without reserializing it on every
timer tick. The transition coverage is
`wc3_building.selected_building_rebuilds_info_panel_for_construction_and_upgrade`.

The server must also deliver the serialized layer only to the network client
whose exact player edict was passed to `PF_Unicast()`. AI/player slots have
edicts but no network connection. Falling back from such an edict to the sole
connected client caused an AI's empty info-panel layer to clear the human
player's selected-building panel. `SV_ClientForEntityRecipient()` retains its
player-owner fallback for gameplay messages such as owner-only sounds; only
the unicast UI path requires exact edict ownership. The regression is covered
by `server_net.edict_recipient_rejects_unowned_edict`.

Technology/count changes mark the owner's command card dirty instead of pushing UI from inside arbitrary JASS/entity callbacks. `G_UpdateClientCommandCards()` consumes that flag after entity simulation, while the initial `G_ClientBegin()` command-card write clears any dirty state accumulated by W3I or map-init JASS before the game HUD is shown. Build/skill submenus retain a refresh callback so a tech update rebuilds the current submenu rather than forcing the main card; active location/entity targeting defers the refresh until that input mode is resolved so cursor state is not stranded. Runtime spawns, ownership changes, removals, deaths, construction start/completion, and training completion invalidate affected command cards. The same invalidation reaches connected shared-control viewers whose selected unit belongs to the changed owner; those viewers also evaluate build state against the owner's resources and technology.

## Custom object icons across queues and unit panels

Measured in Warcraft III 1.29.2 (`#2770`) with `maptool -objects` maps defining custom `war3map.w3u` units/buildings/heroes (`uico`), `uico` overrides on stock units, and custom `war3map.w3q` upgrades (`gar1` per level):

- Training queues (active and waiting slots), construction queues, in-place upgrade queues, Hero revival queues, cargo transport panels, multiselect tiles, Hero shortcut portraits, and tournament/score portraits all display the unit's authored `UnitProfile_t.art` (`uico`, resolving `war3map.wts` `TRIGSTR_` references and falling back to stock profile text) via the shared `G_UnitArtPath()` helper (`hud/hud_unit.c`, `hud/hud_unit_art.h`).
- Previously `G_GetBuildQueue()` and the cargo panel in `hud_infopanel.c` queried `FindConfigValue(..., "Art")` directly, which left custom `w3u` icons blank and ignored `uico` overrides on stock units.
- Research queues continue to resolve per-level `war3map.w3q` `gar1` entries through `G_BuildCommandButton()` and `G_MapUpgradeText()`.

## Construction progress bar and life rules (measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`#2785`) across Human (`h000`), Orc (`o000`/`o001`), Undead (`u000`), Night Elf (`e000`), Naga (`n000`), and Tiny Great Hall (`tgrh`) with `ubld=10`, `uhpm=1000`, and `uhpr=200` / `uhrt=always`:

- **Progress bar is strictly timer-driven:** For every construction strategy (Human, Orc, Undead, Night Elf, Naga, Tiny), the `Constructing` bar reports `site->progress / duration` regardless of HP. Setting an Orc Burrow to `1000/1000` HP at `t=2.0 s` left the bar at ~45% at `t=5.2 s` and finished at `dt=10.00 s`; dealing `300` damage at `t=5.0 s` left the bar at ~55% at `t=5.5 s`. Previously non-Human strategies reported `health.value / health.max_value` in `G_GetBuildQueue()`, causing bars to start at 10%, finish early, or desync from worker release.
- **No HP regeneration during construction:** All five races with `uhpr=200` and `uhrt=always` gained strictly `+90.0 HP/s` (`(max - start) / buildTime`) and zero regeneration while constructing; `G_HealthRegenRate()` (`core/g_phys.c`) now skips entities with an active `construction_t`.
- **Damaged buildings keep construction damage on completion:** A 1000-HP Burrow damaged by `300` at `t=5.0 s` finished at `dt=10.00 s` with `700.0/1000` HP. `G_CompleteConstruction()` only fills life to `max_value` when `site->damage == 0`.
- **`UnitSetConstructionProgress(u, pct)` updates both timer and life:** Calling `25`, `50` (including after damage to `131.4` HP), and `75` on a 1000-HP Burrow immediately set life to `350.0`, `600.0`, and `850.0` (`min(max, start_hp + fraction * max_hp)`) and shifted completion to `(1 - fraction) * buildTime` later (`dt = 8.99 s`, `6.31 s`/`6.46 s`, `3.99 s`). `G_SetConstructionProgress()` now applies that formula and invalidates the info panel.
- **Pause and `FT_BUILDQUEUE` completion clamping:** Pausing a constructing/upgrading building (`PauseUnit`, `BlzPauseUnitEx`, `Freezing Breath`) freezes progress, sets `UI_BUILDQUEUE_ITEM_PAUSED`, and invalidates the info panel (`m_unit.c`, `api_reforged_helpers.h`). On the client, `SCR_LayoutUpdateBuildQueue()` (`client/cl_scrn.c`) clamps `buildtimer->value` to `1.0` on the final item once `cl.time >= endtime` instead of leaving a freshly decoded bar at `0.0`, and `SCR_LayoutDrawBuildQueue()` treats a paused head slot as active so waiting queue icons stay visible.

- **The bar runs at the site's own speed:** The client moves the bar on by itself between two layouts, so `G_ConstructionQueueProgress()` sends a Human site with `duration / site->speed`, and `site_speed()` (`skills/s_repair_site.c`) has the panel sent again when a builder or a helper comes or leaves. With one worker's speed the bar fell behind a site with helpers. Such a site can also be further on than the game is old. Its `starttime` lies before time 0 then and wraps, and the client counts across that (`CL_AgeAt`). Sent as a bar that begins now it was empty, for up to the first half minute of a game.

Regression coverage: `wc3_queue_icons.*`, `wc3_construction_progress.*` (`games/warcraft-3/game/tests/t_queue_icons_and_construction_progress.c`), `wc3_site_bar.*` (`games/warcraft-3/game/tests/t_site_bar.c`), and `client_screen.buildqueue_*` (`games/warcraft-3/tests/test_client_layer_buildqueue.c`).
