# M0: map-file codecs (built)

Part of the [map editor](../editor.md).

Every map file the editor needs is read into one file-shaped struct and written back from it, byte for byte. Each file
is a DDX-style schema table ([the C rules](https://github.com/saschb2b/open-work-work/blob/dev/.claude/rules/c-style.md)) walked by one engine: the same walk reads the bytes into the struct and writes
them back, so a reader and its writer cannot disagree about a field.

| Code | What it holds |
|---|---|
| `games/warcraft-3/common/w3_codec.c`, `.h` | The grammar engine. An `mcField_t` row is a scalar, a string, an array (its count from a `uint32` on disk, one element, the rest of the file, the product of two fields, or a field already read), an optional trailing table (`MC_HAS`), a check (`MC_CHECK`: magic, supported version) or a custom production (`MC_CALL`). Rows can depend on a field of the file, the record or its parent. `MC_Walk` reads or writes, `MC_Release` frees |
| `games/warcraft-3/common/w3_mapfiles.c`, `.h` | One struct and one schema per file, the codec registry `w3_codecs[]` (archive name, alias, grammar, layout choice), `W3_DecodeFile`, `W3_EncodeFile`, `W3_FreeFile`, `W3_FileKind` |
| `games/warcraft-3/common/w3_mapdoc.c`, `.h` | The map document: `W3Map_Open` reads every file of an archive held in memory, `W3Map_Decode` decodes what a codec knows (`war3map.w3i` first), `W3Map_Save` writes a new archive behind an HM3W header written fresh from `war3map.w3i` ([the header](map-header.md)) with a fresh `(listfile)`, `W3Map_RoundTrips` compares one file, `W3Map_Add` adds a file built in memory (encoded, then decoded again, as an opened map holds it) |
| `common/mpq.c` | `SFileCreateArchiveWithPrefix` (writes a header before the MPQ, offsets relative to the MPQ as Storm reads them) and `SFileCountFiles` (block-table files, named or not) |
| `tools/maptool.c` | `maptool -roundtrip <map> [-mpq <archive>] [-save <out>] [-v]`; `tools/oww.py roundtrip` runs it over every map of your `.wc3data` install ([tools](https://github.com/saschb2b/open-work-work/blob/dev/tools/README.md#maptool)) |

These are compiled into `libgame` and `libmenu` with the rest of `games/warcraft-3/common/`; `maptool` includes them
directly. The game uses its own [runtime readers](../games/warcraft-3/file-formats/map.md#related-source-files).

| File | Versions | Layout |
|---|---|---|
| `war3map.w3i` | formats 18, 25, 28 to 33 | game version and script language from 28, enemy priorities, modes and data version from 31, zoom from 32, minimum zoom from 33; the upgrade, tech, random unit and (25+) random item tables are each optional at the end |
| `war3map.w3e` | 11, 12 | 12 has 16-bit ground words |
| `war3map.doo` | 7 (RoC), 8 (TFT) | 8 adds drop tables; then special doodads. Reforged's 13 stays raw |
| `war3mapUnits.doo` | 7 and 8, subversions 9 and 11 | 11 adds the drop table and hero attributes. Random flag 0 carries a level word, 1 a group and position, 2 its own table; any other value carries nothing (see below) |
| `war3map.w3r` | 5 | |
| `war3map.w3c` | 0 | |
| `war3map.w3s` | 1 | versions 2 and 3 (1.31+) stay raw |
| `war3map.wts` | text | entries kept as exact text: lead (`STRING n`, comments, `{`), text, close; byte order mark (also UTF-8's re-encoded through CP1252 or CP1250, [Map Properties](map-properties.md)), newlines and blank lines survive |
| `war3map.j`, `war3map.shd` | bytes | |
| `war3mapMisc.txt`, `war3mapSkin.txt` | bytes | edited as text, a key at a time ([Gameplay Constants and Game Interface](gameplay-constants.md)) |
| `war3map.wpm` | 0 | |
| object files | 1, 2, 3 | 3 holds several sets per object; level and data pointer words in `w3a` and `w3q` always, in `w3d` from version 2 |
| `war3map.imp` | 1 | flags 5 and 8: under `war3mapImported\`, 10 and 13: the path as written |
| `war3map.mmp` | 0 | |
| `war3map.wtg`, `war3map.wct` | bytes in the document; 4 and 7, 0 and 1 through `w3_triggers.c` | decoded with `UI\TriggerData.txt`, which a map alone does not carry ([the Trigger Editor](triggers.md)) |

Every other file (images, imports) is kept byte for byte. A file whose bytes do not fit its
grammar stays raw with the reason in its note and is saved as read. Bytes a grammar does not reach become the struct's
tail and are written back; none of the 337 retail maps has one, except text after the last `}` of a `wts`.

**Layouts the file does not record.** A map saved by 1.32 or later has a skin rawcode after each placement's scale
(`doo`, `war3mapUnits.doo`); 1.31 or later writes local pitch, yaw and roll for each camera (`w3c`). `W3_MapContext`
takes the saving game's version from the `w3i` (format 28+); the codec reads with the layout it implies and, when that
leaves bytes over or fails, keeps the other layout if it reads the file exactly. The same rule is in `games/warcraft-3/common/world_placements.inc`
(`CM_SKIN_GAME_VERSION`).

**Saving.** `(listfile)` is written anew; `(attributes)` (CRCs and times of the old blocks) and `(signature)` no longer
match and are dropped. The 512-byte HM3W header before the archive is written from `war3map.w3i` (name, flags, user
slots), as World Editor writes it at every save; a bare archive stays without one ([the header](map-header.md)). A map without a listfile is read through the well-known names and the names in
`war3map.imp`; files no name reaches cannot be carried over, and `maptool` reports how many.

**Checks.** `make test-wc3-engine` runs `wc3_mapcodec.*` in its RoC and TFT shards: every file of every map
test-assets generates (Transport, the launch maps, Launch-saved, MapOverlay, Human03, NightElfX04, and the codec maps
`Maps/Codec/RoC.w3m`, `TFT.w3x`, `F28.w3x`, `F31.w3x`, `F32.w3x`, `F33.w3x` from `tools/wc3fixturegen.py codec-*`, one
per `w3i` format with every field and layout set) round-trips, saves to an identical archive, and decodes its
authored fields; broken files stay raw; an HM3W header and an edit survive a save. test-assets writes
`Maps/Launch-saved.w3m` with `maptool -roundtrip -save` from Launch-direct, and `make test-wc3-map-launch` plays it.

**Retail result (2026-12-02).** `maptool -roundtrip` over the Battle.net 1.29.2 Legacy install: 337 maps, every file
back byte for byte and every saved copy identical, HM3W headers included. That is the 187 maps under `Maps/` and the
campaigns inside the archives: 44 Reign of Chaos maps in `War3Local.mpq`, 53 Frozen Throne maps in each of `War3x.mpq`
and `War3xLocal.mpq` (`War3.mpq` holds none). 89 have `w3i` format 18 and 248 format 25. `w3d` comes in version 1
without level words (the TFT campaign) and version 2 with them.

**Found on the way.** Retail `(4)Roundabout.w3x` gives its start locations and gold mines random flag 641 with no
data after it. `CM_ReadUnit` in `games/warcraft-3/common/world_placements.inc` rejected any flag but -1 to 2 and stopped, so the game placed only
the first 2 of that map's 144 units, while the codec read all of them. The game's reader now follows the codec's rule
(any other flag carries nothing), tested on the codec fixture maps.
