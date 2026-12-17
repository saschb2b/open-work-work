---
paths:
  - "**/*.c"
  - "**/*.h"
---

# C code

## Style

- Follow Quake 2 organization and naming. Keep code flat, compact and data-oriented. Reuse before adding.
  Avoid indirection, redundant locals and blank lines between related statements. Initialize at declaration.
  Group adjacent same-type declarations when clear. Prefer short readable expressions, including ternaries.
- Aim for 120 columns. Keep calls on one line even if longer. Group more than three parameters in a
  `drawThing_t` or `thingParams_t`. Put single-statement functions on one line. Omit braces for single-statement
  if/else/while bodies. Start control-flow keywords on their own line.
- Use snake_case for functions and variables, ALL_CAPS for constants/macros and `BZ_` for project-private
  macros, binding helpers, environment switches and namespaced constants. Prefer clear 4–8 character field
  and variable names. Preserve external API and schema spelling.
- Document enum/struct purpose, owner and consumers, including non-obvious lifetimes and units. Comment why
  before nontrivial functions. At a fix site explain the old behavior and why the fix works. Every numeric
  define needs a trailing `//` with units, rationale and use. Update it with the evidence for value changes.

## Types and pointers

Use lowerCamelCase typedefs (`portraitFog_t`), `type_t *p` or `type_t const *p`, stdint widths, stdbool and
existing `string_t`, `cstring_t`, `handle_t`. No new WinAPI integer or LP/LPC aliases.

## No hacks, no hidden errors

- Check history with `git blame` or `git log -p -S` when investigating suspicious values. Blame existing
  struct/API fields before changing them.
- Consume authoritative data through the correct lifecycle and boundary. Never guess a default, demote
  unresolved types or duplicate a data mapping. Log each unresolved, wrong-type or dropped resource by name
  to stderr before skipping, including map loads and renderer stages. Only fall back for genuinely absent
  data. Mark workarounds and incomplete paths `/* HACK: */` or `/* TODO: */`, document why and log the gap.
- Keep unconditional logs to lifecycle, warnings and errors. Inspect values via
  [oww trace](../../docs/diagnostic-tools.md#print-values-without-editing-code) under gdb. Remove investigation
  logs. For unfinished features use one common-header `SUBSYSTEM_LOG(...)` tagged on stderr under
  `<GAME>_DEBUG_<SYSTEM>`, otherwise `((void)0)`. Never gate control flow. Keep one trace per stage,
  remove per-element traces, dumps and unused counters.

## Data, parsing and tables

- For trusted binary data prefer mapped file-shaped structs with trailing arrays. Copy as one block when
  ownership requires it. Avoid parallel representations.
- Keyed, columnar and tagged formats use DDX descriptor tables (key, offset, type, count/flags) and a
  generic parser. Ordinary fields take one row. Reserve callbacks/special productions for nesting, repetition,
  versions and context. Use shared `bzFieldType_t` in `common/shared.h`, distinct pointer `BZ_FIELD_CSTR`
  and inline `BZ_FIELD_CHAR_ARRAY`, explicit color order. Readers own byte order, conversion, bounds and
  accepted subsets. Shader tables retain renderer `uniformType_t` for GLSL and glUniform ABI.
- Prefer format-driven parsing such as sscanf. Bound every %s and scan set to capacity minus one. Drop
  unused %n. Extract pure line parsers and test oversized input with a sentinel after the buffer.
- Map strings via name/value tables and a lookup loop, never comparison ladders. Share game mappings
  from the game's common header. Use named uint32_t FOURCC constants (`MAKEFOURCC` or reversed `ID_*`)
  for tags at file top or in the owning header. Name reversed bytes as compared or comment the mapping.

## Structs, helpers and reuse

- Put file-scope types and arrays before functions. Use designated `MAKE(type, .field = value, ...)` or
  compound literals, including nested aggregates. Leave omitted fields zeroed. Group related fields and
  repeated shapes with anonymous structs. Use enums for alternatives and uint32_t flags for independent
  bits. Test `flags & FLAG` directly.
- Use `ARRAY(type, name)` for a pointer/count pair. Only use `ARRAY_COUNT`, `IS_ARRAY_EMPTY` and
  `FOR_EACH_ARRAY(type, it, name)` or `FOR_LOOP(i, ARRAY_COUNT(name))`. Never access `name##_count` directly.
  Put each descriptor/array entry on its own line except compact numeric or similarly short arrays.
- Deduplicate literals and logic. Put pure reusable static helpers in nearby existing headers, stateful
  helpers in their owning .c. Use whole vectors/colors and component loops/macros. Check shared Vector3,
  Matrix4 and Quaternion helpers first. Add missing reusable math in `shared/types/` and `shared/source/`.
- Call all cross-module APIs directly. No null guards masking incomplete initialization. Use numbered
  `svc_*` messages and typed handlers, never a generic named command.
- For unused short future hooks prefer commenting out with the warning and condition for restoration.
