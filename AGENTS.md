# Open Work Work agent guide

Open Work Work is an open-source reimplementation of the Warcraft III engine in C (SDL2, OpenGL), built on a
Quake 2 architecture and played with the player's own Warcraft III data. It was forked from
[OpenRealm](https://github.com/corepunch/open-realm) on 2026-12-01 and develops independently. Warcraft III,
Reign of Chaos and The Frozen Throne, is its only game.

## Project and scope

**Quake 2 is the primary reference** for lifecycle, state communication, UI control, movement and entity patterns;
the developer knows its source well. Use **Quake 3** as a secondary reference for what Q2 lacks, such as client-side
UI libraries or renderer module separation.

**The game module is `game.dll`; the client is a universal `client.dll`.** Keep as much logic as possible in
`games/warcraft-3/game/` and out of `client/`. The client decodes, interpolates, predicts the local player's own input
and draws what the game authored; it should be able to run a game it has never heard of. See
[Game logic stays in the game module](#game-logic-stays-in-the-game-module).

The engine layers (`client/`, `server/`, `common/`, `renderer/`, `shared/`, `sound/`) stay game-neutral even though
Warcraft III is the only game: the boundary is what keeps game rules testable and the client simple.

### Never

- **Never commit game data.** No MPQs, retail maps, movies, saves or extracted assets; `make lint` (banned-files)
  fails on them. Test fixtures are generated into `build/tests/` from `games/warcraft-3/tests/resources-src/`.
- **Never bring back other games.** World of Warcraft, StarCraft II, Galaxy, Lua, CascLib and per-game `#ifdef`s were
  removed on purpose (owner decision, 2026-12-01); `make lint` (foreign-games) guards it. The SC2API *agent
  interface* is a Warcraft III feature (Blizzard's protocol driving this game) and stays.
- **Never change the wire format or a save format without bumping its version** (`BZ_PROTOCOL_VERSION` in
  `common/net.h`; the save version in [save/load](docs/games/warcraft-3/save-load.md)) and saying so in the PR.
- **Never weaken a test or a baseline to get green.** Fix the code or the test; `tests/lint/*.txt` only shrink.
- **Never let a draw path change game state.** Rendering reads what the server authored.
- **Never force-push or rewrite shared history.** Add commits.

## The knowledge base

Open only the doc for the task at hand. The full map of every doc is [docs/reading-map.md](docs/reading-map.md).

| Task | Read |
|---|---|
| Where code goes, module boundaries, struct/API discipline | [ARCHITECTURE.md](ARCHITECTURE.md), [docs/architecture/game-client-boundary.md](docs/architecture/game-client-boundary.md) |
| Network messages, protocol versions, LAN | [docs/architecture/network.md](docs/architecture/network.md) |
| Cvars, paths, config files, startup order | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| State both the server thread and the client touch, the main loop | [docs/architecture/threads.md](docs/architecture/threads.md) |
| The launcher at every start, finding the game files | [docs/first-run-setup.md](docs/first-run-setup.md) |
| The in-game map browser, epicwar.com, downloaded map folders and duplicates | [docs/map-browser.md](docs/map-browser.md) |
| Releases, their artifacts, the game's own updater, `OWW_VERSION` | [docs/releasing.md](docs/releasing.md), [docs/updates.md](docs/updates.md) |
| Server-authored UI, FDF, menus | [docs/architecture/ui-system.md](docs/architecture/ui-system.md), [docs/ui-authoring.md](docs/ui-authoring.md) |
| Rendering, shaders, model formats | [docs/renderer-backend.md](docs/renderer-backend.md), [docs/architecture/model-shader.md](docs/architecture/model-shader.md) |
| Archives, MPQ loading, data search order | [docs/fs-loading-architecture.md](docs/fs-loading-architecture.md), [docs/wc3-data-model.md](docs/wc3-data-model.md) |
| Coordinates and axes | [AXIS.md](AXIS.md) |
| Gameplay systems, campaign, AI, abilities | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| Save and load | [docs/games/warcraft-3/save-load.md](docs/games/warcraft-3/save-load.md) |
| What plays and what differs from retail | [docs/games/warcraft-3/progress-report.md](docs/games/warcraft-3/progress-report.md) |
| Writing tests, fixtures, test speed | [CONTRIBUTING.md](CONTRIBUTING.md), [docs/unit-testing-cookbook.md](docs/unit-testing-cookbook.md) |
| Launching scenes and maps, screenshots | [docs/rendering-scene-workflow.md](docs/rendering-scene-workflow.md), [docs/diagnostic-tools.md](docs/diagnostic-tools.md) |
| Build flags, renderer backends, video modes | [docs/build-and-renderer-platforms.md](docs/build-and-renderer-platforms.md) |
| Windows, Flatpak/Steam Deck, browser, Android, iPad | [docs/windows-build.md](docs/windows-build.md), [docs/flatpak-steam-deck.md](docs/flatpak-steam-deck.md), [docs/platform/browser.md](docs/platform/browser.md), [docs/android.md](docs/android.md), [packaging/ipad/README.md](packaging/ipad/README.md) |
| Writing docs | [docs/documentation-guide.md](docs/documentation-guide.md) |
| Writing a pull request: its pictures, the `pr-media` branch | [docs/pull-requests.md](docs/pull-requests.md) |

## Layout

| Path | What lives there | Doc |
|---|---|---|
| `client/` | Universal client: input, prediction, snapshots, layout, screen | [docs/architecture/client.md](docs/architecture/client.md) |
| `server/` | Authoritative server, LAN lobby, routing, snapshots | [docs/architecture/server.md](docs/architecture/server.md) |
| `common/` | Commands, cvars, filesystem, MPQ, messages, network | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| `renderer/` | Game-neutral GL renderer, shaders, UI drawing | [docs/renderer-backend.md](docs/renderer-backend.md) |
| `shared/` | Math and type library (`libshared`) | [ARCHITECTURE.md](ARCHITECTURE.md) |
| `sound/` | Sound mixer, WAV/MP3, UISounds.slk kits | [architecture/sound.md](architecture/sound.md) |
| `games/warcraft-3/game/` | Game module: units, abilities, AI, campaign, saves | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| `games/warcraft-3/jass/` | JASS VM | [games/warcraft-3/jass-native-coverage.md](games/warcraft-3/jass-native-coverage.md) |
| `games/warcraft-3/menu/`, `ui/` | Glue screens and FDF UI | [docs/ui-authoring.md](docs/ui-authoring.md) |
| `games/warcraft-3/renderer/` | MDX models, terrain, water, weather | [docs/games/warcraft-3/readme.md](docs/games/warcraft-3/readme.md) |
| `games/warcraft-3/editor/` | The map editor module (`libeditor`): the map document and its history, the viewport and overlays, Nuklear menus, dialogs and the terrain palette, the height brushes, test-play | [docs/editor.md](docs/editor.md) |
| `games/warcraft-3/sheet/` | SLK/profile data tables | [docs/wc3-data-model.md](docs/wc3-data-model.md) |
| `games/warcraft-3/share/` | Shipped defaults (`config.cfg`), installed to `build/share/warcraft-3/` | [docs/architecture/runtime.md](docs/architecture/runtime.md) |
| `games/warcraft-3/tests/`, `tests/` | Test suites and fixture sources | [CONTRIBUTING.md](CONTRIBUTING.md) |
| `tools/` | Archive/model tools, `lint.py`, `oww.py`, `oww_mcp.py`, parity harness | [tools/README.md](tools/README.md) |
| `tests/lint/` | Lint baselines (only shrink) | [Build and verify](#build-and-verify) |
| `vendor/` | Vendored third-party code | [docs/vendored-dependencies.md](docs/vendored-dependencies.md) |
| `port/`, `packaging/`, `dist-scripts/` | Browser port, Android/iPad, Flatpak/PortMaster packaging, the release's AppImage and Windows installer (`dist-scripts/*/package.sh`) | [docs/platform/browser.md](docs/platform/browser.md) |
| `changelog.d/` | One file per pull request: its unreleased changelog entry, folded into `CHANGELOG.md` at a release | [changelog.d/README.md](changelog.d/README.md) |
| `docs/` | The knowledge base | [docs/reading-map.md](docs/reading-map.md) |

A new top-level directory or subsystem gets a row here and a doc.

## Rules

### Coding Style

- Follow the C coding style used in the Quake 2 source code (id Software style).
- Use the same patterns for module organization, data structures, and naming conventions as in Quake 2.
- Prefer simple, flat, and data-oriented design over complex object-oriented abstractions.
- Keep the code readable, compact, and close to the metal — minimize unnecessary indirection.
- **Split gameplay behaviors into their owning abilities.** An ability owns its orders, validation, state transitions, animation moves, timers, interruption/inverse paths, and cleanup. Movement is an ability too: reusable steering, stepping, routing, and support-height behavior belong to Move. Keep `g_monster.c`, `m_unit.c`, `g_ai.c`, and equivalent general-purpose machinery focused on lifecycle, dispatch, and shared mechanisms; do not grow them with individual ability rules or direct spell-specific update calls. Reuse or extend generic function-table hooks so the implementation stays in `skills/s_*.c`, following `s_raven.c` and `s_move.c`. Existing misplaced behavior is precedent to refactor, not a pattern to copy. See [ability ownership](docs/games/warcraft-3/ability-implementation.md#ability-owned-orders-and-persistent-behavior).
- **Flat ability procedures.** Keep classname, procedure, behavior flags, target shape and optional order names directly in each `ability_t` registry row. `CAbility*` names are functions using `abilityProc_t`, not descriptor globals. Pass `abilityitem_t` (actual rawcode plus registry row) through typed `abilityCall_t` messages and read authored data/profile text by that rawcode. A concrete procedure handles its own switch cases and delegates unhandled messages by directly calling its TFT parent procedure, as a Win32 window procedure calls its default procedure; do not add runtime parents, inherited callback tables, descriptor objects, or compatibility bridges. `AB_SPELL` selects the shared cast processor; combine independent policies such as `AB_CHANNEL`, `AB_TOGGLE`, and `AB_AUTOCAST`. Register concrete AbilityData row IDs or implementation codes and necessary internal commands; never register abstract retail classes. Runtime indices are rebuilt with the registry. Run `python3 tools/wc3_ability_class_audit.py --format=coverage` to audit registration against the TFT registry; registration alone does not prove implemented behavior.
- **No hacks. No silent fallbacks. No hiding errors.** Every implementation must have a solid reasoning. If a shortcut is taken, mark it with `/* HACK: */` or `/* TODO: */` and explain *why* the proper fix is not yet possible. Never demote, drop, or silently skip unresolved data — instead, log it with `fprintf(stderr, ...)` so future debugging reveals the gap. Demotion (e.g. `FT_TEXTURE → FT_FRAME` for unresolved resources) hides the real problem; the resource should be found and resolved, not discarded. This rule extends to every stage of the rendering pipeline: when a resolved path fails to load (`R_LoadModel` returns NULL), loads the wrong type (not `ID_43DM`, missing `.m3`), or is dropped for any other reason, log it to `stderr` before the `continue`/`return` — do not silently discard. The same applies to map-load resolution failures (CTile, cliff, object models): log each unresolved item by name so the gap is visible in a bounded run without requiring a manual dump call.
- **Keep one representation for one shader concept.** Do not add zero-count modes, parallel fallback uniforms, or per-game exception branches when the normal array/struct path can represent the value. Add an exception only when the common representation is demonstrably impossible, and document that constraint at the branch.
- **Do not add fallbacks for behavior the authoritative data can resolve correctly.** Read the actual source of truth (MPQ/DBC files, map data, server tables, layout files, or format metadata) and fix the lifecycle or module boundary needed to consume it. For example, resolve an AzerothCore numeric map ID through the client `Map.dbc`; do not substitute a default map name, guess a path, or maintain a parallel hardcoded ID-to-name table. A fallback is acceptable only when the authoritative source genuinely lacks the value, and must be explicit, logged, and documented with the reason.
- **Never guess at a bug fix; reproduce it in a test first.** Confirm the root cause from a failing regression test, authoritative data, and the actual code path before changing production behavior. Recreate the gameplay situation in the test, including the relevant data, entry points, timing, and event order. Assertions are evidence; runtime logs and a game launch are not mandatory. Use targeted logs inside the test or CLI diagnostics when needed, then remove investigative traces. If existing fixtures or tools (`mpqtool`, `dbctool`, `mdxtool`) cannot answer the question, extend them rather than guessing or defaulting to another game launch. See [test-first verification](CONTRIBUTING.md#test-first-behavior-verification).
 - **Never leave debug logs in production code.** The only `fprintf(stderr, ...)` calls that belong unconditionally in source are lifecycle messages ("loading map %s", "R_Init") and genuine errors/warnings. Investigative logs added while tracing a bug must be removed when the fix lands. If a log is still needed because the feature is in-progress, define one `SUBSYSTEM_LOG(...)` macro in the subsystem's common header (`stderr` with a `"PREFIX "` tag under `<GAME>_DEBUG_<SYSTEM>`, `((void)0)` otherwise) and replace every `#ifdef` block with it; never let an `#ifdef` change control flow. Keep one trace per stage (init, datagram, cache rebuild, growth tick); delete per-element traces, world dumps, and counter helpers nothing else uses. Never commit bare per-call trace logs (e.g. printing every trigger fire, every unit order, every tile resolve) outside such a guard.
- **Use `git blame` when investigating history.** When a value, macro, or code path seems wrong, use `git blame` or `git log -p -S <pattern>` to find when and why it was introduced. The commit message and diff often explain the original intent, distinguishing a deliberate trade-off from an accidental value or copy-paste left-over.
- **Write as little code as possible.** Prefer smart tricks and reuse of existing code over writing new functions. When Quake code style leads to verbose vertical expansion, override it with denser, shorter forms: pack related statements on one line, use ternary/comma for conditional side effects, omit braces for single-statement bodies, and collapse trivial helpers into one-liners.
- For trusted binary game data, prefer memory-mapped/file-shaped structs with trailing arrays wherever possible. Read the blob, allocate/copy it as one block if ownership is needed, and point consumers at that struct instead of decoding, cropping, or post-processing into parallel runtime arrays.
- **Always use DDX-style schema tables to load structures from keyed, columnar, or tagged data** such as XML, FDF, catalogs, DBC, CSV, and chunked files. Define the grammar as data first (`{ name/column/tag, offsetof(struct, field), type, count/flags }`), then run one generic parser over it. Custom code is reserved for genuinely nested, repeated, versioned, or context-sensitive productions and must hang off the schema as a callback or explicit special production, not replace scalar field tables with `if`/`else` chains.
- **Pooled edict lifecycle state uses prefix-free role types**, such as `ancientRoot_t` and `goldMine_t`. Ability-, producer-, item- and destructable-owned records (Way Gate through Item; see the owner table in the pooled-state doc) use the game-owned `components` list with exact type IDs, one `G_COMPONENTS` table row each, typed getters such as `G_GetAncientRoot` and explicit typed `G_Add*` entries such as `G_AddAncientRoot`; the per-unit movement/combat records still use optional pointers on `edict_t`, explicit PascalCase allocation such as `G_AllocMovement`, and direct member access; retain existing ability procedure dispatch and scheduler ownership. Assert state required by an owned transition; classification may check an absent pointer. Reads never allocate or return a shared zero object. Release records from `G_FreeEdict`, reset ownership at map replacement, and persist all pools after entity records. See [pooled entity state](docs/games/warcraft-3/pooled-entity-state.md).
- **Table-to-Edict convention:** `edict_t` table pointer fields must match the exact SLK/DBC table name in PascalCase (e.g. `edict->ItemData`, `edict->UnitProfile`, `edict->UnitBalance`). Do not use lowerCamelCase aliases (`itemData`, `profile`). This enforces convention-over-configuration between table names, struct types (`ItemData_t`), `edict_t` fields (`ItemData`), and metadata macro entries (`M("iabi", ItemData, abilList, BZ_FIELD_CSTR)`).
- Use `bzFieldType_t` from `common/shared.h` for shared parser conversion/storage contracts. Keep pointer-valued `BZ_FIELD_CSTR` distinct from bounded inline `BZ_FIELD_CHAR_ARRAY`, and use explicit color channel-order types. Source readers still own byte order, token conversion, bounds, and accepted subsets. Shader descriptors follow the same table pattern but retain renderer-owned `uniformType_t`, because that enum specifies GLSL declarations and `glUniform*` ABI rather than file/text decoding.
 - Prefer format-driven parsing when the data has a fixed syntax. Use `sscanf(text, "%f,%f,%f", ...)` instead of hand-writing character walkers, separator loops, and ad hoc token logic. Every `%s`/`%[...]` width must equal the destination capacity minus 1 (e.g. `%255[^\r\n]` for a 256-byte `PATHSTR`/`MAX_PATHLEN` buffer); never scan a wider field than the buffer holds. Extract line parsing into a pure function and test it with an oversize line plus a sentinel byte after the buffer; drop unused `%n`.
- Do not bury schema in manual `if`/`else` or `switch` ladders when a compact table can describe the same work. Treat descriptor tables as the parser grammar and single source of truth; adding an ordinary field should require one table entry, not a new branch.
- **Never write a `strcmp`/`strcasecmp` ladder to map a string to a value when a config table (array of `{ name, value }` structs + a lookup loop) could be used.** A table stays the single source of truth and can be shared across modules. Keep such tables in a game's `common/` header so renderer/game/ui all resolve the same mapping.
- **Always use FOURCC values for four-character tags/magics.** Never compare against raw four-char string literals (`memcmp(tag, "MDLX", 4)`). Define named constants with `MAKEFOURCC('T','L','O','M')` (or the reversed `ID_*` form in `common/shared.h`) at the top of the file or in the owning header, then compare them as `uint32_t` values. Four-char literals are magic numbers in disguise: they scatter the same tag across modules and hide the endian/byte-order contract. When the on-disk tag is stored reversed (e.g. a chunk tag read as `"XLDM"` for `MDLX`), name the constant after the reversed bytes actually compared, or add a comment mapping it to the canonical tag.
- **Prefer designated struct initializers for aggregate values.** Initialize structs in one expression using `MAKE(type, .field = value, ...)` (or `(type){ .field = value, ... }`), including nested structs and arrays, instead of zero-initializing and assigning fields one by one. Leave omitted fields zero-initialized and preserve field names so the layout remains self-documenting.
- Do not use several booleans to represent mutually exclusive state. Define and pass an enum, then dispatch from that enum.
- Put pure, reusable local helpers in a small nearby utils header as `static` functions. Keep subsystem-owned helpers that touch globals or runtime state in the `.c` file that owns that state. Do not create a dedicated header for a single tiny helper — add it to the subsystem's existing shared header (e.g. `r_local.h`, `g_local.h`) instead.
- Follow a strict DRY rule: do not duplicate logic or repeat the same data literal in multiple places.
- When a transform is applied per-component (RGB/XYZ), run it in a loop over the components or through a small transform macro instead of copy-pasting N near-identical statements. Prefer operating on a whole struct/vector (`vec3`/`COLOR32`) over its individual fields (`x`,`y`,`z`); drop to per-field code only when the fields genuinely differ.
- **Always reach for the `shared/` math library first.** Before writing inline matrix/vector/quaternion math, check whether `Vector3_*`, `Matrix4_*`, or `Quaternion_*` already covers the operation. When a needed utility is missing (e.g. `Vector3_clamp01`), add it to the appropriate `shared/types/` header and `shared/source/` implementation rather than writing a one-off local function — the shared library is the canonical home for reusable math.
- Keep runtime structs concise. Group related fields; use anonymous structs for repeated shapes; prefer `uint32_t flags` over many standalone `bool` fields.
- Declare a pointer + element-count pair as one unit with `ARRAY(type, name)` (defines `type *name; uint32_t name##_count;`). Access the count via `ARRAY_COUNT(name)`, test emptiness with `IS_ARRAY_EMPTY(name)` (checks both pointer and count), and iterate with `FOR_EACH_ARRAY(type, it, name)` — or `FOR_LOOP(i, ARRAY_COUNT(name))` when the index is needed — never read or write `name##_count` directly.
- Keep schema and field tables in a single column: put one descriptor or field entry on each line so the table is easy to scan and compare with its corresponding struct. Keep array entries on separate lines too, except for arrays of numbers or other genuinely short entries where a compact row remains clearer.
- In C source files, declare all file-scope types and arrays before function definitions; keep the function implementations below those declarations.
- Test flag membership with implicit bool conversion: `flags & FLAG` not `(flags & FLAG) != 0`.
- Use `snake_case` for functions and variables, `ALL_CAPS` for constants and macros, matching Quake 2 conventions.
- Use the `BZ_` prefix for project-private compile-time macros, generated binding helpers, environment toggles, and namespaced constants.
- When fixing warnings for short, future-facing hooks (one-line static moves, extern declarations, placeholder assignments), prefer commenting them out over deleting them. Add a short comment explaining the warning and when the line should come back.
- When a function has more than 3 parameters, group them into a dedicated input struct (`draw<Thing>_t` or `<thing>Params_t`).

### General Formatting

- Minimize vertical space. Prefer fewer, denser lines over many short ones.
- Keep C source lines at or under 120 characters.
- Keep function calls on one physical line; never split their argument lists across lines. Keep arguments short enough to make this practical, accepting a line longer than 120 characters when necessary.
- Prefer variable and field names of 8 characters or fewer; use a shorter 4-character name when it remains clear (`cur`, `old`, `rot`, `scl`). Preserve externally defined API and on-disk schema names when the spelling is part of that contract.
- When adjacent declarations share a type and can be packed without obscuring initialization, declare them on one line (`m2PoseTime_t cur, old;`).
- Single-statement functions go on one line: `int f(void) { return 0; }`
- Omit braces for single-statement `if`/`else`/`while` bodies.
- Keep control-flow keywords at the start of their own line. Do not write chained forms like `...; if (...)` on the same physical line.
- Document each enum and struct with its purpose, owning subsystem, and consumers; explain non-obvious member lifetimes or units.
- Add a short comment before each non-trivial function describing why it exists — the constraint or contract that isn't obvious from the signature alone.
- Add a trailing `//` comment to every numeric `#define`. State the units, the specific reason for the value, and what it controls. Format: `#define NAME VALUE // units; why this value; used as ...`. Bare names are never self-documenting for magic numbers — a reader should not have to grep callers to understand what `0.15f` or `24` means.
- When changing a constant's value, update its trailing comment to explain why the value changed — what measurement, constraint, or incident forced the new value. The comment must reflect the current value, not the old one.
- For any fallback, workaround, or partial implementation, prepend `/* HACK: */` or `/* TODO: */` and explain why.
- When providing a bug fix, add an inline comment at the fix site explaining why the fix is correct and what the original behaviour was.

### C Types and Pointers

- Name struct typedefs in lower camel case with a `_t` suffix, such as `portraitFog_t`.
- Write struct pointers directly as `portraitFog_t *value` or `portraitFog_t const *value`. Keep `const` after the type name and the `*` beside the variable name.
- Use `<stdint.h>` widths and `<stdbool.h>` booleans. Do not add WinAPI-style integer or `LP`/`LPC` pointer aliases.
- `string_t`, `cstring_t`, and `handle_t` are the existing named aliases for strings and opaque handles.

### What to Avoid

- **Do not patch loaded UI layout in code.** FDF files define the correct layout. When a panel's anchors seem wrong (e.g. off-screen positioning from a cross-panel reference), fix the anchor resolution in the layout system so it handles the case correctly — don't override anchors per-panel in game code. The layout data is authoritative; code must apply it faithfully.
- **Never duplicate a game's UI layout in C.** All geometry — positions, sizes, anchors — belongs in the game's own layout files: FDF. For WC3: load the relevant FDF from the MPQ via `UI_EnsureFDF`, generate a binding header with `fdfbindgen`, and fill runtime data (textures, text, click handlers, visibility) into the parsed frame tree. Do **not** write project-owned FDF files in `share/UI/FrameDef/` — if a frame exists in War3.mpq, bind to the War3 original; if the frame type is native (portrait, command button, minimap, tooltip) and has no FDF definition in the MPQ, construct it in C with a static `frameDef_t`, `UI_InitFrame`, `UI_SetSize`, and `UI_SetPoint` using inline float literals. Do not declare named `#define` position constants for these inline values.
  **`UI_SetPoint` Y sign convention:** `UI_CopyFrameBase` encodes Y offsets without negation; the client negates them on decode. This matches WC3 FDF convention where positive Y = upward. To position a frame *below* a TOPLEFT anchor, pass a **negative** Y: `UI_SetPoint(f, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, x, -y_from_top)`. Passing positive Y for a downward displacement places the frame above the screen.
- Do not introduce helper variables just to name an intermediate result if the expression is already readable inline.
- Do not add blank lines between short, related statements.
- Do not split a declaration and its first assignment onto separate lines.
- Do not add null-pointer or function-pointer guards before calling cross-module API functions (`ui.*`, `re.*`, `s.*`, etc.). These are guaranteed to be set at init time.
- Treat every cross-module API entry point as mandatory. Call `ui.*`, `re.*`, `s.*`, and game/server import callbacks directly; never add `if (api.Func)` guards that mask an incomplete API table or hide an initialization bug. Do not introduce generic named-command callbacks such as `GameCommand`; use a dedicated numbered `svc_*` message and typed handler for each protocol event.

### WC3 UI Tooling — fdfbindgen

The `fdfbindgen` tool (built at `build/bin/fdfbindgen`) reads one or more FDF files and emits a C header that maps every named frame to a typed struct field. The generated headers live in two locations:

- `games/warcraft-3/menu/generated/` — screen-level frames used by the menu/glue layer (`ui/screens/*.c`).
- `games/warcraft-3/game/generated/` — in-game HUD frames used by `game/hud/*.c`.

**When to regenerate:** any time you add, rename, or remove a named frame in an FDF file that already has a corresponding generated header, run fdfbindgen to keep the header in sync. Do not edit generated headers by hand.

**How to run — glue/menu header from MPQ:**
```
mpqtool -mpq War3.mpq cat UI/FrameDef/Glue/MainMenu.fdf \
  | build/bin/fdfbindgen -prefix MainMenu -root MainMenuFrame \
      -load UI\\FrameDef\\Glue\\MainMenu.fdf - \
  > games/warcraft-3/menu/generated/main_menu.h
```

**How to run — in-game HUD header from MPQ:**
```
mpqtool -mpq War3.mpq cat UI/FrameDef/UI/InfoPanelBuildingDetail.fdf \
  | build/bin/fdfbindgen -prefix InfoPanelBuildingDetail -root InfoPanelBuildingDetail \
      -load UI\\FrameDef\\UI\\InfoPanelTemplates.fdf \
      -load UI\\FrameDef\\UI\\InfoPanelBuildingDetail.fdf - \
  > games/warcraft-3/game/generated/info_panel_building_detail.h
```

All generated headers bind directly to frames parsed from War3.mpq FDF files. Do not generate headers from project-owned FDF files — there are none; use C code instead for frames that have no MPQ equivalent.

Key flags: `-prefix <Name>` sets the struct and function prefix; `-root <FrameName>` selects which top-level frame becomes the binding root; `-optional-root <FrameName>` adds an additional root that is allowed to be absent; `-optional-children` suppresses missing-child errors for frames that may not appear in all archive variants (e.g. TFT-only frames).

### Tool Failures

- **If a tool fails repeatedly, stop and notify the user.** When a tool fails more than 2-3 times with the same error, do not keep retrying blindly. Inform the user what is failing and why, propose a workaround, and ask whether to continue or wait for help.

### Test Discipline

- **Verify behavior with automated tests instead of launching the game wherever possible.** Do our best to reproduce in tests the situation we would otherwise inspect in a gameplay session. Use the real production entry points and scheduler/callback path, deterministic simulation time, and representative fixtures; test the action sequence and observable result rather than copying the implementation into the test. Extend the harness or fixture when coverage is missing. A headless test runner may use the game binary without opening the game or playing through a map.
- **Game launches are an exception for a named coverage gap.** Before launching, identify the specific property that cannot be verified through tests or diagnostic tools, such as framebuffer output or platform input behavior. First try to make it testable. If a launch is still needed, exercise only that gap in a bounded run and turn any discovered gameplay failure into a regression test. Once the scenario is covered, use the test; do not repeat game launches just because code was rebased, moved, or rebuilt. See [verification workflow](CONTRIBUTING.md#test-first-behavior-verification).
- Verify every Warcraft III data/UI change in both ROC (default archives) and TFT (`-tft`). TFT archives override ROC
  paths and may replace whole FDF/string/data files rather than extending them, so cover both variants with fixtures and tests.
- **Fixtures must not hide the authored contract.** Use a non-stock Data cell so the test cannot pass on a hardcoded
  retail constant, *and* a stock-shaped case from the brief (`ability_audit -raw`): omitted ROC columns, sentinel zeros,
  and the actual BuffID/`targs` tokens. Injecting the fourcc or scale the consumer already hardcodes is not coverage.
  See [ability tests](docs/games/warcraft-3/ability-implementation.md#4-tests-first-from-the-brief).
- **Assert the gameplay lock, not a proxy.** Expiry, cancel, and inverse tests check the observable a player would
  notice (channel code, movement flags, current order), not only the buff or helper execute already set. If another
  ability can strip that status, that path is in scope.

- **Every structural change must include or update tests.** When you add a function, change a behavior path, fix a bug, or modify a struct/API contract, check whether existing tests cover the change.
- **Do not preserve save compatibility.** Saves must match the current format version and serialized layout; reject mismatches with a diagnostic. Bump the save version when a layout, callback identity, or serialized meaning changes, even if the byte size stays the same. Do not add migrations, legacy layouts, compatibility aliases, frozen projections, or optional extensions to keep older saves loading. Store current state through the normal serializer and update rejection and round-trip tests.
- **Audit every WC3 `edict_t` field and C callback against save/load.** Any field added, removed, moved, or retyped in `games/warcraft-3/game/g_local.h` must update the persistence contract in `games/warcraft-3/game/g_save.c` in the same change. Plain value fields are retained by the raw `edict_t` record; entity/client pointers must use a stable `fields[]` fixup, and process-owned pointers must be cleared and rebuilt explicitly. Roster every new `think`/`stand`/`die` in the versioned `save_cfunctions[]` table and add a round-trip while that pointer is live; advancing the thinker with `G_RunEntities` does not prove `WriteGame`. Add a focused ROC/TFT round-trip test for the field and an invalid-reference test when applicable; never rely only on the save header's `sizeof(edict_t)` check.
- **Engine/game-boundary diff check:** Before finishing any diff that touches `client/`, `common/`, `renderer/`, or
  `server/`, check the diff for two things: (1) any new enum member, macro, or struct field whose name contains a
  race/faction/unit/spell/franchise-specific proper noun, and (2) any new `#ifdef <GAME>` guard or hardcoded
  per-game command string added to a function that previously had none. Either one means the change belongs in
  `games/<game>/` instead — route it through the shared dispatcher's existing function-table hook (or add one)
  rather than branching inline. "Franchise-specific" includes generic-sounding resource and mechanic names that are
  unique to one game's design, such as WC3 Gold/Lumber; it is not limited
  to character, race, or spell names. If a new `common/`, `client/`, `renderer/`, or `server/` symbol is only consumed
  by logic in one `games/<game>/` directory, that is itself the signal to move it, regardless of how generic the name
  sounds. A `client/` change that *evaluates* server-supplied parameters (rate, magnitude, curve, mode) is a third
  violation with no tell-tale name; see [Game Logic Stays in the Game Module](#game-logic-stays-in-the-game-module).
  Run the engine-boundary check mechanically with `python3 tools/engine_boundary_audit.py`: it diffs those
  directories against `main` and flags new symbols matching the maintained per-game term list and new `#ifdef <GAME>`
  guards. Run it before finishing any diff touching those directories. See PR #412 (`EF_RESOURCE_GOLD_SOURCE` /
  `RESOURCE_GOLD_SOURCE_MIN_DISTANCE` in `common/shared.h` and `CL_BuildCursorTooCloseToGoldSource` in
  `client/cl_view.c`) for the kind of violation a visual scan missed, and see
  [docs/architecture/server-selected-effects.md](docs/architecture/server-selected-effects.md) for the reference
  pattern and worked examples of these mistakes and the fixes.
- **New code paths need new tests.** If you add an `if` branch, a new function, a new field, or a new cache/state machine, write a test for the new path and its inverse.
- **A revert must remove the whole feature's wiring, not just the part that failed.** Before finishing a revert, list every symbol the original commits touched and confirm each is either fully removed or still has a complete, live call graph. `git diff <revert>^ <revert>` must read as self-consistent on its own; it must not depend on a later commit to become sound again. Do not leave a production entry point, such as a JASS native or command handler, driving a state machine whose periodic scheduler hookup was reverted out from under it.
- **Periodic functions need scheduler-path tests.** Any function meant to run every frame or tick, such as a `G_Run*` function, queue drain, or periodic sweep, needs a test proving the real scheduler calls it. Run the actual per-frame entry point (`G_RunFrame()` or equivalent) enough times to observe the queued state resolve; calling the drain function directly only proves it works in isolation.
- **A function with zero callers outside `tests/` is a red flag, not a coverage win.** Grep for callers before finishing a diff. If the only call sites are under `games/warcraft-3/game/tests/`, either wire it into the real path or explain in the commit message why it is intentionally test-only.
- **Cache/state-machine changes double-test.** Test both cache hit and cache miss paths, and verify performance counters where tracked.
- **`make test` is the umbrella target** CI runs on every push: unit suites (`test-core`, `test-commands`, `test-server-net`, `test-menu`, ...), the renderer and JASS suites, and `test-wc3-engine` (in-engine WC3 tests). Locally, run the suites for what you touched (see [Change → checks](#change--checks)). Documentation-only edits need text, link, and diff checks, not builds, game launches, or the full test suite.
- **In-engine WC3 tests** live in `games/warcraft-3/game/tests/` and run headlessly against the generated fixture MPQ via `make test-wc3-engine` (or `build/bin/openwarcraft3-tests -data build/tests +dedicated 1 +test '*'`). They exercise production game code without an interactive gameplay session or a developer's installed archives.
- **Compile affected code and run tests before finishing implementation work.** Start with the regression reproducer,
  verify it fails before the fix and passes afterward, then run the suites for what you touched; CI runs `make test`.
  Test the affected contracts. A game launch is not a completion requirement; report any specific coverage gap.
- **Exercise the changed behavior, not just startup.** For order, networking, and UI logic, drive the real command,
  serialization, dispatch, and lifecycle paths from the test harness and assert the resulting state or output. A successful
  main-menu startup proves none of those contracts. If a visual/platform gap still needs a game run, reach the relevant
  connected state and capture the changed behavior, following the exception rule above.
- **Auto-quit the app with `+com_frame_limit N`.** When running a game for verification, pass `+com_frame_limit 100`
  (or similar) so it exits without manual intervention. Example: `make run ARGS="+com_frame_limit 100"`; `tools/oww.py shot` does this for you.
- **`git blame` before changing existing struct/API fields.** Understand why a field exists and what trade-offs were made before changing it.
- **Do not disable a failing test.** Fix the code or fix the test — do not comment it out, add `SKIP`, or reduce its coverage.
- **"Pre-existing" failures and warnings are not an excuse.** If `make test` shows failures, fix them. Remove dead dispatchers still calling old harness macros (e.g., `RUN_TEST` in migrated suites), unwrap mock callbacks accidentally wrapped in `TEST()`, and ensure test fixtures are complete (e.g., load GlobalStrings.fdf when tests resolve string-table keys). If the build emits warnings in code you encounter during a task — even in files you did not change — fix them before finishing. A warning that was there before your change is still your responsibility to remove when you touch the surrounding code or discover it during a build.
- **Keep test assertions in sync with content.** When you update action bar names, inventory names, UI strings, or any other literal values the game writes to clients, update the matching `T_STREQ`/`T_EQ` assertions in the test suite immediately. A test that checks a stale string is a silent gap, not a passing test. Do not declare a task finished if `make test` shows any failures — find the root cause and fix it.

### Architecture

See [ARCHITECTURE.md](ARCHITECTURE.md) for the full engine/game boundary, module structure, network state contracts, engine struct/API discipline, and UI rendering overview.

Key principles inline:
- Runtime modules communicate through function tables (`R_GetAPI`, `M_GetAPI`, game imports/exports).
- The server controls what the client draws via state bits in `playerState_t`. The client just reads them.
- Logic lives in the game module; the client is universal. Send results, never parameters the client must evaluate —
  see [Game Logic Stays in the Game Module](#game-logic-stays-in-the-game-module).
- Never hardcode game-specific asset names, animation names, or franchise-specific literals in engine code —
  including enum members, macros, and struct field names in `common/`, `renderer/`, `client/`, `server/`.
  A named boolean for one race/unit/spell (e.g. `RF_BUILDING_FIRE_UNDEAD`) does not belong in a shared enum
  even though the flags field itself is generic infrastructure. "Franchise-specific" also includes generic-sounding
  resources and mechanics unique to one game's design, such as WC3 Gold/Lumber. If a symbol added to a non-`games/` path is only consumed by one `games/<game>/` implementation, stop — move
  the resolution into that game directory and expose a generic field or callback instead, even when the name contains
  no obvious proper noun.
- Never use `#ifdef WC3` (or any per-game macro) to gate *any* code in shared engine
  files (`client/`, `common/`, `renderer/`, `server/`) — not just constants, but branches, command handlers,
  and logic blocks too. If code only matters for one game, it belongs in `games/<game>/`, reached through the
  existing function-table/vtable boundary (`re.*`, `gi.*`/`ge.*`, or a suitable gameplay interface; never `menu.*` for HUD).
  A shared dispatcher should stay entirely game-agnostic even when only one game currently drives it — other
  games simply never send that command, which is already harmless without a compile guard. Per-game constants
  live in `games/*/common/ui_constants.h` and resolve via the per-game `-I` include path.
- **Never widen `entityState_t` or `playerState_t` without asking.** These structs are network contracts — every byte change affects bandwidth, delta compression, and snapshot size. If you need more data in the entity state, discuss with the developer first. Use existing fields, renderer-side caches, or DBC lookups instead.

### Game Logic Stays in the Game Module

Quake 2/3 model: `games/<game>/game/` is `game.dll` and owns logic; `client/` is a universal `client.dll`.
Full rationale, ownership table and worked example: [docs/architecture/game-client-boundary.md](docs/architecture/game-client-boundary.md).

- **Never evaluate game behaviour in `client/`.** A formula, oscillator, curve, random pick, timer, threshold, or
  state machine whose inputs came from the server is logic. Evaluate it in the game and send the *result*. This holds
  even when nothing in the code is named after a game — a generic-looking `CL_*` helper that turns a rate and a
  magnitude into motion is still game logic in the wrong module.
- **Send results, not parameters.** New `playerState_t`, `entityState_t`, or message fields must be values the client
  can use without interpretation (a position, an offset, a registered asset index, a visibility bit). Fields such as
  magnitude, velocity, mode flags, or rule ids mean the consumer has to know the rule, so the logic travelled with them.
- **The client's whole job is: decode, interpolate two server samples, predict the local player's own generic input,
  draw server-authored payloads.** If a change needs more than that, it belongs in the game or in that game's renderer.
- **Render-rate presentation that needs a game's assets goes in `games/<game>/renderer/`** behind `re.*` (particles,
  MDX event children, weather, terrain deformation), started by a typed one-shot event the client merely forwards.
  There is no `cgame`; do not grow one inside `client/`.
- **Accept the server tick.** A game-evaluated value is sampled at 10 Hz and interpolated. Do not move evaluation into
  the client to gain frequency; raise it with the developer as a contract question instead.
- **Follow the Quake 2 precedent before inventing one.** View shake is `p_view.c` kicks (`playerState_t.viewoffset` /
  `eyeoffset` here), HUD is a server-authored layout, temp entities carry data to draw rather than rules to apply.
- **Reference failure:** PR 547 added WC3 camera-noise parameters to `playerState_t` and ran the waveform in
  `client/cl_view.c`. It passed the engine-boundary audit because no symbol was game-named. The audit is necessary,
  not sufficient — read every `client/` diff for evaluation, not just for names.

### Game Datagram and Client Mirror Discipline

- **Verify the transport before assuming loss.** Before adding resync or ack logic, read `Netchan_Transmit`, `NET_SendPacket` and `sv_user.c`. If frames are actually reliable or acked, stop and report instead of building the fix.
- **Unreliable datagrams must self-heal.** Never clear a row's dirty bit just because it was written into an unreliable datagram; one dropped packet then desyncs the client permanently. Prefer full snapshots (weather, tints) that converge on the next send. When deltas are needed, send dirty rows first, then run a per-client background sweep: a cursor per player, every `INTERVAL` frames send the next band with at most `BYTES` of payload, wrapping at the last row. Define both as `#defines` with units, reset the cursor on full-mark, route sweep chunks through the existing datagram path and size budget, and bump client generation only when a cell actually changed. Test: dropping one datagram still converges after the sweep; dirty rows take priority; prove the sweep through the real scheduler entry point (`G_RunFrame`), not by calling the drain directly.
- **Client mirrors accept multiple chunks per frame.** Never let a later chunk overwrite an earlier chunk's dirty range before render. Add a test that parses two chunks before any render and asserts both ranges are present and generation advanced.
- **Prefer full recompute over incremental caches.** On generation change, recompute all derived corners/active flags from the full mask in a GL-free pure function, plus a second pure function for the tile mask. Remove dirty-band and seam-neighbour logic and delete the removed dirty fields from every owner (`client_state`, `viewDef`, `cl_parse.c`, `cl_view.c`). Unit-test a single corner, a map edge, and a seam at a former chunk boundary.
- **One shared struct, one lookup, one flag registry.** Define the shared mask once (e.g. `terrainMask_t {width, height, origin, cell_size, cells, generation}` in `common/`) and use it in both `client_state` and `viewDef` so the handoff is one assignment. Provide one point-to-cell `static inline` in the same common header (origin, cell_size, width, height) used by both server and client; outside the grid means not present. Test server/client agreement at cell boundaries, the max edge, and outside the grid. Keep all datagram flags in one common registry header with a `COUNT` mask and static asserts; never build ad-hoc `~(A|B)` masks in `cl_parse.c`, and never include one feature header from another just for flags.
- **Wire structs are explicit.** Replace implicit padding with an explicit `USHORT reserved` field written as 0; size and offsets stay identical.
- **Failed parses must not move the cursor.** `CL_Parse*` helpers must not touch `readcount` on failure; the frame parser discards the rest of the message.
- **Check query results before acting.** Call follow-up hooks (e.g. `CL_GameModifyBuildPathing`) only when the query (e.g. `CM_GetPathingFlagsAt`) succeeded.
- **Exact-size renderer buffers.** Count emitted tiles first and allocate exactly N vertices each, or reuse a growing persistent buffer. No world-sized worst-case allocation per rebuild. Keep loud error reporting.
- **Factor, don't fork, existing renderer paths.** Keep existing signatures (e.g. `R_MakeSplatTile`, `R_GenerateSplatTiles`) with no per-feature identity checks; factor shared quad construction into one static helper used by the old path and the new tile maker. Delete dead declarations/definitions and fix error strings that name them; make single-use helpers static.
- **Hoist per-cell work to the mutator.** Compute masks/lookups once per public mutator (point, radius, rect, set-state) and pass the result down, not once per changed cell.

### Server-Authoring Pattern (Quake 2 STAT_LAYOUTS)

- `uiflags` bitmask hides layout layers: each bit corresponds to a `UILAYOUTLAYER` value. Server sets bits to hide layers, client checks `(1 << layer) & uiflags`.
- `client_ui_state` enum (`CLIENT_UI_GAME`, `CLIENT_UI_LOADING`, `CLIENT_UI_CINEMATIC`) controls broad client modes.
- Never hardcode game-mode-specific skip logic in the client. The server sets the appropriate flags; the client respects them.

### Mouse Input Architecture

- Mouse state is owned by the client: the `mouse` global (`mouseEvent_t` in `client/cl_input.c`) is the single source of truth.
- The UI library receives push-based input callbacks during `SDL_PollEvent` in
  `CL_Input()`: `menu.MouseEvent(event, x, y, param, mods)` and
  `menu.KeyEvent(key, mods, down, time)`. `mods` carries the current
  Shift/Ctrl/Alt modifier bits.
- Game-mode-specific mouse behavior lives in per-game `cl_input_<game>.c` files via the `CL_InputMode*` functions.
- Never create a separate mouse state struct in game UI code. Never poll mouse event state during draw.

### UI Module Boundary

- **The menu library is exclusively main-menu/glue UI. No gameplay exceptions.** Never add player/entity snapshots,
  selected-unit data, HUD update callbacks, gameplay image resolution, or in-game window APIs to `menuImport_t`,
  `menuExport_t`, or a menu screen controller. `UpdateUnitUI`, `UpdatePlayerState`, and `ResolveImagePath` were
  architectural violations, not precedents. Do not replace them with renamed or opaque gameplay callbacks.
- **All in-game UI is game-authored.** HUD, pause/options dialogs, inventory, tooltips, and transient windows are authored
  in `games/<game>/game/` through `svc_layout` / `svc_window`. The generic client owns drawing, hit testing, focus,
  local frame bindings, and window interaction. Resolve recipient-specific skin aliases in the game before registering
  concrete resource paths. If the protocol cannot express a feature, extend its generic contract with tests.
- **Presentation ownership is exclusive.** `CL_MenuActive()` gates menu drawing, keyboard/text/mouse input, lobby updates,
  and registered menu commands. Loading and `ca_active` forbid menu execution even when `key_dest == key_menu`.
  A retained library or cached menu screen does not grant permission to draw or interact. Test active/loading and
  disconnect/return-to-menu paths through real screen/input/command dispatchers.
- Do not add menu imports for loading-state polling, layout decoding, mouse polling, or map gameplay state.
  Loading presentation is game-authored and drawn by the client; only `CL_PrepRefresh()` may activate a prepared world.
- Run `python3 tools/menu_boundary_audit.py` alongside the engine-boundary audit. Removal of an ABI field must remove
  its producers, consumers, screen hooks, tests of the obsolete contract, and misleading authoring documentation.
- The menu library remains loaded, but its resources are shut down on loading and initialized again on return.
  Commands retain function pointers.
  Actual unloading requires explicit command unregistration, resource teardown, and safe reload tests; it is not
  necessary for exclusive presentation. See [menu/HUD boundary](docs/architecture/ui-system.md).

See [docs/ui-authoring.md](docs/ui-authoring.md) for FDF conventions, screen controller patterns, ConsoleUI, and stb_fdf.h.

### Missing Asset Placeholders

Follow Quake 2's pattern. Never fail silently, never crash, never log per-frame.

- **Registration always returns a valid handle.** `R_LoadTexture` returns `tr.texture[TEX_PLACEHOLDER]` on file-not-found. `R_LoadModel` returns an empty zeroed `model_t`. Callers never get NULL.
- **Log once per unique asset.** Use a static `last_missing` pointer to suppress repeated warnings for the same filename.
- **Cache the result.** Higher-level caches store the placeholder handle just like a successful load.
- **Do not add per-frame or per-draw warnings.**
- **Do not add local null-check guards for textures returned by `R_LoadTexture`.** The function guarantees a valid pointer.

### Command Conventions

- **Fast-forward bounded simulations explicitly.** `com_frame_limit` counts main-loop iterations, not 10 Hz server ticks. For AI and other long simulation diagnostics, pass `-com_fast_forward` (or `+set com_fast_forward 1`) together with `+com_frame_limit N`; each loop then advances one fixed `FRAMETIME` (100 ms) server tick without wall-clock pacing. Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' -roc -com_fast_forward +map 'Maps/(2)Rivercross.w3m' +com_frame_limit 10000`. Do not use fast-forward for rendering, input, networking, or frame-pacing validation.
- **SDL display modes are opt-in diagnostics.** Pass `-vid_modes` (or `+set vid_modes 1`) to log the available SDL display modes during renderer startup; normal startup omits the list. It is not saved automatically. Plural `vid_modes` controls logging; singular `vid_mode` selects resolution. See [video modes](docs/build-and-renderer-platforms.md#video-modes).
- The `+` prefix (e.g. `+map`, `+menu_main`) is for **command-line arguments only**. It tells `Cbuf_AddLateCommands` to strip the `+` and queue the command for startup execution.
- In code, use the bare command name when calling `Cbuf_AddText` or `mi.Cmd_ExecuteText`: `"map ..."` not `"+map ..."`.
- **Launch UI scenes directly** with a `+menu_<scene>` late command — there is no `+ui` command. Scene names come from the `menu_*` commands registered via `Cmd_AddCommand` in `games/warcraft-3/menu/menu_main.c` (`menu_main`, `menu_options`, `menu_single_player_campaign`, ...). Example: `build/bin/openwarcraft3 -data 'data/Warcraft III' +menu_main`. See [docs/rendering-scene-workflow.md](docs/rendering-scene-workflow.md).
- **Use the engine screenshot command, not desktop capture.** `screenshot` writes `screenshots/shotNNNN.jpg` (JPEG, quality 90). `screenshot N` captures the Nth fully rendered frame after the command executes. From the command line, place it after the map selector and keep `com_frame_limit` larger than the delay:
  ```
  build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +map 'Maps/(4)LostTemple.w3m' +vid_hidden 1 +screenshot 600 +com_frame_limit 620
  tools/oww.py shot 'Maps/(4)LostTemple.w3m'   # the same, with your data from .wc3data
  ```
  Do **not** remove existing screenshots before running — just read the highest-numbered file after the run. Read the JPEG with the `Read` tool and compare it visually against the reference image before reporting the task done. A black or empty frame means the renderer did not reach the game loop; increase `com_frame_limit` or reduce `screenshot N`.
- **Project-owned config/data layout.** Read-only game defaults ship in `games/<game>/share/config.cfg`, installed to `build/share/<game>/` by `make install-share` (a dependency of `make build` and every `run`/`build-run` target). Engine-wide assets (`fonts/`) stay in `share/`. Writable user state (`config.cfg`, `autoexec.cfg`, saves) resolves to `$XDG_DATA_HOME/warcraft-3/` or `~/.local/share/warcraft-3/` on Unix and `%APPDATA%\warcraft-3\` on Windows, falling back to `share/warcraft-3/` when `$HOME` is unavailable. The game name is the `BZ_GAME` define in `games/warcraft-3/game.mk` (`warcraft-3`); resolve it with `FS_BasePath()` / `FS_HomePath()` / `FS_UserPath()` in `common/common.c`, or the `fs_basepath`/`fs_homepath` cvars. See [docs/architecture/runtime.md](docs/architecture/runtime.md).

### Domain

- This is a **real-time strategy game** (RTS), so game logic should account for unit management, pathfinding, resource gathering, building construction, and large numbers of entities — adapted from the Quake 2/3 entity/server model where applicable.

### Documentation Discipline

- **Documentation is part of the task, not optional cleanup.** Any fact that required looking through code, authoritative game data,
  runtime logs, history, issues/PRs, or external references must be written into reusable agent-facing documentation before finishing.
- Capture the answer a future agent would otherwise have to reconstruct: ownership and data flow, schema/field meanings, defaults and
  sentinels, lookup chains, version differences, exact diagnostic commands, confirmed root cause, and misleading approaches to avoid.
- When implementing or changing a feature, add or adjust agent-friendly documentation if the change introduces a new workflow, tool,
  convention, subsystem, or non-obvious constraint.
- Put durable documentation under `docs/`: shared workflows at `docs/`, engine architecture at `docs/architecture/`, and game material at `docs/games/warcraft-3/`.
- Keep AGENTS.md as a concise index and rule set. Detailed workflows and reference material belong in dedicated files.
- Keep documentation concise and actionable — prefer command examples and file paths over prose.
- **Populate docs as you go.** Do not leave findings only in conversation context, terminal output, or code comments. If no document
  exists for the subsystem, create one.
- Add every new dedicated document to [docs/reading-map.md](docs/reading-map.md) and the nearest index (a game `readme.md` or an architecture index) and add
  cross-links from adjacent workflow/reference documents when that makes the knowledge easier to find.
- Follow [docs/documentation-guide.md](docs/documentation-guide.md) for what to capture, where to put it, and the completion checklist.
- **Before finishing any diff that touches `common/`, `renderer/`, `client/`, or `server/`**, re-read every
  new enum member, macro, and struct field you added. If any symbol name contains a race, faction, unit, or
  spell name from a specific game's fiction, stop and move it into `games/<game>/` — see
  [docs/architecture/server-selected-effects.md](docs/architecture/server-selected-effects.md).

### Protocol and save stability

- **Network wire format stays bit-compatible unless explicitly approved.** Network flags and message layouts remain unchanged. Save formats follow the strict rejection policy above; bump their version when their contract changes. State network and save-format impact separately in the PR description.
- **One save version per pull request, numbered when it merges.** A branch that changes the save takes `dev`'s `save_version` + 1 (native and browser, `g_save.c`) and its paragraph in [save/load](docs/games/warcraft-3/save-load.md). When `dev`'s number moves under an open pull request, leave the branch alone: renumber once, in the merge of `dev` that precedes its own merge ([Pull requests](#pull-requests)), keeping both paragraphs.
- **Note the baseline before fixing.** Run `make test` first and record pre-existing failures. Write each new test before its fix and confirm it fails.
- **Build the matrix.** When a change sits behind a `DEBUG`-style define, build with and without it; CI covers the rest.
- **Docs move with code; plans do not survive.** Fold durable plan content (target model, constraints) into the subsystem doc, delete the plan file, fix its links, and grep for other references. Update coverage docs to list only what the subsystem doc still calls remaining, and check adjacent docs (construction, race mechanics, save/load, JASS) for stale statements.

### GitHub Issues

- Before creating a GitHub issue, check available labels with `gh label list`.
- When creating issues, assign appropriate labels (e.g. `enhancement`, `bug`, `renderer`, `ui`).
- If a needed label doesn't exist, create it first with `gh label create`.
- Keep issue titles at most 80 characters.

### Browser platform

Browser engine build/run steps and current limitations are recorded in
[Browser run guide](docs/platform/browser-run.md) and
[Browser platform](docs/platform/browser.md). The foundation smoke test is not
the Warcraft III runtime. Keep browser adapters outside the universal client
and game simulation modules.

## Build and verify

Linux needs the packages in [tools/ci/apt-packages.txt](tools/ci/apt-packages.txt) (CI installs exactly that list;
`tools/ci/Dockerfile` bakes it into an image when a matching container helps). Retail data is never in the
repository: put the path of your own Warcraft III folder (with `War3.mpq` and `War3x.mpq`; 1.29.2 Legacy is the
reference) into the git-ignored `.wc3data`, or set `WC3DATA`.

| Command | What it does |
|---|---|
| `make -j build` | Debug build of `build/bin/openwarcraft3`, libraries and tools. `BUILD=release`, `FFMPEG=1` (movies and music), `MSAA=0/2/4/8`; `make clean` after changing a flag |
| `make test` | Every suite (unit, engine, fixture MPQs, UI, JASS, renderer); JUnit reports in `build/tests/junit/` |
| `make test-<suite>` | One suite, e.g. `test-core`, `test-commands`, `test-menu`, `test-wc3-engine`, `test-jass-build` |
| `make lint` | Repository checks with ratcheting baselines in `tests/lint/` |
| `make lint-update` | Rewrite the baselines after fixing findings (they may only shrink) |
| `make WERROR=1 ...` | Warnings are errors, as in CI |
| `tools/oww.py build [build\|test\|lint\|release]` | The same, answering with only the complaints |
| `tools/oww.py shot [START] [--roc] [--frame N]` | Hidden-window run with your data; captures one frame and prints the picture's path and the log lines that matter |
| `tools/lan_pair.py --guest native\|wine\|ssh:USER@HOST` | A LAN game between this machine's host and the guests: browser join, map download, Start gate, spawn, a screenshot from each. `--rejoin` then kills the first guest mid-game (SIGKILL), restarts it and rejoins through the LAN list, and checks it controls its units again |
| `make run`, `make run-roc`, `make run-map MAP=...` | Play with `WC3DATA` |

`tools/oww.py shot` takes `menu`, any `menu_<scene>` command, or a map path (`Maps/(4)LostTemple.w3m`,
`Maps/Campaign/Human01.w3m`); 60 frames are about one second (menus settle by 360, maps by 900). Any scripted run
needs `+set cl_camera_edge_scroll 0`: with the mouse outside the window the camera scrolls into the fog of war and
the world looks black (oww and lan_pair set it). A running game takes console commands from the file named by
`com_cmdfile` (`click <Frame>` works with `OWW_UI_TEST=1`). The project MCP
server in [.mcp.json](.mcp.json) (`tools/oww_mcp.py`) offers `build` and `shot` as tools and returns the picture
inline; prefer it to hand-rolled launches. Read the picture before saying a visual change works.

### Lint

`make lint` runs `tools/lint.py`. Checks without a baseline must report nothing: conflict markers, banned files
(retail data, binaries), foreign games, Python that doesn't compile, malformed `changelog.d/` entries. Checks with a baseline in `tests/lint/` only
ratchet down: a new finding fails, and a fixed one fails until `make lint-update` drops it from the baseline.

| Baseline | Holds back |
|---|---|
| `doc-paths.txt` | Repository paths and relative links in Markdown that point nowhere |
| `file-size.txt` | `.c` files over 1000 lines, `.h` over 400 |
| `function-size.txt` | C functions over 120 lines |
| `headers.txt` | Headers that don't compile on their own |
| `large-files.txt` | Tracked files over 1 MiB |

Don't add to a baseline to get a change through. Split the function, include what the header uses, fix the link.

### Change → checks

Run the narrow check for what you touched, and the reproducer test first (see Test discipline). CI runs everything
on every push.

| Change | Run | Look at |
|---|---|---|
| Game rules, abilities, AI, JASS natives | the new reproducer, `make test-wc3-engine`, `make test-jass-build` | the assertion that failed before the fix passes |
| Network messages, snapshots, lobby | `make test-core test-server-net`; bump `BZ_PROTOCOL_VERSION` if the wire changed | PR states network impact |
| LAN play, map transfer, cross-OS | `make test-server-net test-commands`, then `tools/lan_pair.py --guest native` (add `--guest wine` with a Windows build and `--guest ssh:USER@HOST` for another machine) | every check `ok`; the screenshots in `build/lan/<time>/` show each player's base |
| LAN rejoin, timeouts, held slots | `make test-server-net`, the `client_rejoin.*`/`client_session.*` and `wc3_jass_map.lan*` engine tests, then `tools/lan_pair.py --guest native --rejoin` | every check `ok`; `Host-while-away.jpg` shows the game going on, `*-after-rejoin.jpg` the guest back at its base |
| Saves | the save/load suites in `make test-wc3-engine` | save version bumped if the format changed |
| Client UI, FDF, menus, canvas | `make test-menu test-ui-canvas`, then `tools/oww.py shot menu_<scene>` | the picture against retail |
| Renderer, shaders, models, terrain | `make test-renderer-model test-renderer-frame test-mdx-ui`, then a shot of a map | the picture; FPS line |
| Map loading, campaign flow | `make test-wc3-map-launch`, then `tools/oww.py shot Maps/Campaign/<map>.w3m` | log has no errors; picture in game |
| Archives, MPQ, filesystem | `make test-mpq-compat test-commands` | |
| Main loop, anything the server thread and the client share | `make test-renderer-frame test-commands test-server-net`; ThreadSanitizer run ([threads](docs/architecture/threads.md)) | client paths into `server/` call `Com_ServerWorkerJoin` |
| Build flags, Makefile, new files | `make clean && make WERROR=1 build`, then the same with `BUILD=release` (its `-O2` adds warnings such as unchecked `fread`), `make lint` | no warnings; new files have doc/layout rows |
| Tools (`tools/*.py`, `*.sh`) | `make lint` (Python compiles), `shellcheck --severity=warning <file>` | |
| Docs only | `make lint` (doc-paths) | links resolve; no build needed |
| CI workflows | push; CI runs actionlint | |
| Map browser, map site parsing, HTTPS client | `make test-mapsite test-update test-menu`; a changed screen or download gets the feed or live run in [docs/map-browser.md](docs/map-browser.md#testing) | the screen's picture; `mapsite:` log lines say where maps went |
| Updater, release packaging | `make test-update test-update-manifest test-changelog test-linux-media-release test-menu`, `dist-scripts/<os>/package.sh` ([what a release holds](docs/releasing.md#what-a-release-holds)); a changed download or install path also gets the local-feed run in [docs/updates.md](docs/updates.md#testing) | the log reaches `is the newest release` on the new version |
| Release | the release skill ([.claude/skills/release/](.claude/skills/release/SKILL.md)) | |

### CI is the gate

[`.github/workflows/ci.yml`](.github/workflows/ci.yml) runs on every push to `main` and `dev` and on every pull
request, as parallel jobs: shellcheck and actionlint, `make lint`, a strict docs build (`mkdocs build --strict`), a
`WERROR=1` Linux debug build with `make test`, a `WERROR=1` Linux release build, and a `WERROR=1` Windows (MSYS2)
release build with its DLLs bundled, then `make test-windows` ([the suites that pass there](docs/windows-build.md#tests-on-windows)). CI's compilers (Ubuntu 24.04's GCC 13, MinGW) warn in places a newer local GCC
doesn't, so a green local build can still fail there: read the job log and fix the warning, never silence it with a
flag. Apt packages come from the Actions cache (`.github/actions/linux-deps`) and MSYS2 packages from setup-msys2's
cache. A pull request that only touches docs (`docs/`, `*.md`, `mkdocs.yml`, issue templates) skips the three
builds; lint and the docs build still run. CI never has game data; shots stay local. Push and let CI run the full
matrix rather than holding a branch back for a local full run; read the failing job's log and fix forward.

### Long commands and round trips

- Commands over about 30 s (`make test`, release builds, map shots) run in the background with output in a file
  under `build/`; read the result when they finish instead of polling with `sleep`.
- Batch independent reads and searches into one round trip.
- `+com_frame_limit N` makes any manual launch exit by itself; `-com_fast_forward` runs simulation ticks without
  wall-clock pacing for AI and long-simulation diagnostics (never for rendering or input checks).
- A handoff says what changed and what ran, with the commands.

## Pull requests

- **Branches.** `dev` is the integration branch; every pull request targets `dev`, Dependabot's included. `main` only
  moves by fast-forward from `dev` at a release, and each release is an annotated tag `vX.Y.Z` on `main`.
- **Commits** carry only the author (no Co-Authored-By). A commit message is one plain sentence saying what changed
  and why, e.g. "lan_join.c: check snprintf's result so long folder paths are dropped instead of truncated".
- **Each pull request** adds its entry as its own file, `changelog.d/<topic>.md`
  ([changelog.d/README.md](changelog.d/README.md)): a bold lead sentence, then a player-facing line or two. Never
  into `CHANGELOG.md`: one shared file put every open pull request into conflict at every merge.
- **Description** is short and shows the change ([docs/pull-requests.md](docs/pull-requests.md) has the template):
  a line or two on what a player sees change, with `Fixes #N` once per issue; **See it**, a Before | After table of
  whole frames from the same scripted run (a Retail 1.29.2 column when matching retail is the point, a GIF for
  motion), the pictures on the orphan branch `pr-media` under `pr-N/` and embedded by raw URL pinned to its commit;
  a ticked **Checked** list; one line of **Network and saves**; follow-ups if any. The mechanism (root cause, design,
  file by file) stays in the commits and docs. Describe the problem and the behavior now; don't justify a change by
  comparison with other engines.
- **`dev` moving is not an event.** An open pull request is not brought up to date, re-tested or re-reviewed
  because something else merged, and nobody tells working agents that `dev` moved. A branch meets current `dev`
  once, when it merges.
- **Merging.** When CI is green, the agent that opened the pull request merges it:
  `gh pr merge N --merge --match-head-commit <sha>`, never `--auto`, never squash. Before that, once:
  `git fetch origin dev`, then merge `origin/dev` into the branch (never rebase) only if GitHub reports a conflict
  (`gh pr view N --json mergeable`) or `dev` has since changed a file the branch changes
  (`git diff --name-only HEAD...origin/dev` against `git diff --name-only origin/dev...HEAD`); push and let CI run
  on the result. Otherwise merge as it is, however far `dev` has moved. Do not merge onto a red `dev` unless the
  pull request is its fix; if `dev`'s own CI run goes red after your merge, fix forward at once. Several PRs:
  merge in dependency order, one at a time ([how](docs/pull-requests.md#merging)).
- **Releases** follow the release skill: `python3 tools/changelog.py release X.Y.Z` folds `changelog.d/` into
  `CHANGELOG.md` as `## X.Y.Z (YYYY-MM-DD)`, fast-forward `main` to
  `dev`, tag `vX.Y.Z`; [`.github/workflows/release.yml`](.github/workflows/release.yml) builds the Linux and Windows
  archives with that version baked in and publishes them with `update.json` and `SHA256SUMS.txt`, which every copy's
  updater reads ([docs/releasing.md](docs/releasing.md)). Versions are `0.MINOR.PATCH`: minor for features, patch
  for fixes.

## Owner decisions

- 2026-12-01: Fork of OpenRealm, renamed **Open Work Work**; **Warcraft III only** (World of Warcraft and StarCraft II
  removed); **independent** of upstream (upstream fixes are ported by hand when wanted, not merged); **dev + pull
  requests**, with releases fast-forwarding `main`. The executable keeps its name `openwarcraft3` for now.
- 2026-12-02: Open Work Work gets **its own map editor** ([docs/editor.md](docs/editor.md)), started from **one
  launcher** that grows out of the first-run setup and shows at every start with Play and Editor side by side;
  updates live in the launcher only; the editor is a module (`libeditor`) built with **Nuklear** and ships from
  its version 1.
- 2026-12-03: The editor **reimplements World Editor 1.29.2 from its own data**, as the engine does the game: windows
  from `WorldEditLayout.txt`, texts from `WorldEditStrings.txt`, palettes and brushes from `WorldEditData.txt`, Object
  Editor fields from the `*MetaData.slk` tables, icons from `ReplaceableTextures\WorldEditUI`; no geometry or UI text
  in C. Nuklear only draws. No recompilation of `World Editor.exe`.
- 2026-12-06: The JASS VM **supports the pre-1.24 return bug** (H2I and I2H through a handle table) so pre-1.24 maps
  such as DotA Allstars 6.61c and JDay play, a deliberate superset of 1.29.2, which refuses such scripts
  ([the JASS contracts](docs/games/warcraft-3/custom-map-script-contracts.md#jass)).
