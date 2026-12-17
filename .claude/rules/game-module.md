---
paths:
  - "games/warcraft-3/game/**"
  - "games/warcraft-3/jass/**"
---

# The game module

## Where a source goes

Use the [domain layout](../../docs/games/warcraft-3/game-module-layout.md) for new sources. Before touching
a top-level game source, `git mv` just that file to its mapped domain in a separate move-only commit, then
fix doc paths and run `make lint-update`. Never grow g_local.h, m_unit.c, g_main.c, g_commands.c, g_save.c,
g_bot.c, g_metadata.c, g_building.c or g_fow.c. Put domain declarations and behavior in domain headers/sources.

## Abilities

- Scale for many units. [Each ability](../../docs/games/warcraft-3/ability-implementation.md#ability-owned-orders-and-persistent-behavior)
  owns orders, validation, transitions, animation, timers, interruption, inverse paths and cleanup.
  Move owns steering, stepping, routing and support height. Keep lifecycle and dispatch generic.
  Extend typed hooks in skills/s_*.c following s_raven.c and s_move.c. No spell-specific general updates.
- Flat `ability_t` rows hold classname, procedure, flags, target shape and optional orders. CAbility*
  functions use abilityProc_t. Pass abilityitem_t (actual rawcode and registry row) through typed
  abilityCall_t messages. Read data/profile by that rawcode. Handle local cases then directly delegate
  to the TFT parent procedure. No descriptor globals, runtime parents, inherited tables or bridges.
- AB_SPELL selects shared casting. Combine independent AB_CHANNEL, AB_TOGGLE and AB_AUTOCAST policies.
  Register concrete AbilityData IDs or implementation codes and necessary internal commands only.
  Rebuild runtime indices with the registry. `python3 tools/wc3_ability_class_audit.py --format=coverage`
  checks registration. Test behavior separately.

## Entity state and data tables

- [Pooled state](../../docs/games/warcraft-3/pooled-entity-state.md) uses prefix-free role types.
  Ability, producer, item and destructable records live in game-owned components with exact type IDs,
  one G_COMPONENTS row each and typed G_Get*/G_Add* calls. Movement/combat keep optional edict_t pointers,
  explicit G_AllocMovement-style allocation and direct access. Preserve scheduler and dispatch ownership.
  Assert required state during transitions. Classification may check absence. Reads never allocate or
  share a zero object. Release in G_FreeEdict, reset on map replacement and save pools after entities.
- Match PascalCase SLK/DBC names exactly across table, type, edict_t field and metadata (e.g. ItemData).

## Saves

- Serialize only the current layout. Reject mismatches with diagnostics. No migrations, aliases or legacy
  extensions. Bump for layout, callback identity or meaning changes even with unchanged size. Update
  rejection and round-trip tests.
- Audit every edict_t field change in g_local.h against session/g_save.c in the same diff. Raw records
  retain values. Fix up entity/client pointers via stable fields[] entries. Clear and rebuild process
  pointers. Register every think/stand/die in versioned save_cfunctions[]. Exercise WriteGame while live,
  ROC/TFT round-trips and applicable invalid references. A size check or G_RunEntities alone misses these.
- One save_version per PR (dev + 1 in native and browser g_save.c), one
  [save/load paragraph](../../docs/games/warcraft-3/save-load.md). If numbers collide renumber once during
  the conflict merge and retain both paragraphs.

## What the client is told

Read [engine](engine.md) before sending new data to the client. Send results, ask before widening state
and make unreliable datagrams self-healing. Author [in-game UI](ui.md) via svc_layout and svc_window.

## Tests

Start fixes with a new failing [in-engine test](testing.md). Find the
[subsystem doc](../../docs/games/warcraft-3/readme.md) by symbol or topic.
