---
paths:
  - "games/warcraft-3/game/**"
  - "games/warcraft-3/jass/**"
---

# The game module

For `games/warcraft-3/game/` (`game.dll`: units, abilities, AI, campaign, saves) and the JASS VM. The subsystem
docs are indexed in [docs/games/warcraft-3/readme.md](../../docs/games/warcraft-3/readme.md).

- This is a **real-time strategy game** (RTS), so game logic should account for unit management, pathfinding, resource gathering, building construction, and large numbers of entities — adapted from the Quake 2/3 entity/server model where applicable.

## Where a source goes

The module is moving into domain folders (`core/`, `units/`, `ai/`, `world/`, `script/`, `audio/`, `player/`,
`session/`) by the [layout map](../../docs/games/warcraft-3/game-module-layout.md); `make lint` (game-layout) holds it.

- **A new source goes into its domain folder**, never the top level of `game/`.
- **Changing a top-level source moves it first**: `git mv` into the folder its row names, in a commit that changes
  nothing else, then fix the doc paths and `make lint-update`. Never move a file your change does not touch.
- **Hubs grow no further** (`g_local.h`, `m_unit.c`, `g_main.c`, `g_commands.c`, `g_save.c`, `g_bot.c`,
  `g_metadata.c`, `g_building.c`, `g_fow.c`): new behaviour goes into a new source in its domain folder, and a new
  declaration for one domain into a header there, not into `g_local.h`.

## Abilities

- **Split gameplay behaviors into their owning abilities.** An ability owns its orders, validation, state transitions, animation moves, timers, interruption/inverse paths, and cleanup. Movement is an ability too: reusable steering, stepping, routing, and support-height behavior belong to Move. Keep `g_monster.c`, `m_unit.c`, `g_ai.c`, and equivalent general-purpose machinery focused on lifecycle, dispatch, and shared mechanisms; do not grow them with individual ability rules or direct spell-specific update calls. Reuse or extend generic function-table hooks so the implementation stays in `skills/s_*.c`, following `s_raven.c` and `s_move.c`. Existing misplaced behavior is precedent to refactor, not a pattern to copy. See [ability ownership](../../docs/games/warcraft-3/ability-implementation.md#ability-owned-orders-and-persistent-behavior).
- **Flat ability procedures.** Keep classname, procedure, behavior flags, target shape and optional order names directly in each `ability_t` registry row. `CAbility*` names are functions using `abilityProc_t`, not descriptor globals. Pass `abilityitem_t` (actual rawcode plus registry row) through typed `abilityCall_t` messages and read authored data/profile text by that rawcode. A concrete procedure handles its own switch cases and delegates unhandled messages by directly calling its TFT parent procedure, as a Win32 window procedure calls its default procedure; do not add runtime parents, inherited callback tables, descriptor objects, or compatibility bridges. `AB_SPELL` selects the shared cast processor; combine independent policies such as `AB_CHANNEL`, `AB_TOGGLE`, and `AB_AUTOCAST`. Register concrete AbilityData row IDs or implementation codes and necessary internal commands; never register abstract retail classes. Runtime indices are rebuilt with the registry. Run `python3 tools/wc3_ability_class_audit.py --format=coverage` to audit registration against the TFT registry; registration alone does not prove implemented behavior.

## Entity state and data tables

- **Pooled edict lifecycle state uses prefix-free role types**, such as `ancientRoot_t` and `goldMine_t`. Ability-, producer-, item- and destructable-owned records (Way Gate through Item; see the owner table in the pooled-state doc) use the game-owned `components` list with exact type IDs, one `G_COMPONENTS` table row each, typed getters such as `G_GetAncientRoot` and explicit typed `G_Add*` entries such as `G_AddAncientRoot`; the per-unit movement/combat records still use optional pointers on `edict_t`, explicit PascalCase allocation such as `G_AllocMovement`, and direct member access; retain existing ability procedure dispatch and scheduler ownership. Assert state required by an owned transition; classification may check an absent pointer. Reads never allocate or return a shared zero object. Release records from `G_FreeEdict`, reset ownership at map replacement, and persist all pools after entity records. See [pooled entity state](../../docs/games/warcraft-3/pooled-entity-state.md).
- **Table-to-Edict convention:** `edict_t` table pointer fields must match the exact SLK/DBC table name in PascalCase (e.g. `edict->ItemData`, `edict->UnitProfile`, `edict->UnitBalance`). Do not use lowerCamelCase aliases (`itemData`, `profile`). This enforces convention-over-configuration between table names, struct types (`ItemData_t`), `edict_t` fields (`ItemData`), and metadata macro entries (`M("iabi", ItemData, abilList, BZ_FIELD_CSTR)`).

## Saves

- **Do not preserve save compatibility.** Saves must match the current format version and serialized layout; reject mismatches with a diagnostic. Bump the save version when a layout, callback identity, or serialized meaning changes, even if the byte size stays the same. Do not add migrations, legacy layouts, compatibility aliases, frozen projections, or optional extensions to keep older saves loading. Store current state through the normal serializer and update rejection and round-trip tests.
- **Audit every WC3 `edict_t` field and C callback against save/load.** Any field added, removed, moved, or retyped in `games/warcraft-3/game/g_local.h` must update the persistence contract in `games/warcraft-3/game/session/g_save.c` in the same change. Plain value fields are retained by the raw `edict_t` record; entity/client pointers must use a stable `fields[]` fixup, and process-owned pointers must be cleared and rebuilt explicitly. Roster every new `think`/`stand`/`die` in the versioned `save_cfunctions[]` table and add a round-trip while that pointer is live; advancing the thinker with `G_RunEntities` does not prove `WriteGame`. Add a focused ROC/TFT round-trip test for the field and an invalid-reference test when applicable; never rely only on the save header's `sizeof(edict_t)` check.
- **One save version per pull request, numbered when it merges.** A branch that changes the save takes `dev`'s `save_version` + 1 (native and browser, `g_save.c`) and its paragraph in [save/load](../../docs/games/warcraft-3/save-load.md). When `dev`'s number moves under an open pull request, leave the branch alone: renumber once, in the merge of `dev` that precedes its own merge ([Merging](../../docs/pull-requests.md#merging)), keeping both paragraphs.

## What the client is told

The game decides and the client draws. Before adding a message, a `playerState_t`/`entityState_t` field, a datagram
or anything else the client will show, read [engine.md](engine.md): send results, never parameters the client must
evaluate; never widen the two state structs without asking; unreliable datagrams must heal themselves. In-game UI
(HUD, dialogs, tooltips) is authored here through `svc_layout`/`svc_window`; its rules are in [ui.md](ui.md).

## Tests

Every fix starts from a failing in-engine test in `games/warcraft-3/game/tests/`, in a file of its own
([testing.md](testing.md) has the rules and the one-test loop: `tools/oww.py test wc3-engine '<suite>.<name>*'`).
