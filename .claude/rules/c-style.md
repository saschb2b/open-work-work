---
paths:
  - "**/*.c"
  - "**/*.h"
---

# C code: style and structure

For every C source and header in the repository. Claude Code and Antigravity (via `.agents/rules/c-style.md`) load this
file by themselves when opening one; any other agent reads it before changing C. The other rule files are listed in
[AGENTS.md](../../AGENTS.md#rules-by-path).

## Style

- Follow the C coding style used in the Quake 2 source code (id Software style).
- Use the same patterns for module organization, data structures, and naming conventions as in Quake 2.
- Prefer simple, flat, and data-oriented design over complex object-oriented abstractions.
- Keep the code readable, compact, and close to the metal — minimize unnecessary indirection.
- **Write as little code as possible.** Prefer smart tricks and reuse of existing code over writing new functions. When Quake code style leads to verbose vertical expansion, override it with denser, shorter forms: pack related statements on one line, use ternary/comma for conditional side effects, omit braces for single-statement bodies, and collapse trivial helpers into one-liners.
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

## Types and pointers

- Name struct typedefs in lower camel case with a `_t` suffix, such as `portraitFog_t`.
- Write struct pointers directly as `portraitFog_t *value` or `portraitFog_t const *value`. Keep `const` after the type name and the `*` beside the variable name.
- Use `<stdint.h>` widths and `<stdbool.h>` booleans. Do not add WinAPI-style integer or `LP`/`LPC` pointer aliases.
- `string_t`, `cstring_t`, and `handle_t` are the existing named aliases for strings and opaque handles.

## No hacks, no hidden errors

- **No hacks. No silent fallbacks. No hiding errors.** Every implementation must have a solid reasoning. If a shortcut is taken, mark it with `/* HACK: */` or `/* TODO: */` and explain *why* the proper fix is not yet possible. Never demote, drop, or silently skip unresolved data — instead, log it with `fprintf(stderr, ...)` so future debugging reveals the gap. Demotion (e.g. `FT_TEXTURE → FT_FRAME` for unresolved resources) hides the real problem; the resource should be found and resolved, not discarded. This rule extends to every stage of the rendering pipeline: when a resolved path fails to load (`R_LoadModel` returns NULL), loads the wrong type (not `ID_43DM`, missing `.m3`), or is dropped for any other reason, log it to `stderr` before the `continue`/`return` — do not silently discard. The same applies to map-load resolution failures (CTile, cliff, object models): log each unresolved item by name so the gap is visible in a bounded run without requiring a manual dump call.
- **Do not add fallbacks for behavior the authoritative data can resolve correctly.** Read the actual source of truth (MPQ/DBC files, map data, server tables, layout files, or format metadata) and fix the lifecycle or module boundary needed to consume it. For example, resolve an AzerothCore numeric map ID through the client `Map.dbc`; do not substitute a default map name, guess a path, or maintain a parallel hardcoded ID-to-name table. A fallback is acceptable only when the authoritative source genuinely lacks the value, and must be explicit, logged, and documented with the reason.
- **Never leave debug logs in production code.** The only `fprintf(stderr, ...)` calls that belong unconditionally in source are lifecycle messages ("loading map %s", "R_Init") and genuine errors/warnings. Investigative logs added while tracing a bug must be removed when the fix lands. If a log is still needed because the feature is in-progress, define one `SUBSYSTEM_LOG(...)` macro in the subsystem's common header (`stderr` with a `"PREFIX "` tag under `<GAME>_DEBUG_<SYSTEM>`, `((void)0)` otherwise) and replace every `#ifdef` block with it; never let an `#ifdef` change control flow. Keep one trace per stage (init, datagram, cache rebuild, growth tick); delete per-element traces, world dumps, and counter helpers nothing else uses. Never commit bare per-call trace logs (e.g. printing every trigger fire, every unit order, every tile resolve) outside such a guard. To look at values while investigating, do not add a log at all: `tools/oww.py trace SUITE PATTERN --at FILE:LINE [FORMAT] EXPR...` prints them at that line under gdb, without an edit or a rebuild ([print values without editing code](../../docs/diagnostic-tools.md#print-values-without-editing-code)).
- **Use `git blame` when investigating history.** When a value, macro, or code path seems wrong, use `git blame` or `git log -p -S <pattern>` to find when and why it was introduced. The commit message and diff often explain the original intent, distinguishing a deliberate trade-off from an accidental value or copy-paste left-over.
- **`git blame` before changing existing struct/API fields.** Understand why a field exists and what trade-offs were made before changing it.

## Data, parsing and tables

- For trusted binary game data, prefer memory-mapped/file-shaped structs with trailing arrays wherever possible. Read the blob, allocate/copy it as one block if ownership is needed, and point consumers at that struct instead of decoding, cropping, or post-processing into parallel runtime arrays.
- **Always use DDX-style schema tables to load structures from keyed, columnar, or tagged data** such as XML, FDF, catalogs, DBC, CSV, and chunked files. Define the grammar as data first (`{ name/column/tag, offsetof(struct, field), type, count/flags }`), then run one generic parser over it. Custom code is reserved for genuinely nested, repeated, versioned, or context-sensitive productions and must hang off the schema as a callback or explicit special production, not replace scalar field tables with `if`/`else` chains.
- Use `bzFieldType_t` from `common/shared.h` for shared parser conversion/storage contracts. Keep pointer-valued `BZ_FIELD_CSTR` distinct from bounded inline `BZ_FIELD_CHAR_ARRAY`, and use explicit color channel-order types. Source readers still own byte order, token conversion, bounds, and accepted subsets. Shader descriptors follow the same table pattern but retain renderer-owned `uniformType_t`, because that enum specifies GLSL declarations and `glUniform*` ABI rather than file/text decoding.
- Prefer format-driven parsing when the data has a fixed syntax. Use `sscanf(text, "%f,%f,%f", ...)` instead of hand-writing character walkers, separator loops, and ad hoc token logic. Every `%s`/`%[...]` width must equal the destination capacity minus 1 (e.g. `%255[^\r\n]` for a 256-byte `PATHSTR`/`MAX_PATHLEN` buffer); never scan a wider field than the buffer holds. Extract line parsing into a pure function and test it with an oversize line plus a sentinel byte after the buffer; drop unused `%n`.
- Do not bury schema in manual `if`/`else` or `switch` ladders when a compact table can describe the same work. Treat descriptor tables as the parser grammar and single source of truth; adding an ordinary field should require one table entry, not a new branch.
- **Never write a `strcmp`/`strcasecmp` ladder to map a string to a value when a config table (array of `{ name, value }` structs + a lookup loop) could be used.** A table stays the single source of truth and can be shared across modules. Keep such tables in a game's `common/` header so renderer/game/ui all resolve the same mapping.
- **Always use FOURCC values for four-character tags/magics.** Never compare against raw four-char string literals (`memcmp(tag, "MDLX", 4)`). Define named constants with `MAKEFOURCC('T','L','O','M')` (or the reversed `ID_*` form in `common/shared.h`) at the top of the file or in the owning header, then compare them as `uint32_t` values. Four-char literals are magic numbers in disguise: they scatter the same tag across modules and hide the endian/byte-order contract. When the on-disk tag is stored reversed (e.g. a chunk tag read as `"XLDM"` for `MDLX`), name the constant after the reversed bytes actually compared, or add a comment mapping it to the canonical tag.

## Structs, helpers and reuse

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

## What to avoid

- Do not introduce helper variables just to name an intermediate result if the expression is already readable inline.
- Do not add blank lines between short, related statements.
- Do not split a declaration and its first assignment onto separate lines.
- Do not add null-pointer or function-pointer guards before calling cross-module API functions (`ui.*`, `re.*`, `s.*`, etc.). These are guaranteed to be set at init time.
- Treat every cross-module API entry point as mandatory. Call `ui.*`, `re.*`, `s.*`, and game/server import callbacks directly; never add `if (api.Func)` guards that mask an incomplete API table or hide an initialization bug. Do not introduce generic named-command callbacks such as `GameCommand`; use a dedicated numbered `svc_*` message and typed handler for each protocol event.
