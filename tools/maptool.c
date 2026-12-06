#include "renderer/r_local.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"
#include "tools/viewer_common.h"
/* -roundtrip reads and writes maps through the game's own map-file codecs; -pathing rebuilds war3map.wpm with them;
 * -tileset compares a map's tile lists with its tileset's own; -doodads checks war3map.doo's placements and -units
 * war3mapUnits.doo's against World Editor's defaults; -shadows rebuilds war3map.shd; -minimap (maptool_minimap.inc)
 * rebuilds the minimap; -props (maptool_props.inc) checks war3map.w3i's camera bounds and texts and can set them;
 * -models counts what the placements' models resolve to; -regions and -cameras (maptool_regions.inc) check
 * war3map.w3r's regions and war3map.w3c's cameras, and -add adds one of each; -script (maptool_script.inc) checks
 * war3map.j as World Editor does before it saves, and can put another script in the map; -newmap (maptool_newmap.inc)
 * compares a map with the one New Map makes, or writes one; -objects (maptool_objects.inc) reads the object data with
 * the metadata and edits it; -jassgen (maptool_jassgen.inc) measures war3map.j's parts World Editor writes from
 * war3map.w3i, and -scenario prints and edits its players and forces. */
#include "games/warcraft-3/common/w3_codec.c"
#include "games/warcraft-3/common/w3_mapfiles.c"
#include "games/warcraft-3/common/w3_mapdoc.c"
#include "games/warcraft-3/common/w3_pathing.c"
#include "games/warcraft-3/common/w3_placing.c"
#include "games/warcraft-3/common/w3_props.c"
#include "games/warcraft-3/common/w3_units.c"
#include "games/warcraft-3/common/w3_regions.c"
#include "games/warcraft-3/common/w3_shadow.c"
#include "games/warcraft-3/common/w3_blp.c"
#include "games/warcraft-3/common/w3_minimap.c"
#include "games/warcraft-3/common/w3_jassgen.c"
#include "games/warcraft-3/common/w3_jassgen_places.c"
#include "games/warcraft-3/common/w3_jassgen_tables.c"
#include "games/warcraft-3/common/w3_jassgen_whole.c"
#include "games/warcraft-3/common/w3_triggers.c"
#include "games/warcraft-3/common/w3_jassgen_units.c"
#include "games/warcraft-3/common/w3_scenario.c"
#include "games/warcraft-3/jass/jass_api.h"
#include "games/warcraft-3/common/w3_models.c"
#include "games/warcraft-3/common/w3_objects.c"
#include "games/warcraft-3/common/w3_jassdata.c"
#include "games/warcraft-3/common/w3_newmap.c"
#include "games/warcraft-3/common/w3_melee.c"
#include "games/warcraft-3/common/w3_resize.c"
#include <ctype.h>

#include <SDL2/SDL.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAPTOOL_MAX_SETS 16 // -set options -props takes: one per text field (W3P_COUNT, 10) and room to spare

#ifndef PATHSTR
#define PATHSTR char[512]
#endif

static handle_t archives[64] = { 0 };
static char const *g_map_path = NULL;
static struct {
    vec2_t position;
    vec3_t viewangles;
    float target_distance;
    float fov;
    float z_offset;
    bool dragging;
} camera = {
    .viewangles = { 326, 0, 0 },
    .target_distance = 1650.0f,
    .fov = 50.0f,
};

/* -tileset reads the rows World Editor's Modify Tileset makes a tileset's own lists of: TerrainArt\Terrain.slk's tile
 * ids and TerrainArt\CliffTypes.slk's cliff type ids with the ground tile each lays. */
typedef struct { uint32_t id, ground; } mapToolTileRow_t;

static slkField_t const maptool_tile_schema[] = {
    { "", offsetof(mapToolTileRow_t, id), STB_SLK_FOURCC },
    { NULL, 0, 0 },
};

static slkField_t const maptool_cliff_schema[] = {
    { "", offsetof(mapToolTileRow_t, id), STB_SLK_FOURCC },
    { "groundTile", offsetof(mapToolTileRow_t, ground), STB_SLK_FOURCC },
    { NULL, 0, 0 },
};

/* One of the map's lists (ground tiles or cliff types) against its tileset's own, as -tileset compares them. */
typedef struct {
    cstring_t what;
    mapToolTileRow_t const *rows; /* the table */
    uint32_t count;
    w3TilesetAt_t at;             /* the letter of a row's id that names its tileset */
    uint8_t tileset;
    uint32_t const *list;         /* the map's */
    uint32_t num;
} mapToolList_t;

static void Tool_DrawString(refExport_t const *re, cstring_t string, int x, int y) {
    if (!string) {
        return;
    }
    for (uint32_t i = 0; string[i]; i++) {
        re->DrawChar(x + i * 8, y, (uint8_t)string[i]);
    }
}

/* What each mode does: usage() prints it between the synopsis and the examples. */
static char const maptool_help[] =
    "-roundtrip reads every file of the map through the map-file codecs, writes each back and compares the\n"
    "bytes, then saves the map as a new archive (in the temp folder unless -save names one) and compares every\n"
    "file of the saved copy. It exits 0 only when every file came back byte for byte; -v lists every file.\n"
    "\n"
    "-pathing rebuilds war3map.wpm as World Editor 1.29.2 builds it from the map's terrain and doodads and the\n"
    "tables of the -data archives (a later one over an earlier, as War3x.mpq over War3.mpq), and compares it with\n"
    "the map's cell by cell. It exits 0 only when every cell matches; -v lists the differing flag pairs.\n"
    "\n"
    "-tileset compares the map's ground tiles and cliff types with its tileset's own lists in the -data archives'\n"
    "TerrainArt\\Terrain.slk and CliffTypes.slk, war3map.w3e's tileset letter with war3map.w3i's, and counts the\n"
    "cliff types laying a tile the map does not list and the boundary vertices. It exits 0 when the letters agree\n"
    "and a map without a custom tileset has its own lists; -v prints the lists.\n"
    "\n"
    "-doodads compares every placement of war3map.doo with the defaults World Editor 1.29.2 gives a new one\n"
    "(variation, facing, scale, grid, z, flags, life, drops) from the -data archives' tables and counts the\n"
    "placements that break each rule; -v names the first of each. It exits 0 unless the map or a table is unread.\n"
    "\n"
    "-units does the same for war3mapUnits.doo (units, buildings, heroes, items, start locations: variation,\n"
    "facing, scale, grid, z, flags, life, gold, acquire, level, drops, inventory, random, index), counts owners\n"
    "outside the map's players and neutrals and start locations away from their war3map.w3i player's start.\n"
    "-set N:FIELD=VALUE (owner, facing, life, mana, level, gold) changes placement N first as the editor's Unit\n"
    "Properties dialog does, and -save writes the map.\n"
    "\n"
    "-shadows bakes war3map.shd as World Editor 1.29.2 bakes it from the map's terrain, cliff models and doodads\n"
    "and the -data archives' tables and models, and counts the cells shadowed in both, only in the map and only\n"
    "in the rebuild; -save writes the rebuilt cells to a file. It exits 0 only when every cell matches.\n"
    "\n"
    "-minimap rebuilds war3mapMap.blp and war3map.mmp as World Editor 1.29.2 builds them from the map and the\n"
    "-data archives' tables, reports how far the picture is from the map's per band, and compares the icons\n"
    "record by record; -save writes the rebuilt picture, or the map with both rebuilt when it names a .w3m or\n"
    ".w3x. It exits 0 only when every icon matches; -v lists the others.\n"
    "-props checks war3map.w3i's playable area and camera bounds against its camera margins as World Editor\n"
    "1.29.2 writes them, and counts its texts that are war3map.wts references, literal, empty or unresolved.\n"
    "-set KEY=TEXT (name, players, desc, author, loadTitle, loadSub, loadText, prolTitle, prolSub, prolText)\n"
    "and -margins L,R,B,T change them as the editor's Map Properties dialog does, -resize L,R,B,T adds tiles at\n"
    "the sides (-data for pathing and shadows), -save writes the map. It exits 0 when all of it fits.\n"
    "\n"
    "-models resolves every placement of war3map.doo and war3mapUnits.doo to its model as the editor draws it\n"
    "(w3_models.c) in the map and the -data archives, and counts those whose model exists (apart, a custom\n"
    "object's through the map's object data), whose model is missing (World Editor's InvalidModel), the start\n"
    "locations, the random units and buildings, and the ids no table lists (InvalidObject); -v names\n"
    "each missing model and unlisted id; it counts the types (id and variation) the editor loads a model for.\n"
    "It exits 0 unless the map or a table is unread.\n"
    "-script checks the map's war3map.j, or the file -j names in its place, as World Editor 1.29.2 checks a\n"
    "script before it saves, against Scripts\\common.j and Blizzard.j (the map's own, else the -data archives'),\n"
    "and lists each error with its line and World Editor's name for it (WESTRING_SCRIPTERR_<name>). -save writes\n"
    "the map with that script only when it has no error. It exits 0 only when the script has no error.\n"
    "\n"
    "-regions checks every region of war3map.w3r against what World Editor 1.29.2 gives a new one (grid, size,\n"
    "end byte, index, a weather effect of the -data archives' Weather.slk, a sound of the map's war3map.w3s)\n"
    "and counts the regions still named \"<word> NNN\", their numbers and colours; -cameras checks war3map.w3c's\n"
    "cameras (near clipping, roll, z offset) and counts their names and the game's default view. -v names the\n"
    "first record breaking each rule. Both exit 0 unless the map or its file is unread. -add adds a region of\n"
    "-region's edges and a camera of the game's default view on -camera's point as the editor's palettes add them\n"
    "and writes the map to -save; it exits 0 only when both keep those rules and the map is saved.\n"
    "-jassgen regenerates the parts of war3map.j World Editor 1.29.2 writes from the map's files (globals, sounds,\n"
    "regions, cameras, placed units, items and destructables, players, main, config) and compares each with the\n"
    "map's, then the whole script from the map's triggers; -v prints the first line that differs. It exits 0 when\n"
    "the rewrite leaves the script as it was. With -save it writes the map as the editor's save does: the whole\n"
    "script for a map without one, else its parts rewritten.\n"
    "-scenario prints war3map.w3i's players (with their names and start locations), forces and scenario flags.\n"
    "-player adds a player (controller and race as war3map.w3i numbers them), -force sets a force's flags (adding\n"
    "forces up to it), -team puts a player in a force, -unavailable takes a unit from every player, as the\n"
    "Scenario dialog does; -save writes the map with war3map.j's World Editor parts rewritten from the -data\n"
    "archives' UI\\WorldEditData.txt. It exits 0 unless the map is unread or an edit fails.\n"
    "\n"
    "-newmap builds the map World Editor 1.29.2's New Map makes at the map's size, tileset, tile lists and camera\n"
    "margins and compares the terrain's centre, its map edge vertex by vertex, the playable area and the camera\n"
    "bounds with the map's; it exits 0 when all agree. -v prints what else New Map decides as the map holds it.\n"
    "Without a map, -save writes the map New Map makes from the -data archives' World Editor files at\n"
    "[WorldEditMisc]'s size and tileset; a .w3x is The Frozen Throne's.\n"
    "\n"
    "-objects reads war3map.w3u, w3t, w3b, w3d, w3a, w3h and w3q with the -data archives' *MetaData.slk and counts\n"
    "per file the standard objects changed, the custom ones (by World Editor's ids, of a base no table lists) and\n"
    "the modifications of no field, stored as another type or at another level; -v names them. -new BASE makes a\n"
    "custom object with World Editor's new id, -obj sets a field as the Object Editor does, -place places a unit\n"
    "as the Unit palette does, in order, and -save writes the map. It exits 0 when every modification fits.\n"
    "-melee lists the reasons the map is no melee map as World Editor 1.29.2 decides it (WESTRING_NOTMELEE_*; the\n"
    "default triggers from the -data archives' UI\\TriggerData.txt). It exits 0 when war3map.w3i's melee flag\n"
    "says the same; -v prints what the rule read.\n"
    "\n";

static void usage(void) {
    fprintf(stderr,
        "Usage:\n"
        "  maptool -mpq <archive.mpq> -map <file.w3m>\n"
        "  maptool -roundtrip <file.w3m> [-mpq <archive.mpq>] [-save <out.w3m>] [-v]\n"
        "  maptool -pathing <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "  maptool -tileset <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "  maptool -doodads <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "  maptool -units <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "                  [-set N:FIELD=VALUE]... [-save <out.w3m>]\n"
        "  maptool -shadows <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>]\n"
        "                  [-save <out.shd>]\n"
        "  maptool -props <file.w3m> [-mpq <archive.mpq>] [-set FIELD=TEXT]... [-margins L,R,B,T] [-resize L,R,B,T [-data <War3.mpq>]...] [-save <out.w3m>]\n"
        "  maptool -minimap <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-save <out.blp>]\n"
        "                  [-v]\n"
        "  maptool -models <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "  maptool -regions <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "  maptool -cameras <file.w3m> [-mpq <archive.mpq>] [-v]\n"
        "  maptool -add <file.w3m> [-mpq <archive.mpq>] -region L,B,R,T -camera X,Y -save <out.w3m>\n"
        "  maptool -script <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-j <war3map.j>]\n"
        "                  [-save <out.w3m>] [-v]\n"
        "  maptool -jassgen <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-save <out>] [-v]\n"
        "  maptool -scenario <file.w3m> [-mpq <archive.mpq>] [-data <War3.mpq>]... [-player N,TYPE,RACE]...\n"
        "                  [-force I,FLAGS]... [-team N,I]... [-unavailable ID]... [-save <out.w3m>]\n"
        "  maptool -newmap <file.w3m> [-mpq <archive.mpq>] [-v]\n"
        "  maptool -newmap -data <War3.mpq> [-data <War3Local.mpq>]... -save <out.w3m|out.w3x>\n"
        "  maptool -objects <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-new BASE]...\n"
        "                  [-obj ID.FIELD[:LEVEL]=VALUE]... [-place ID,X,Y,PLAYER]... [-save <out.w3m>] [-v]\n"
        "  maptool -melee <file.w3m> [-mpq <archive.mpq>] -data <War3.mpq> [-data <War3x.mpq>] [-v]\n"
        "\n"
        "%s"
        "Examples:\n"
        "  maptool -mpq War3.mpq -map Maps\\\\Campaign\\\\Human02.w3m\n"
        "  maptool -roundtrip \"Maps/(4)LostTemple.w3m\"\n"
        "  maptool -roundtrip Maps\\\\Campaign\\\\Human02.w3m -mpq War3.mpq\n"
        "  maptool -pathing \"Maps/(4)LostTemple.w3m\" -data War3.mpq -data War3x.mpq -v\n"
        "  maptool -tileset \"Maps/(4)LostTemple.w3m\" -data War3.mpq -data War3x.mpq\n"
        "  maptool -doodads \"Maps/FrozenThrone/(2)EchoIsles.w3x\" -data War3.mpq -data War3x.mpq -v\n"
        "  maptool -units \"Maps/(4)LostTemple.w3m\" -data War3.mpq -data War3x.mpq -v\n"
        "  maptool -shadows \"Maps/(4)LostTemple.w3m\" -data War3.mpq -data War3x.mpq\n"
        "  maptool -minimap \"Maps/(4)LostTemple.w3m\" -data War3.mpq -data War3x.mpq -save LostTemple.blp\n"
        "  maptool -models \"Maps/FrozenThrone/(4)TwistedMeadows.w3x\" -data War3.mpq -data War3x.mpq -v\n"
        "  maptool -regions Maps\\\\Campaign\\\\Human03.w3m -mpq War3Local.mpq -data War3.mpq -v\n"
        "  maptool -cameras Maps\\\\Campaign\\\\Human03.w3m -mpq War3Local.mpq\n"
        "  maptool -add Maps/Launch-direct.w3m -region -64,-64,64,64 -camera 0,0 -save Maps/Launch-regions.w3m\n"
        "  maptool -script \"Maps/(4)LostTemple.w3m\" -data War3.mpq -j edited.j -save LostTemple-edited.w3m\n"
        "  maptool -newmap \"Maps/FrozenThrone/(4)TwistedMeadows.w3x\" -v\n"
        "  maptool -newmap -data War3.mpq -data War3x.mpq -data War3xLocal.mpq -save New.w3x\n", maptool_help);
}

/* -roundtrip -v tags a decoded file with the layout bits (W3L_*) its codec chose. */
static cstring_t const maptool_layouts[8] = {
    "", "  [ext]", "  [skin]", "  [ext] [skin]",
    "  [local]", "  [ext] [local]", "  [skin] [local]", "  [ext] [skin] [local]",
};

/* The map's bytes: a file inside -mpq when one is given, else a file on disk. */
static uint8_t *MapTool_ReadMap(cstring_t mpq, cstring_t map, uint32_t *size) {
    uint8_t *data = NULL;
    handle_t archive, file;
    *size = 0;
    if (mpq) {
        if (!SFileOpenArchive(mpq, 0, 0, &archive)) return NULL;
        if (SFileOpenFileEx(archive, map, SFILE_OPEN_FROM_MPQ, &file)) {
            uint32_t got = 0;
            *size = SFileGetFileSize(file, NULL);
            if ((data = malloc(MAX(*size, 1u))) && (!SFileReadFile(file, data, *size, &got, NULL) || got != *size))
                SAFE_DELETE(data, free);
            SFileCloseFile(file);
        }
        SFileCloseArchive(archive);
        return data;
    }
    FILE *fp = fopen(map, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long const length = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (length > 0 && (data = malloc((size_t)length)) && fread(data, 1, (size_t)length, fp) != (size_t)length)
        SAFE_DELETE(data, free);
    fclose(fp);
    *size = data ? (uint32_t)length : 0;
    return data;
}

/* Every file of the saved copy against the original: same names, same bytes. Returns the files that differ. */
static uint32_t MapTool_CompareSaved(w3MapDoc_t *doc, cstring_t path, bool verbose) {
    uint32_t size, bad = 0;
    char err[160] = "";
    w3MapDoc_t saved;
    uint8_t *data = MapTool_ReadMap(NULL, path, &size);
    if (!data || !W3Map_Open(&saved, data, size, err, sizeof(err))) {
        printf("  saved copy %s does not open: %s\n", path, err);
        free(data);
        return ARRAY_COUNT(doc->files);
    }
    FOR_EACH_ARRAY(w3MapFile_t, file, doc->files) {
        w3MapFile_t const *copy = W3Map_Find(&saved, file->name);
        bool const same = copy && ARRAY_COUNT(copy->bytes) == ARRAY_COUNT(file->bytes) &&
                          !memcmp(copy->bytes, file->bytes, ARRAY_COUNT(file->bytes));
        if (!same || verbose)
            printf("  saved %-6s %-40s %s\n", same ? "same" : "DIFFER", file->name, copy ? "" : "(missing)");
        bad += !same;
    }
    uint32_t const head = ARRAY_COUNT(doc->prefix);
    if (ARRAY_COUNT(saved.prefix) != head || memcmp(saved.prefix, doc->prefix, head))
        printf("  saved copy's %u-byte header differs from the map's %u bytes\n", ARRAY_COUNT(saved.prefix), head), bad++;
    W3Map_Free(&saved);
    free(data);
    return bad;
}

/* -roundtrip: read every file of a map through the codecs, write each back and compare, then repack the map and
 * compare the saved copy file by file. Exit status 0 only when every file came back byte for byte. */
static int MapTool_RoundTrip(cstring_t mpq, cstring_t map, cstring_t save, bool verbose) {
    uint32_t size, decoded = 0, raw = 0, unread = 0, differ = 0, tails = 0;
    char err[160] = "", temp[1024];
    w3MapDoc_t doc;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data) {
        printf("roundtrip %s: cannot read the map\n", map);
        return 1;
    }
    if (!W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("roundtrip %s: %s\n", map, err);
        W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    FOR_EACH_ARRAY(w3MapFile_t, file, doc.files) {
        w3FileHead_t const *head = file->data;
        cstring_t const none = file->kind == W3F_RAW ? "raw" : "UNREAD";
        cstring_t const state = !file->data ? none : W3Map_RoundTrips(file) ? "ok" : "DIFFER";
        raw += file->kind == W3F_RAW, unread += *state == 'U', differ += *state == 'D', decoded += *state == 'o';
        /* Text after a wts file's last "}" is its tail by design; any other file's tail is bytes no field read. */
        bool const tail = head && ARRAY_COUNT(head->tail) && file->kind != W3F_WTS;
        tails += tail;
        if (verbose || *state == 'U' || *state == 'D' || tail)
            printf("  %-6s %-6s %-40s %8u bytes%s%s%s%s\n", state, W3_FileKindName(file->kind), file->name, ARRAY_COUNT(file->bytes), file->note[0] ? "  " : "", file->note, tail ? "  (tail)" : "", head ? maptool_layouts[head->layout & 7] : "");
    }
    if (!save) {
        cstring_t dir = getenv("TMPDIR") ? getenv("TMPDIR") : getenv("TEMP") ? getenv("TEMP") : ".";
        snprintf(temp, sizeof(temp), "%s/maptool-roundtrip.w3x", dir);
    }
    uint32_t saved_bad = 0;
    if (!W3Map_Save(&doc, save ? save : temp, err, sizeof(err))) printf("  save failed: %s\n", err), saved_bad = 1;
    else saved_bad = MapTool_CompareSaved(&doc, save ? save : temp, verbose);
    if (!save) remove(temp);
    uint32_t const named = ARRAY_COUNT(doc.files) + doc.dropped, lost = doc.held > named ? doc.held - named : 0;
    printf("roundtrip %s: w3i %u, %u files, %u decoded, %u raw, %u unread, %u differ, %u with a tail; ", map, doc.ctx.format, ARRAY_COUNT(doc.files), decoded, raw, unread, differ, tails);
    printf("saved copy %s\n", saved_bad ? "DIFFERS" : "identical");
    if (lost) printf("  %u of the archive's %u files have no known name and are not in the saved copy\n", lost, doc.held);
    W3Map_Free(&doc);
    free(data);
    return unread || differ || saved_bad || lost;
}

/* -pathing, -tileset and -minimap read the game's tables through the tools' archive search. */
static int MapTool_DataRead(cstring_t name, void **buf) {
    handle_t file = Viewer_OpenFile(archives, sizeof(archives) / sizeof(archives[0]), name);
    uint32_t got = 0;
    if (!file) return -1;
    uint32_t const size = SFileGetFileSize(file, NULL);
    bool const ok = (*buf = malloc(MAX(size, 1u))) && SFileReadFile(file, *buf, size, &got, NULL) && got == size;
    Viewer_CloseFile(file);
    if (!ok) return free(*buf), -1;
    return (int)size;
}

static void MapTool_DataRelease(void *buf) { free(buf); }

#include "tools/maptool_minimap.inc"
#include "tools/maptool_script.inc"
#include "tools/maptool_jassgen.inc"

/* -pathing: rebuild war3map.wpm from the map's terrain and doodads and the -data archives' tables (w3_pathing.c) and
 * compare it with the map's, cell by cell; -v lists each pair of flags, rebuilt and the map's, with its count and the
 * first cell it is at. Exit status 0 only when every cell matches. */
static int MapTool_Pathing(cstring_t mpq, cstring_t map, bool verbose) {
    static uint32_t pairs[256][256], first[256][256];
    uint32_t size, differ = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3PathTables_t tables = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("pathing %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *wpm = W3Map_Find(&doc, "war3map.wpm");
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo");
    cstring_t why = !w3e || !w3e->data ? "no war3map.w3e the codecs read" : !wpm || !wpm->data ?
                    "no war3map.wpm the codecs read" : doo && !doo->data ? "a war3map.doo the codecs do not read" :
                    !W3_PathingFits(w3e->data, wpm->data) ? "a war3map.wpm not as large as its terrain" :
                    !W3_LoadPathTables(&tables) ? "a table missing from the -data archives" : NULL;
    wpmFile_t built = why ? (wpmFile_t){ 0 } : *(wpmFile_t const *)wpm->data;
    uint32_t const n = ARRAY_COUNT(built.cells);
    if (!why && !(built.cells = malloc(n))) why = "no memory for the rebuilt cells";
    if (why) {
        printf("pathing %s: %s\n", map, why);
        W3_FreePathTables(&tables), W3Map_Free(&doc), free(data);
        return 1;
    }
    w3Pathing_t in = { .w3e = w3e->data, .doo = doo ? doo->data : NULL };
    W3_PathingFor(&tables, &in, map);
    W3_BuildPathing(&in, &built, (w3CellRect_t){ 0, 0, (int32_t)built.width, (int32_t)built.height });
    memset(pairs, 0, sizeof(pairs));
    uint8_t const *cells = ((wpmFile_t const *)wpm->data)->cells;
    FOR_LOOP(i, n) {
        uint8_t const a = built.cells[i], b = cells[i];
        if (a == b) continue;
        first[a][b] = pairs[a][b]++ ? first[a][b] : i, differ++;
    }
    printf("pathing %s: %u of %u cells differ (%.3f%%)\n", map, differ, n, n ? 100.0 * differ / n : 0.0);
    while (verbose) {
        uint32_t best = 0, ba = 0, bb = 0;
        FOR_LOOP(a, 256) FOR_LOOP(b, 256) if (pairs[a][b] > best) best = pairs[a][b], ba = a, bb = b;
        if (!best) break;
        printf("  rebuilt %02X map %02X  %8u cells, first at (%u, %u)\n", ba, bb, best, first[ba][bb] % built.width,
               first[ba][bb] / built.width);
        pairs[ba][bb] = 0;
    }
    free(built.cells);
    W3_FreePathTables(&tables), W3Map_Free(&doc), free(data);
    return differ != 0;
}

/* A table of the -data archives as rows; none (logged) when it is missing or empty. */
static uint32_t MapTool_Table(cstring_t name, slkField_t const *schema, mapToolTileRow_t **rows) {
    void *buf;
    int const size = MapTool_DataRead(name, &buf);
    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (text) memcpy(text, buf, (size_t)size), text[size] = '\0';
    if (size >= 0) MapTool_DataRelease(buf);
    uint32_t const count = text ? Stb_SlkLoadBuffer(text, schema, (void **)rows, sizeof(**rows)) : 0;
    free(text);
    if (!count) printf("tileset: %s %s\n", name, size < 0 ? "is not in the -data archives" : "has no rows");
    return count;
}

#include "tools/maptool_regions.inc"

/* The map's list is its tileset's own: the table's rows of that tileset, in the table's order. -v prints both. */
static bool MapTool_OwnList(mapToolList_t const *l, bool verbose) {
    uint32_t k = 0;
    bool same = true;
    if (verbose) printf("  %s, the map's:", l->what);
    FOR_LOOP(i, verbose ? l->num : 0) printf(" %.4s", (char const *)&l->list[i]);
    if (verbose) printf("\n  %s, tileset %c's own:", l->what, l->tileset);
    FOR_LOOP(i, l->count) {
        if (!W3_InTileset(l->rows[i].id, l->tileset, l->at)) continue;
        same &= k < l->num && l->list[k] == l->rows[i].id, k++;
        if (verbose) printf(" %.4s", (char const *)&l->rows[i].id);
    }
    if (verbose) printf("\n");
    return same && k == l->num;
}

/* -tileset: the map's tileset as Modify Tileset sees it (docs/editor/tileset.md). war3map.w3e's tileset letter
 * against war3map.w3i's, its custom flag, its ground tiles and cliff types against the tileset's own lists, the cliff
 * types whose ground tile the map does not list, and the boundary vertices, all and those in the playable area
 * (war3map.w3i's margins). Exit status 0 when the letters agree and a map without a custom tileset has its own
 * lists. */
static int MapTool_Tileset(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, unlaid = 0, boundary = 0, inside = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    mapToolTileRow_t *tiles = NULL, *cliffs = NULL;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("tileset %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *fe = W3Map_Find(&doc, "war3map.w3e"), *fi = W3Map_Find(&doc, "war3map.w3i");
    uint32_t const nt = MapTool_Table("TerrainArt\\Terrain.slk", maptool_tile_schema, &tiles);
    uint32_t const nc = MapTool_Table("TerrainArt\\CliffTypes.slk", maptool_cliff_schema, &cliffs);
    cstring_t const why = !fe || !fe->data   ? "no war3map.w3e the codecs read"
                          : !fi || !fi->data ? "no war3map.w3i the codecs read"
                          : !nt || !nc       ? "a table missing from the -data archives"
                                             : NULL;
    if (why) {
        printf("tileset %s: %s\n", map, why);
        FS_SLKFreeRows(maptool_tile_schema, tiles, nt, sizeof(*tiles));
        FS_SLKFreeRows(maptool_cliff_schema, cliffs, nc, sizeof(*cliffs));
        W3Map_Free(&doc), free(data);
        return 1;
    }
    w3eFile_t const *w3e = fe->data;
    w3iFile_t const *w3i = fi->data;
    mapToolList_t const lists[2] = {
        { "ground tiles", tiles, nt, W3_TILESET_TILE, w3e->tileset, w3e->grounds, ARRAY_COUNT(w3e->grounds) },
        { "cliff types", cliffs, nc, W3_TILESET_CLIFF, w3e->tileset, w3e->cliffs, ARRAY_COUNT(w3e->cliffs) },
    };
    bool const own = MapTool_OwnList(&lists[0], verbose) & MapTool_OwnList(&lists[1], verbose);
    FOR_EACH_ARRAY(uint32_t, id, w3e->cliffs) {
        uint32_t ground = 0;
        bool listed = false;
        FOR_LOOP(i, nc) ground = cliffs[i].id == *id ? cliffs[i].ground : ground;
        FOR_EACH_ARRAY(uint32_t, t, w3e->grounds) listed |= *t == ground;
        unlaid += !listed;
    }
    bool const v12 = w3e->version >= 12;
    FOR_LOOP(y, w3e->height) FOR_LOOP(x, w3e->width) {
        size_t const i = (size_t)y * w3e->width + x;
        war3mapVertex_t v;
        W3E_DecodeVertex(v12 ? (uint8_t const *)&w3e->verts12[i] : (uint8_t const *)&w3e->verts[i], w3e->version, &v);
        bool const in = (int32_t)x >= w3i->margins[0] && (int32_t)x <= (int32_t)w3e->width - 1 - w3i->margins[1] &&
                        (int32_t)y >= w3i->margins[2] && (int32_t)y <= (int32_t)w3e->height - 1 - w3i->margins[3];
        boundary += v.boundary, inside += v.boundary && in;
    }
    printf("tileset %s: %c, w3i %c, custom %u; ground tiles and cliff types %s; %u cliff types lay a tile not listed; "
           "boundary %u vertices, %u in the playable area\n", map, w3e->tileset, w3i->ground, w3e->custom,
           own ? "its own" : "NOT its own", unlaid, boundary, inside);
    int const status = w3e->tileset != w3i->ground || (!w3e->custom && !own);
    FS_SLKFreeRows(maptool_tile_schema, tiles, nt, sizeof(*tiles));
    FS_SLKFreeRows(maptool_cliff_schema, cliffs, nc, sizeof(*cliffs));
    W3Map_Free(&doc), free(data);
    return status;
}

/* -doodads: every placement of war3map.doo against World Editor's defaults for a new one (w3_placing.c), with the
 * -data archives' tables; it counts the placements that break each rule, and those of an object the map's palette would
 * not list (another tileset, or a Frozen Throne object in a Reign of Chaos map). -v names the first placement breaking
 * each rule. Placements a map's maker edited break rules by design, so the exit status is 1 only when the map or a
 * table cannot be read. */
static int MapTool_Doodads(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, broken[W3_RULE_COUNT] = { 0 }, first[W3_RULE_COUNT], kept = 0, unknown = 0, unlisted = 0, top = 0;
    uint32_t fixed = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3PlaceTables_t tables = { .path = &path };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("doodads %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *doo = W3Map_Find(&doc, "war3map.doo");
    cstring_t why = !w3e || !w3e->data ? "no war3map.w3e the codecs read" : !doo || !doo->data ?
                    "no war3map.doo the codecs read" : !W3_LoadPathTables(&path) || !W3_LoadPlaceTables(&tables) ?
                    "a table missing from the -data archives" : NULL;
    if (why) {
        printf("doodads %s: %s\n", map, why);
        W3_FreePlaceTables(&tables), W3_FreePathTables(&path), W3Map_Free(&doc), free(data);
        return 1;
    }
    w3eFile_t const *terrain = w3e->data;
    dooFile_t const *placed = doo->data;
    w3Site_t site = { .w3e = terrain, .water = W3_TilesetWater(&path, terrain->tileset, NULL),
                      .version = placed->version };
    FOR_EACH_ARRAY(dooDoodad_t, d, placed->doodads) {
        uint32_t const at = (uint32_t)(d - placed->doodads);
        top = MAX(top, d->editorId + 1);
        if (!W3_SiteOf(&tables, d->id, &site)) {
            unknown++;
            continue;
        }
        unlisted += !W3_PlaceListed(site.row, terrain->tileset, placed->version >= 8);
        uint32_t const mask = W3_PlaceCheck(&site, d);
        kept += !mask, fixed += (mask & (1u << W3_RULE_Z)) && (d->flags & W3_PLACE_FIXED_Z);
        FOR_LOOP(r, W3_RULE_COUNT) if (mask & 1u << r) first[r] = broken[r]++ ? first[r] : at;
    }
    uint32_t const n = ARRAY_COUNT(placed->doodads), listed = n - unknown;
    printf("doodads %s: %u placements, %u of objects no table lists, %u off the palette (tileset %c, doo %u); %u keep "
           "every rule (%.2f%%); next creation number %u\n", map, n, unknown, unlisted, terrain->tileset,
           placed->version, kept, listed ? 100.0 * kept / listed : 0.0, top);
    FOR_LOOP(r, W3_RULE_COUNT) {
        if (!broken[r]) continue;
        dooDoodad_t const *d = &placed->doodads[first[r]];
        printf("  %-9s %8u", W3_PlaceRuleName((w3PlaceRule_t)r), broken[r]);
        if (r == W3_RULE_Z) printf("  (%u with the fixed-z flag)", fixed);
        if (verbose)
            printf("  first #%u %.4s var %u at (%.2f, %.2f, %.2f) angle %.4f scale %.3f/%.3f/%.3f flags %u life %u",
                   first[r], (char const *)&d->id, d->variation, d->pos[0], d->pos[1], d->pos[2], d->angle,
                   d->scale[0], d->scale[1], d->scale[2], d->flags, d->life);
        printf("\n");
    }
    W3_FreePlaceTables(&tables), W3_FreePathTables(&path), W3Map_Free(&doc), free(data);
    return 0;
}

/* Whether a war3mapUnits.doo owner is one of the map's war3map.w3i players or its Neutral Hostile or Passive. */
static bool MapTool_KnownOwner(w3iFile_t const *w3i, uint32_t player) {
    uint32_t const neutral = W3_NeutralSlot(w3i);
    for (uint32_t i = 0; w3i && i < ARRAY_COUNT(w3i->playerList); i++) if (w3i->playerList[i].number == player) return true;
    return player == neutral || player == neutral + W3_PASSIVE;
}

/* -props and -units: what to change before checking, and where to save. */
typedef struct {
    cstring_t mpq, map, save;
    cstring_t sets[MAPTOOL_MAX_SETS];
    uint32_t num_sets;
    int32_t margins[4], add[4];
    bool margined, sized;
} mapToolProps_t;

/* -set N:FIELD=VALUE on placement N of war3mapUnits.doo, a field of w3_unit_fields' names, as the Unit Properties
 * dialog sets it (W3_SetUnitField; the level unbounded, as maptool reads no MaxHeroLevel). */
static bool MapTool_SetUnit(w3UnitTables_t const *t, unitsFile_t *units, cstring_t set) {
    uint32_t n;
    char name[16];
    double v;
    if (sscanf(set, "%u:%15[a-z]=%lf", &n, name, &v) == 3 && n < ARRAY_COUNT(units->units)) {
        w3UnitField_t const f = W3_UnitFieldByName(name);
        dooUnit_t *u = &units->units[n];
        if (f < W3_UF_COUNT) return W3_SetUnitField(u, W3_UnitRow(t, u->id), &(w3UnitSet_t){ f, v, 0 }), true;
    }
    printf("units: -set %s names no placement field\n", set);
    return false;
}

/* Whether a start location stands at its war3map.w3i player's start. */
static bool MapTool_AtStart(w3iFile_t const *w3i, dooUnit_t const *u) {
    for (uint32_t i = 0; w3i && i < ARRAY_COUNT(w3i->playerList); i++) {
        w3iPlayer_t const *p = &w3i->playerList[i];
        if (p->number == u->player)
            return fabsf(p->start[0] - u->pos[0]) <= W3_UNIT_EPSILON && fabsf(p->start[1] - u->pos[1]) <= W3_UNIT_EPSILON;
    }
    return false;
}

/* -units: every placement of war3mapUnits.doo against World Editor's defaults for a new one (w3_units.c), with the
 * -data archives' tables; it counts the placements that break each rule by kind, the owners that are no player of the
 * map's war3map.w3i nor its neutrals, and the start locations away from their player's start. -v names the first
 * placement breaking each rule. Any -set changes the placements first, and -save writes the map. The exit status is 1
 * only when the map or a table cannot be read, a -set names nothing or the save fails. */
static int MapTool_Units(mapToolProps_t const *p, bool verbose) {
    cstring_t const mpq = p->mpq, map = p->map;
    static cstring_t const kinds[W3_UK_COUNT] = { "unit", "building", "hero", "item", "start" };
    uint32_t size, broken[W3_UR_COUNT] = { 0 }, first[W3_UR_COUNT], placed[W3_UK_COUNT] = { 0 };
    uint32_t kept[W3_UK_COUNT] = { 0 }, unknown = 0, owners = 0, away = 0, top = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3UnitTables_t tables = { .path = &path };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("units %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *file = W3Map_Find(&doc, "war3mapUnits.doo");
    w3MapFile_t const *w3i = W3Map_Find(&doc, "war3map.w3i");
    cstring_t why = !w3e || !w3e->data ? "no war3map.w3e the codecs read" : !file || !file->data ?
                    "no war3mapUnits.doo the codecs read" : !W3_LoadUnitTables(&tables) ?
                    "a table missing from the -data archives" : NULL;
    if (why) {
        printf("units %s: %s\n", map, why);
        W3_FreeUnitTables(&tables), W3_FreePathTables(&path), W3Map_Free(&doc), free(data);
        return 1;
    }
    w3iFile_t const *info = w3i ? w3i->data : NULL;
    unitsFile_t *units = file->data;
    bool ok = true;
    FOR_LOOP(i, p->num_sets) ok &= MapTool_SetUnit(&tables, units, p->sets[i]);
    uint32_t const neutral = W3_NeutralSlot(info);
    w3UnitSite_t site = { .w3e = w3e->data, .subver = units->subver };
    FOR_EACH_ARRAY(dooUnit_t, u, units->units) {
        uint32_t const at = (uint32_t)(u - units->units);
        top = MAX(top, u->editorId + 1);
        owners += !MapTool_KnownOwner(info, u->player);
        if (!W3_UnitSiteOf(&tables, u->id, &site)) {
            unknown++;
            continue;
        }
        site.player = u->player, site.hostile = u->player == neutral;
        away += site.kind == W3_UK_START && !MapTool_AtStart(info, u);
        uint32_t const mask = W3_UnitCheck(&site, u);
        placed[site.kind]++, kept[site.kind] += !mask;
        FOR_LOOP(r, W3_UR_COUNT) if (mask & 1u << r) first[r] = broken[r]++ ? first[r] : at;
    }
    printf("units %s: %u placements (subversion %u, neutrals from %u), %u of ids no table lists, %u owned by no player "
           "of the map, %u start locations away from their player's start; next creation number %u\n", map,
           ARRAY_COUNT(units->units), units->subver, neutral, unknown, owners, away, top);
    FOR_LOOP(k, W3_UK_COUNT)
        if (placed[k]) printf("  %-9s %8u, %u keep every rule (%.2f%%)\n", kinds[k], placed[k], kept[k],
                              100.0 * kept[k] / placed[k]);
    FOR_LOOP(r, W3_UR_COUNT) {
        if (!broken[r]) continue;
        dooUnit_t const *u = &units->units[first[r]];
        printf("  %-9s %8u", W3_UnitRuleName((w3UnitRule_t)r), broken[r]);
        if (verbose)
            printf("  first #%u %.4s player %u at (%.2f, %.2f, %.2f) angle %.4f life %d mana %d gold %u acquire %.1f "
                   "level %u random %u/%u", first[r], (char const *)&u->id, u->player, u->pos[0], u->pos[1], u->pos[2],
                   u->angle, u->life, u->mana, u->gold, u->acquire, u->level, u->random, u->randLevel);
        printf("\n");
    }
    if (ok && p->save && !W3Map_Save(&doc, p->save, err, sizeof(err))) printf("units: save failed: %s\n", err), ok = 0;
    W3_FreeUnitTables(&tables), W3_FreePathTables(&path), W3Map_Free(&doc), free(data);
    return !ok;
}

/* -shadows: bake war3map.shd from the map's terrain, cliff models and doodads and the -data archives' tables and
 * models (w3_shadow.c), and count the cells shadowed in both, only in the map and only in the rebuild. Exit status 0
 * only when every cell matches. */
static int MapTool_Shadows(cstring_t mpq, cstring_t map, cstring_t save) {
    uint32_t size, both = 0, mine = 0, theirs = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3ShadowTables_t tables = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size), *built = NULL;
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("shadows %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *shd = W3Map_Find(&doc, "war3map.shd");
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo");
    blobFile_t const *cells = shd && shd->data ? shd->data : NULL;
    uint32_t const n = cells ? ARRAY_COUNT(cells->bytes) : 0;
    cstring_t why = !w3e || !w3e->data ? "no war3map.w3e the codecs read" : !cells ? "no war3map.shd" :
                    doo && !doo->data ? "a war3map.doo the codecs do not read" :
                    !W3_ShadowsFit(w3e->data, n) ? "a war3map.shd not as large as its terrain's pathing" :
                    !W3_LoadShadowTables(&tables) ? "a table missing from the -data archives" :
                    !(built = malloc(n)) ? "no memory for the rebuilt cells" : NULL;
    w3Shadows_t in = { .w3e = why ? NULL : w3e->data, .doo = doo ? doo->data : NULL };
    if (!why) W3_ShadowsFor(&tables, &in, map);
    /* Every cell: no side is longer than all n cells, and the bake clips its rectangle to the map. */
    if (!why && !W3_BuildShadows(&in, built, (w3CellRect_t){ 0, 0, (int32_t)n, (int32_t)n })) why = "no shadows baked";
    if (why) {
        printf("shadows %s: %s\n", map, why);
        free(built), W3_FreeShadowTables(&tables), W3Map_Free(&doc), free(data);
        return 1;
    }
    FOR_LOOP(i, n) {
        bool const a = built[i], b = cells->bytes[i];
        both += a && b, mine += a && !b, theirs += !a && b;
    }
    FILE *out = save ? fopen(save, "wb") : NULL;
    if (save && (!out || fwrite(built, 1, n, out) != n)) printf("shadows %s: cannot write %s\n", map, save);
    if (out) fclose(out);
    printf("shadows %s: %u cells, %u shadowed in both, %u only in the map, %u only rebuilt; %.3f%% match\n", map, n,
           both, theirs, mine, n ? 100.0 * (n - mine - theirs) / n : 100.0);
    free(built), W3_FreeShadowTables(&tables), W3Map_Free(&doc), free(data);
    return mine || theirs;
}

#include "tools/maptool_models.inc"
#include "tools/maptool_objects.inc"

static void errorf(cstring_t fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}

handle_t FS_OpenFile(cstring_t fileName) {
    return Viewer_OpenFile(archives, sizeof(archives) / sizeof(archives[0]), fileName);
}

void FS_CloseFile(handle_t file) {
    Viewer_CloseFile(file);
}

bool FS_ExtractFile(cstring_t toExtract, cstring_t extracted) {
    return Viewer_ExtractFile(archives, sizeof(archives) / sizeof(archives[0]), toExtract, extracted);
}

bool FS_FileExists(cstring_t fileName) {
    return Viewer_FileExists(archives, sizeof(archives) / sizeof(archives[0]), fileName);
}

handle_t MemAlloc(long size) { return Viewer_MemAlloc(size); }
void MemFree(handle_t mem) { Viewer_MemFree(mem); }

void Sys_Quit(void) { exit(0); }

static void MapTool_Pan(float xrel, float yrel) {
    float const scale = camera.target_distance * 0.0025f;
    camera.position.x -= xrel * scale;
    camera.position.y += yrel * scale;
}

static void BuildMapCamera(refExport_t const *re, viewDef_t *viewdef) {
    if (!tr.world) {
        Matrix4_identity(&viewdef->viewProjectionMatrix);
        Matrix4_identity(&viewdef->lightMatrix);
        return;
    }
    vec2_t size = GetWar3MapSize(tr.world);
    vec3_t target = {
        camera.position.x,
        camera.position.y,
        re->GetHeightAtPoint(camera.position.x, camera.position.y) - 128.0f + camera.z_offset,
    };
    float radius = MAX(size.x, size.y) * 0.65f + 600.0f;
    size2_t window = R_GetWindowSize();
    float aspect = window.height ? (float)window.width / (float)window.height : 1.0f;

    mat4_t proj, view;
    quaternion_t quat = Quaternion_fromEuler(&camera.viewangles, ROTATE_ZYX);
    Matrix4_perspective(&proj, camera.fov, aspect, 100.0f, 5000.0f);
    Matrix4_fromViewQuat(&target, &quat, camera.target_distance, &view);
    Matrix4_multiply(&proj, &view, &viewdef->viewProjectionMatrix);
    Matrix4_sunLight(&(vec3_t){ -40, 0, 60 }, &target, radius, &viewdef->lightMatrix);
}

#include "tools/maptool_props.inc"

/* The viewer: the map in a window with the orbit camera until Escape or the window closes. */
static int MapTool_View(char const *mpq, char const *mapPath) {
    if (!Viewer_AddArchive(archives, sizeof(archives) / sizeof(archives[0]), mpq)) {
        return 1;
    }
    Tool_SetSheetHost(archives, sizeof(archives) / sizeof(archives[0]));

    refExport_t re = R_GetAPI((refImport_t){
        .FS_ReadFile = Tool_FS_ReadFile,
        .FS_FreeFile = Tool_FS_FreeFile,
        .MemAlloc = MemAlloc,
        .MemFree = MemFree,
        .LoadSlk = Stb_SlkLoad,
        .error = errorf,
    });

    fprintf(stderr, "maptool: renderer init\n");
    re.Init(VIEWER_WINDOW_WIDTH, VIEWER_WINDOW_HEIGHT);
    fprintf(stderr, "maptool: renderer ready\n");

    fprintf(stderr, "maptool: registering map %s\n", mapPath);
    re.RegisterMap(mapPath);
    if (!tr.world) {
        fprintf(stderr, "Failed to register map: %s\n", mapPath);
        re.Shutdown();
        Viewer_CloseArchives(archives, sizeof(archives) / sizeof(archives[0]));
        return 1;
    }

    vec2_t mapSize = GetWar3MapSize(tr.world);
    camera.position = (vec2_t){
        tr.world->center.x + mapSize.x * 0.5f,
        tr.world->center.y + mapSize.y * 0.5f,
    };
    camera.target_distance = 1650.0f;
    camera.fov = 50.0f;
    camera.z_offset = 0.0f;
    g_map_path = mapPath;

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                running = false;
            } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                camera.dragging = true;
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                camera.dragging = false;
            } else if (event.type == SDL_MOUSEMOTION && camera.dragging) {
                MapTool_Pan((float)event.motion.xrel, (float)event.motion.yrel);
            } else if (event.type == SDL_MOUSEWHEEL && event.wheel.y != 0) {
                float const factor = powf(0.85f, (float)(-event.wheel.y));
                camera.target_distance = MAX(400.0f, MIN(4000.0f, camera.target_distance * factor));
            }
        }

        viewDef_t viewdef = { 0 };
        BuildMapCamera(&re, &viewdef);
        viewdef.viewport = (rect_t){ 0, 0, 1, 1 };
        viewdef.scissor = (rect_t){ 0, 0, 1, 1 };
        viewdef.time = SDL_GetTicks();
        viewdef.deltaTime = 16;
        viewdef.lerpfrac = 0.0f;
        viewdef.rdflags = 0;
        Matrix4_identity(&viewdef.textureMatrix);

        re.BeginFrame();
        re.RenderFrame(&viewdef);
        Tool_DrawString(&re, "maptool: orbit camera", 10, 10);
        Tool_DrawString(&re, g_map_path, 10, 28);
        re.EndFrame();
    }

    re.Shutdown();
    Viewer_CloseArchives(archives, sizeof(archives) / sizeof(archives[0]));
    return 0;
}

#include "tools/maptool_newmap.inc"
#include "tools/maptool_mapscript.inc"
#include "tools/maptool_melee.inc"

int main(int argc, char **argv) {
    char const *mpq = NULL, *mapPath = NULL, *save = NULL, *script = NULL, *data[8];
    uint32_t num_data = 0;
    bool roundtrip = false, pathing = false, tileset = false, doodads = false, units = false, shadows = false;
    bool minimap = false, props = false, models = false, regions = false, cameras = false, check = false;
    bool jassgen = false, scenario = false, verbose = false, add = false, rected = false, aimed = false;
    bool newmap = false, objects = false, melee = false;
    float rect[4], at[2];
    mapToolProps_t p = { 0 };
    mapToolScen_t sc = { 0 };
    mapToolObjects_t o = { 0 };
    int taken;

    /* The switches that only choose what maptool does or how much it says, one row each. */
    struct { char const *name; bool *on; } const modes[] = {
        { "-roundtrip", &roundtrip }, { "-pathing", &pathing }, { "-tileset", &tileset }, { "-doodads", &doodads },
        { "-units", &units }, { "-shadows", &shadows }, { "-minimap", &minimap }, { "-script", &check },
        { "-models", &models }, { "-props", &props }, { "-regions", &regions }, { "-cameras", &cameras },
        { "-add", &add }, { "-jassgen", &jassgen }, { "-scenario", &scenario }, { "-newmap", &newmap },
        { "-objects", &objects }, { "-melee", &melee }, { "-v", &verbose },
    };

    for (int i = 1; i < argc; i++) {
        uint32_t m = 0;
        while (m < sizeof(modes) / sizeof(*modes) && strcmp(argv[i], modes[m].name))
            m++;
        if (m < sizeof(modes) / sizeof(*modes)) {
            *modes[m].on = true;
        } else if (!strcmp(argv[i], "-j")) {
            if (++i >= argc) return usage(), 1;
            script = argv[i];
        } else if ((!strcmp(argv[i], "-new") || !strcmp(argv[i], "-obj") || !strcmp(argv[i], "-place")) &&
                   i + 1 < argc && o.num_edits < MAPTOOL_MAX_EDITS) {
            o.edits[o.num_edits].op = argv[i][2] == 'e' ? 'n' : argv[i][2] == 'b' ? 'o' : 'p';
            o.edits[o.num_edits++].arg = argv[++i];
        } else if (!strcmp(argv[i], "-region") && i + 1 < argc) {
            rected = sscanf(argv[++i], "%f,%f,%f,%f", &rect[0], &rect[1], &rect[2], &rect[3]) == 4;
        } else if (!strcmp(argv[i], "-camera") && i + 1 < argc) {
            aimed = sscanf(argv[++i], "%f,%f", &at[0], &at[1]) == 2;
        } else if ((taken = MapTool_ScenarioArg(&sc, argc, argv, &i))) {
            if (taken < 0) return usage(), 1;
        } else if (!strcmp(argv[i], "-set") && i + 1 < argc && p.num_sets < MAPTOOL_MAX_SETS) {
            p.sets[p.num_sets++] = argv[++i];
        } else if ((!strcmp(argv[i], "-margins") || !strcmp(argv[i], "-resize")) && i + 1 < argc) {
            if (!MapTool_Sides(&p, argv[i], argv[i + 1])) return usage(), 1;
            i++;
        } else if (!strcmp(argv[i], "-data")) {
            if (++i >= argc || num_data == sizeof(data) / sizeof(*data)) return usage(), 1;
            data[num_data++] = argv[i];
        } else if (!strcmp(argv[i], "-save")) {
            if (++i >= argc) return usage(), 1;
            save = argv[i];
        } else if (!strncmp(argv[i], "-mpq=", 5)) {
            mpq = argv[i] + 5;
        } else if (!strcmp(argv[i], "-mpq")) {
            if (++i >= argc) return usage(), 1;
            mpq = argv[i];
        } else if (!strncmp(argv[i], "-map=", 5)) {
            mapPath = argv[i] + 5;
        } else if (!strcmp(argv[i], "-map")) {
            if (++i >= argc) return usage(), 1;
            mapPath = argv[i];
        } else if (argv[i][0] != '-' && !mapPath) {
            mapPath = argv[i];
        } else {
            return usage(), 1;
        }
    }

    if (roundtrip && mapPath) return MapTool_RoundTrip(mpq, mapPath, save, verbose);
    if (newmap && mapPath) return MapTool_NewMapCompare(mpq, mapPath, verbose);
    if (props && mapPath && !num_data) return p.mpq = mpq, p.map = mapPath, p.save = save, MapTool_Props(&p);
    if (cameras && mapPath) return MapTool_Cameras(mpq, mapPath, verbose);
    if (add && mapPath && rected && aimed && save) return MapTool_Add(mpq, mapPath, rect, at, save);
    bool const making = newmap && !mapPath && save;
    if ((((pathing || tileset || doodads || units || shadows || minimap || models || regions || check || jassgen ||
           scenario || objects || melee || props) && mapPath) || making) && (num_data || scenario)) {
        /* The tools' search takes the first archive that holds a file: the map's own (-models) first, then the last
         * -data. */
        if (models && !mpq && !Viewer_AddArchive(archives, sizeof(archives) / sizeof(archives[0]), mapPath))
            errorf("maptool: cannot open %s", mapPath);
        for (uint32_t i = num_data; i-- > 0;)
            if (!Viewer_AddArchive(archives, sizeof(archives) / sizeof(archives[0]), data[i]))
                errorf("maptool: cannot open %s", data[i]);
        o.mpq = mpq, o.map = mapPath, o.save = save, o.verbose = verbose;
        jass_sethost(&(jassHost_t){ .MemAlloc = Tool_MemAlloc, .MemFree = Tool_MemFree });
        int const status = making ? MapTool_NewMapSave(save) : objects ? MapTool_Objects(&o) :
                           melee ? MapTool_Melee(mpq, mapPath, verbose) :
                           check ? MapTool_Script(mpq, mapPath, script, save, verbose) :
                           pathing ? MapTool_Pathing(mpq, mapPath, verbose) :
                           tileset ? MapTool_Tileset(mpq, mapPath, verbose) :
                           units || props ? (p.mpq = mpq, p.map = mapPath, p.save = save, props ? MapTool_Props(&p) : MapTool_Units(&p, verbose)) :
                           regions ? MapTool_Regions(mpq, mapPath, verbose) :
                           doodads ? MapTool_Doodads(mpq, mapPath, verbose) :
                           models ? MapTool_Models(mpq, mapPath, verbose) :
                           jassgen ? (save ? MapTool_JassSave(mpq, mapPath, save) : MapTool_JassGen(mpq, mapPath, verbose)) :
                           scenario ? (sc.mpq = mpq, sc.map = mapPath, sc.save = save, MapTool_Scenario(&sc)) :
                           shadows ? MapTool_Shadows(mpq, mapPath, save) : MapTool_Minimap(mpq, mapPath, save, verbose);
        Viewer_CloseArchives(archives, sizeof(archives) / sizeof(archives[0]));
        return status;
    }
    if (!mpq || !mapPath || roundtrip || pathing || tileset || doodads || units || shadows || minimap || props ||
        models || regions || cameras || add || check || jassgen || scenario || newmap || objects || melee) {
        usage();
        return 1;
    }
    return MapTool_View(mpq, mapPath);
}
