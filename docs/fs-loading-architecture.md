# FS / VFS / MPQ Loading Architecture

MPQ sector method `0x08` (PKWARE DCL) is decoded through vendored Mark Adler `blast`, with bounded
output and error propagation. See [dependency provenance](vendored-dependencies.md#pkware-dcl-decoder-vendorblast)
and `make test-mpq-compression`. Retail listfiles and patch campaign tables can use this method;
without it, campaign enumeration can appear incomplete even when direct reads of some maps work.
The [parity launcher](https://github.com/saschb2b/open-work-work/blob/main/tools/parity/README.md#catalog-generation) generates its searchable campaign
catalog from these archives and optional loose-map metadata, without C map-name tables.

## Stack overview

`common/common.c` owns the full filesystem layer. All game code reads files through it.

| Function | Input | Output | Memory | Free with |
|----------|-------|--------|--------|-----------|
| `FS_ReadFile(name, &size)` | loose or MPQ path | `HANDLE` (heap) | `MemAlloc` + null terminator | `FS_FreeFile` |
| `FS_ReadFileQ3(name, **buf)` | loose or MPQ path | `int` size | same as above, Q3-style | `FS_FreeFile` |
| `FS_ReadLooseFile(name, &size, extra)` | loose-file only | `HANDLE` (heap) | `fopen/fread/MemAlloc` | `FS_FreeFile` |
| `FS_MmapFile(name, &size)` | loose-file only | `void *` | `mmap` backed by file | `FS_MunmapFile` |
| `FS_ReadFileAll(name, cb, ud)` | loose or MPQ path | none (callback) | same as FS_ReadFile | caller owns buffer in callback |
| `FS_OpenStream(name, &stream)` | loose or MPQ path, FS_ReadFile's order | `fsStream_t` (`FILE *` or MPQ handle, size) | none: `FS_ReadStream` reads any range, `FS_CrcStream` the CRC-32 in 64 KiB pieces | `FS_CloseStream` |
| `FS_CreateUserMap(path)` | `<home>/<path>.part` for writing | `FILE *` | written piece by piece | `FS_CloseUserMap(path, f, keep)`: rename into place or delete |

The LAN map transfer ([network](architecture/network.md#lan-map-transfer-protocol-27)) uses the last two, so neither
the host nor the joiner holds a map of hundreds of MB in memory.

`FS_CreatePartFile` also stages imported maps, saves and guest replays. Reject links and other non-file entries,
remove stale partial downloads, then create the new file exclusively. MINGW64's CRT rejected `fopen("wbx")`
even for a fresh path (#1107). Use `_open` with `_O_CREAT | _O_EXCL | _O_BINARY` on Windows and `open` with
`O_CREAT | O_EXCL` on POSIX. Wrap the descriptor as a binary stream without reopening the path. The
`user_maps` and `replay_list` command tests cover fresh transfers, retries, byte preservation and staging links.

`FS_ReadFile` tries MPQ archives first (`FS_OpenFile` → the in-tree `common/mpq.c` reader), then falls back to
`FS_ReadLooseFile`. `FS_OpenFile` consults an optional `FS_SetPriorityArchive` handle before `archives[]` — WC3
`CM_LoadMapFormat` mounts the open map MPQ there so sheet/INI loaders see map-imported members. Clear with
`FS_SetPriorityArchive(NULL)` on map teardown (`gi.SetPriorityArchive` from the game module).
A map stored inside another archive file (a custom campaign's `Campaigns\X.w3n\Map.w3x`) gets that file as a
second layer: `SV_Map` calls `FS_SetMapContainer(map)`, which opens the loose outer archive, and `FS_OpenFile`,
`FS_ReadFileAll` and nested paths search it after the priority archive and before `archives[]`; a map outside every
archive file and `SESSION_MENU` close it again (the game asks for the handle with `gi.AccessAsset(map,
`GAME_ASSET_CONTAINER)`, a mode of the asset service rather than an import of its own,
[w3n](games/warcraft-3/file-docs/w3n.md#how-open-work-work-plays-it)).
`GAME_ASSET_READ_HEAD` reads only a file's first `io->size` bytes (`FS_ReadFileHead`: the overlay, then
`FS_OpenStream`'s search, so an MPQ member inflates only the sectors it needs). The server's `GetModel`
(`g_model.c`) uses it for an MDX's `SEQS` chunk, the only part it parses: 4 KB first, doubled until the chunk or
the file is whole. A whole read of each new unit type's model was 28 ms of DotA 6.83c's 1:15 tick (#2167); its
192 model loads in the first 1,100 ticks took 66–72 ms of CPU and read 11.1 MB, now 6–8 ms and 0.7 MB (every one
of them fits the first 4 KB). The sequence tables are byte-identical either way.
`SFileOpenFileEx` also recognizes an archive component inside the requested path and can open
that file as a nested MPQ. Renderer textures and models resolve through `R_AssetCandidates` in this order: the
generic map-asset scope `<map/archive path>\<asset>`, then the game's optional archive layer
(`R_GameAssetCandidate`; WC3 returns `<tileset>.mpq\<asset>`), then the ordinary asset path. Keep the full nested path as the cache
identity; path-only caches otherwise let one map's imported resource satisfy a later map's lookup.
A nested path into a loose file that is neither mounted nor the campaign container (the map-asset scope's
`Maps\X.w3x\<asset>` for a map in the user folder) opens that file's archive once and keeps it in memory, keyed by
the file's time and size, until `FS_SetMapContainer` (`fsNestedOuter_t`). Before, each such lookup read the whole
file: every model and texture DotA 6.83c's creeps drew first read its 7 MB again, 0.46 s of CPU in one frame (#1268).

WC3 voice WAV sectors commonly use an encrypted mixed compression stream: the first sector is zlib (`0x02`), while
later sectors use adaptive Huffman followed by mono ADPCM (`0x41`; stereo is `0x81`). `common/mpq.c` applies
those methods in mask order. Returning the successfully decoded prefix is not a valid recovery: it leaves a valid
RIFF header with only one 4096-byte sector, which sounds like a sharply cropped syllable. Callers that request a
whole file must verify `bytesRead == SFileGetFileSize()`.

The Huffman stage (profile 7 is the only one WC3 audio uses) is an adaptive tree that changes only when an escape
(`257`) inserts a new byte value, about five times a 4 KiB sector. `Mpq_HuffDecode` looks up 8 bits at once in a
256-entry table per tree (`mpqHuffTree_t.peek`), filled lazily and invalidated by bumping `gen` on each insert, and
walks bit by bit only past the table or near the stream's end. The bit-by-bit walk alone took 3/4 of reading the
22 MB tileset ambient loops (`Sound\Ambient\<tileset>\<tileset>Day.wav` and `...Night.wav`), about 0.4 s each at
every map load. `mpq_huffman.wave_sectors_decode_as_the_bit_by_bit_walk_did` pins the output to the old walk's CRC.

`FS_Init` always mounts the resolved base `share/` dir as the built-in loose asset root (engine fonts at its
top level; game read-only defaults under `share/warcraft-3/`, installed from `games/warcraft-3/share/`). Mounted game
archives remain authoritative for all Blizzard paths.
`-data` and `extra_data` add further loose roots and archives after initialization.

## refImport_t FS surface

`client/tr_public.h` — `refImport_t`:
- `int (*FS_ReadFile)(name, **buf)` — Q3 style
- `void (*FS_FreeFile)(buf)`
- `void *(*FS_MmapFile)(name, *size)` — added 2026-08
- `void (*FS_MunmapFile)(ptr)` — added 2026-08

Wired in `client/cl_main.c` where `re = CL_GetRendererAPI(...)` is called.

### Mmap file hidden header

Every `FS_MmapFile` result has a 16-byte header before the returned pointer:
```
[mmap_size: uint32 | flags: uint32 | padding: uint64] [data...]
                                                 ^-- returned pointer
```

`FS_MunmapFile` reads the header to determine whether to `munmap` (mmap'd) or `MemFree` (fallback heap). **Do NOT mix with `FS_FreeFile`.**

## Resident caches

Textures and models remain lazy and use the renderer's loaded-resource cache; only assets that are actually referenced become resident. The texture registry is an unbounded session hash keyed case-insensitively by archive path; both successful loads and missing-path placeholders are registered. Do not cap it at the network `MAX_IMAGES` configstring count: renderer-local textures can outnumber it, and dropping later entries turns every draw into another MPQ search.

## Key invariants

- Never pass an `FS_MmapFile` result to `FS_FreeFile` — will `MemFree` an mmap'd address.
- Never pass an `FS_ReadFile` result to `FS_MunmapFile` — will `munmap` a heap pointer.
- MPQ's `SFileOpenArchiveFromMemory` does NOT free the backing buffer on close — caller owns it.
- `FS_MmapFile` is macOS/Linux only (no Windows implementation); callers handle the NULL fallback.

## Writer compatibility with classic Storm

Retail WC3 1.27b cursor audit maps exposed two writer defects that reader-only
round trips did not catch. Hash-table placement must use hash type **0**;
types **1/2** are the two filename comparison hashes stored in each entry.
Classic Storm probes from the type-0 slot and stops at an unused entry. Our
reader used to search the whole table, which masked incorrectly placed entries;
it now probes as Storm does (see [protected maps](#protected-maps)).

Compressed writer members now use 4096-byte sectors (header shift 3), an
`N+1` offset table, and a compression-method byte before each compressed sector.
An incompressible sector is stored verbatim, and the reader takes a sector at its full size as stored without
trying to inflate it: such a sector can begin like a compressed one (a map inside an archive whose inner file's zlib
stream falls on a sector's start), and inflating it gave the file back short
(`mpq_raw_sector.a_stored_sector_that_begins_with_a_zlib_stream_reads_whole`). An entire member is stored raw
when sector overhead would make it larger. The previous `SINGLE_UNIT` output
could be opened/found by the tested retail Storm but failed `SFileReadFile`.
The same extracted map contents load after correcting placement and using
classic sector storage. Neither the JASS source nor Wine's local-file setting
was the cause.

`make test-mpq-compression` includes `writer_retail_hash_probe` (inspect the
written table using classic probing) and `writer_retail_sector_layout`
(inspect offsets/flags and read across sector boundaries). These use generated
bytes and require no retail files. See [cursor rendering](games/warcraft-3/cursor-rendering.md)
for the retail scene generator that exposed the incompatibility.

## Protected maps

Map protectors write junk into the parts of a map's MPQ that Warcraft III's Storm does not read, so tools built on
the format break while the game still plays the map. `common/mpq.c` reads those parts the way Storm does, following
StormLib, which documents Storm's behavior (`ConvertMpqHeaderToFormat4`, `LoadMpqTable`, `GetHashEntryLocale`,
`AllocateSectorOffsets`):

| Field | What protectors write | How the reader treats it |
|---|---|---|
| `dwHeaderSize`, `wFormatVersion` | anything | ignored; every archive is read as format 0 |
| `dwArchiveSize` | anything | never read |
| `wSectorSizeShift` | junk in the high byte | only the low byte counts; above 15 the archive is still refused |
| Hash table size | more slots than the file holds (Spazzler: 0x100000) | the slots in the file are read; the rest hold no file and do not end a probe |
| Block table size | more entries than the file holds | cut to the entries in the file |
| Hash entries | decoys with the same name hashes, a platform or a junk locale, pointing at garbage blocks | a lookup probes from the name's type-0 slot to a free slot and takes the last entry with neutral locale and platform whose block is in the table |
| Block compressed size | junk (5 bytes) for files split into sectors | not used; the sector offset table is checked on its own: ascending offsets, no sector larger than the sector size |

A table that starts past the end of the file is refused, as Storm refuses such a header. Each archive that needed any
of the header or table rules logs one line, for example:

```text
MPQ: <memory>: read as Warcraft III reads it: header size 0x504f7856 and format 0 ignored; sector shift 0xff0c read as 12; block table of 60000 entries cut to the 52582 in the file
```

The reproducer is Castle Fight v1.14b from epicwar.com (map 106495), which uses every rule but the hash table one.
`make test-mpq-compression` builds the same headers, decoys and table sizes onto an archive the writer made
(`protected_map_*`, `hash_probe_stops_at_free_slot`); no downloaded map is committed. Retail archives hold only
neutral entries placed at their type-0 slots: every listed file of the five 1.29 archives and of 188 retail and
downloaded maps, 24,502 files, read byte-identical before and after the change.

### Not covered yet

- Storm looks for the MPQ header every 512 bytes through the whole file and skips one whose `dwHeaderSize` is below
  32 (another Spazzler trick). This reader takes the first `MPQ\x1A` in the first 1 KB.
- Entries with a locale are never chosen: the reader behaves like a Storm with no locale set. Retail Warcraft III
  archives hold none.
- A protected map's `(listfile)` is often junk or missing; nothing needs it, so `mpqtool ls` cannot list such a map.

## Strong signatures

Blizzard signs the maps it ships: the last 260 bytes of the file are `NGIS` and a 2048-bit RSA block stored
byte-reversed (little-endian). `SFileVerifyStrongSignature(archive, name)` in `common/mpq.c` checks it as StormLib's
`SFileVerifyArchive` does (`src/SFileVerify.cpp`, `CalculateMpqHashSha1` and `VerifyStrongSignature`, tail 1):

1. SHA-1 over the file from offset 0 when it starts with the `HM3W` map header (else from the MPQ header) up to the
   footer, then the plain file name (after the last `\` or `/`), ASCII upper case, unterminated: `(2)BOOTYBAY.W3M`.
2. The block, read as a little-endian number below the modulus, raised to 65537 mod Blizzard's Warcraft III map key
   (`szWarcraft3MapPublicKey` in StormLib, MIT; the modulus is `mpq_war3_map_key`).
3. The result must be StormLib's padded digest: big-endian `0x0B`, 235 bytes `0xBB`, the SHA-1 byte-reversed. Read
   little-endian, as the code does, that is the SHA-1 in order in the low 20 bytes (`MpqStrongBlock`).

A renamed map fails (the name is hashed), and so does one with any byte changed, the map header included. The footer
is taken from the end of the file, not from the header's `dwArchiveSize` as StormLib does: the two agree on every
shipped map, protected maps write junk into `dwArchiveSize`, and nothing can follow the signature unsigned. SHA-1 lives
in `common/sha.h` beside the SHA-256 message stream `common/update.c` uses; the 2048-bit arithmetic is a Montgomery
product (`MpqMontMul`, `MpqModExp`), about 30 lines, so no library is vendored.

`mapInfo_t.strongSigned` carries the answer to the map pane's Blizzard seal (`UI_ReadMapInfo`, `CM_ReadMapInfo`; see
[the seal](ui-authoring.md)). Hashing costs about 20 ms for the largest shipped map (2.7 MB,
`FrozenThrone\Scenario\(10)ExtremeCandyWar2004.w3x`) and about 250 ms for the 48 MB the LAN list reads at once, so
the menu keeps each answer per path, size and modification time (`UI_MapSealed` in
`games/warcraft-3/menu/menu_map_data.c`; the time comes from the `FS_FileTime` menu import, `FS_LooseFileTime`). A
map inside a mounted archive has no time and is verified on every read.

Check maps by hand with `build/bin/mpqtool -mpq "<map>" verify` (exit 2 when it fails). Of the 187 maps in a 1.29.2
`Maps` folder, 175 verify. The other 12 do not under any key or tail StormLib knows; their block decrypts to noise:
`FrozenThrone\Community\(2)Amazonia.w3x`, `(2)LastRefuge-1.3.w3x` and in `FrozenThrone\Scenario` `(4)Monolith`,
`(6)BlizzardTD`, `(6)BomberCommand`, `(8)AzerothGrandPrix`, `(8)AzureTowerDefense`, `(8)FunnyBunnysEggHunt`,
`(10)ExtremeCandyWar2004`, `(10)ExtremeCandyWar2005`, `(10)Skibi'sCastleTD`, `(12)WormWar`. They show no seal. They
may be signed with a second key not known here, for which retail may show `Icon-Map-Blizzard-Community`; that stays
open until a retail capture of one exists.

Tests sign their own maps with a 2048-bit test key (`tests/mpq_test_key.h`, set with `Mpq_TestSetStrongKey`,
`-DMPQ_TEST_API`): `mpq_compression.strong_signature_verifies` (header, archive and signature bytes changed, another
name, a forged footer, Blizzard's key on the test signature), `mpq_compression.sha1_known_answers` (FIPS 180-4), and
`menu_fdf.map_pane_shows_the_blizzard_seal_for_signed_maps` (the seal on Custom Game, the cache kept and renewed).
