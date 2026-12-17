# Code Patterns That Work Well

Patterns observed across the codebase that are consistently good. Reference these when writing new code.

## File-shaped structs with trailing arrays

An MDX key track (`mdxKeyTrack_t` in `games/warcraft-3/renderer/mdx/r_mdx.h`) is one allocation: a fixed header followed by a trailing `values[]` array that `ReadKeyTrack` fills with a single read. Read the blob once, validate dimensions, keep the pointer. No per-element decoding, no parallel arrays to keep in sync.

```c
typedef struct {
    uint32_t width, height;
    uint8_t cells[];
} terrainData_t;
terrainData_t *td = (terrainData_t *)ri.FS_ReadFile(path, &size);
// validate: sizeof(header) + width*height == size
```

Zero intermediate allocations. Zero pointer chasing during draw.

## Read-whole-file → archive-from-memory

The WC3 map loading pattern (`CM_ReadMapInfo` in `games/warcraft-3/common/world_strings.inc`): read the outer `.w3m`/`.w3x` file once into a buffer, then open that buffer as an MPQ archive via `SFileOpenArchiveFromMemory`. All subsequent reads decompress from that pointer. When done, close the archive handle, free the outer buffer once. No repeated file opens, no seeking.

**When to use:** any format that wraps a container (W3M/W3X, MPQ, ZIP, any archive-inside-a-file).

**When not:** single flat files like BLP textures — just read and parse directly.

## Pointer-walk parsers with uint8_t const *

`W3E_DecodeVertex` decodes packed terrain records straight from a `uint8_t const *` buffer, and the MDX loader walks its chunk tree through a `sizeBuf_t` cursor over the loaded file. No re-reading, no intermediate buffers, no fseek. This works identically with heap pointers and mmap'd pointers.

```c
// ReadMaterialLayer pattern: walk tagged blocks in place
while (MSG_Read(buffer, &blockHeader, 4)) {
    switch (blockHeader) {
        case ID_KMTA: ReadKeyTrack(buffer, TDATA_FLOAT1, &layer->alpha); break;
        default: PrintTag(blockHeader); break;
    }
}
```

## Quake-style resident model registration

`renderer/r_model.c` owns the filename-to-model registry. A cache miss asks the active game renderer to load one file-shaped model;
a case-insensitive hit returns that same resident pointer. Missing-model placeholders are cached too. Individual release calls drop
caller ownership, while registration sequence marks and shutdown provide the actual release points. Model formats do not add a second
appearance, outfit, or decoded-array cache; textures remain separately registered by filename.

## Hidden-header allocation for free-function dispatch

`FS_MmapFile` stores metadata (size, flags) in 16 bytes before the returned pointer. The free function reads this header to decide which deallocation strategy to use (munmap vs MemFree). This keeps the API surface clean — one allocate function, one free function, no side-channel.

Used also in the UI pool allocator and renderer shader caches where mixed allocation sources need a single free path.

## Table-driven parsing for keyed/text formats

The FDF layout engine (`stb_fdf.h`) and SLK tables (`stb_slk.h`) use DDX-style schema tables + generic loop dispatch:

```c
static const struct field_s {
    char const *name;
    ptrdiff_t   offset;
    int         type;
} fields[] = {
    { "Width",  offsetof(frameDef_t, Width),  FLOAT },
    { "Height", offsetof(frameDef_t, Height), FLOAT },
    { "Text",   offsetof(frameDef_t, TextStorage), TEXT },
};
// then one generic loop: for each token, walk table, dispatch by type
```

No manual `if/else`, `strcmp` ladders, or ad hoc token handlers. Adding a field is one table entry.

- **WC3 FDF (`games/warcraft-3/common/stb_fdf.h`)**: `fdf_parseItem_t items[]` and `fdf_parse_class_t classes[]` use `FDF_F(field, type)` descriptors with typed conversion callbacks (`FDF_ParseFloat`, `FDF_ParseVector2`, `FDF_ParseColor`, etc.).

Treat the table as a grammar, not merely a lookup optimization. Ordinary scalar productions use `{ name/column/tag, offset, type, count/flags }`; nested, repeated, versioned, or context-sensitive productions use explicit callbacks referenced by that grammar. Keep data-layer merging and inheritance after decoding so an absent field remains distinguishable from an authored zero.

Parser descriptors share `bzFieldType_t` from `common/shared.h`. These values describe conversion and destination-storage contracts, not source syntax: SLK's `STB_SLK_STR` aliases pointer-valued `BZ_FIELD_CSTR`, while the campaign fields in `games/warcraft-3/menu/screens/single_player.c` use bounded inline `BZ_FIELD_CHAR_ARRAY`. The source parser remains responsible for little-endian reads versus textual conversion and must reject shared types it cannot decode. Shader descriptors use the same table pattern but keep `uniformType_t`; samplers, GLSL matrix forms, precision, and `glUniform*` dispatch are a GPU ABI rather than parser field types.

### Audit targets

The remaining high-confidence manual grammars are bounded and should be converted when their subsystem is touched:

- `games/warcraft-3/menu/screens/single_player.c`: scalar campaign keys; keep indexed mission/file productions specialized.
- `games/warcraft-3/game/hud/hud_unit.c` and `tools/mpqtool.c`: direct string-to-value maps.

Do not mechanically table-drive ordinary control flow, two-way checks, or binary productions whose meaning depends on previously decoded context. The table must clarify the format grammar rather than hide it behind generic callbacks.

## format-driven parsing with sscanf

For data with known delimiters (comma-separated vectors, SCN strings, config values):

```c
sscanf(token, "\"%79[^\"]\"", name);
sscanf(token, "%f,%f,%f", &x, &y, &z);
```

Not character walking, not separator loops. The format string IS the parser.

## Intrusive typed components over fixed pools

WC3 attaches optional per-entity records to `edict_t.components` instead of adding one pointer per behavior. Each record
type puts a `component_t { uint32_t id; component_t *next; }` header first. One X-macro row in `G_COMPONENTS` describes a
component completely, and every table, accessor and save section is expanded from it:

```c
X(22, RESEARCH, research, Research, research_t, LIFECYCLE_POOL_CAP, scalar_pool_fields)

construction_t *site = G_GetConstruction(building); /* NULL-safe read, never allocates */
research_t *study = G_AddResearch(item);            /* typed, idempotent attach */
G_FreeResearch(item);                               /* unlink, then release the slot */
```

The expansion statically asserts a nonzero ID and `offsetof(type, component) == 0`, and the registry is a switch over
the rows, so a duplicated ID is a duplicate case label. Typed adders return the record type, so a caller cannot pair a
type with another row's ID; the untyped add and the per-type allocators stay private to `g_pool.c`.

IDs name exact layouts. They are not class or family masks, and they are separate from authored rawcodes. Lookup walks a
short list, so cache the pointer once per operation and re-read it after any call that may release the record. Test
builds overwrite released slots with `0xa5`, so a pointer held across a release faults in the suite instead of reading
stale data. Saves write the payload with its ID and clear the link; restore checks the ID and reattaches. Details:
[pooled entity state](games/warcraft-3/pooled-entity-state.md).

## Function tables for cross-module boundaries

Renderer ↔ Game ↔ UI boundaries use function tables (`ri.*`, `gi.*`, `mi.*`). Each module exports a `*_GetAPI(import_t)` function. This is the Quake 2/3 pattern — no direct includes across module boundaries, no global function calls.

```c
// Renderer receives:
refExport_t R_GetAPI(refImport_t imp) { ri = imp; return re; }
// Then calls ri.FS_ReadFile, ri.Cvar_Get, etc.
```

## Unity source ownership

Game libraries compile selected `.c` files as unity builds, split into [parallel shards](build-and-renderer-platforms.md#parallel-unity-shards). A function included from a shared implementation must have one owner in the module even when a game needs different empty-data behavior; do not define a parallel stub with the same name in a game file. Every source compiles on its own: a prototype, type or macro two files share lives in the owning header, never in the earlier file of the unity order (`make check-standalone`).

## Static utils in nearby headers

Pure, reusable local helpers go in a small header as `static` functions (e.g., `games/warcraft-3/common/war3map_vertices.h`). Subsystem-owned helpers that touch globals stay in the `.c` file that owns that state. No dedicated header for a single tiny helper.

## flags & FLAG — implicit bool

```c
if (flags & FLAG)       // not: if ((flags & FLAG) != 0)
if (ent->flags & EF_DEAD) return;
```

## Pointer + count arrays (ARRAY macro)

A pointer and its element count are one unit, not two loose variables. Declare them with `ARRAY(type, name)`, then read the count and iterate through the macros — never touch `name##_count` directly:

```c
typedef struct { ARRAY(vec3_t const, vertices); ARRAY(uint16_t const, indices); } chunks_t;
// expands to: vec3_t const *vertices; uint32_t vertices_count; uint16_t const *indices; uint32_t indices_count;

FOR_EACH_ARRAY(uint16_t const, idx, chunks.indices)   // pointer loop
    draw_vertex(chunks.vertices[*idx]);

FOR_LOOP(i, ARRAY_COUNT(chunks.indices))          // index loop when i is needed
    emit(chunks.indices[i], i / 3);

if (IS_ARRAY_EMPTY(chunks.vertices))               // NULL pointer OR zero count
    fail();

ri.MemAlloc(ARRAY_COUNT(chunks.vertices) * sizeof(*chunks.vertices));
```

`ARRAY_COUNT(name)` reads the paired count; `IS_ARRAY_EMPTY(name)` tests both pointer and count; `FOR_EACH_ARRAY(type, it, name)` walks elements by pointer; `FOR_LOOP(i, ARRAY_COUNT(name))` covers index-based iteration. The macros live next to `FOR_LOOP`/`FOR_EACH` in `common/shared.h`.

## Enum over multiple booleans

```c
typedef enum { CLIENT_UI_GAME, CLIENT_UI_LOADING, CLIENT_UI_CINEMATIC } client_ui_state;
// avoid separate bool fields for mutually exclusive states
```

## Server-authored UI state via STAT bits

`playerState_t.uiflags` bitmask controls which UI layers are visible. The server sets bits, the client checks them. No client-side game-mode `if` ladders, no hardcoded level names.

## UI: log once, keep going

```c
static cstring_t last_missing = NULL;
void warn_missing(cstring_t path) {
    if (last_missing != path) { fprintf(stderr, "UI: missing %s\n", path); last_missing = path; }
}
```

One warning per unique asset, then placeholder fallback. No per-frame spam, no silent skips.
