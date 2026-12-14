/*
 * maptool_newmap.inc - maptool -newmap (included by maptool.c, docs/editor/new-map.md). With a map: the map World
 * Editor's New Map makes at the map's size, tileset, tile lists and camera margins (w3_newmap.c) against the map, for
 * what a map keeps from New Map until its author changes it: the terrain's centre, its map edge, the playable area and
 * the camera bounds. -v prints what else New Map decides as the map holds it: the most common of each field of the
 * map edge's vertices, the dry water level, war3map.w3i's versions, flags, fog, tables, players and forces, and where
 * war3map.wts numbers its texts from. Without a map and with -save: the map New Map makes from the -data archives'
 * World Editor files at [WorldEditMisc]'s size and tileset, as the launch test plays it.
 */

static bool MapTool_DefaultTriggers(stbIniCache_t const *strings, bool tft, w3Triggers_t *out); /* maptool_mapscript.inc */

#define MAPTOOL_NEW_SEED 1 // New Map's generator seed for -save: one map, the same at every run
#define MAPTOOL_TEXT 160   // bytes; a World Editor string -save writes, as the editor's ED_MAX_STRING
#define MAPTOOL_DEPTH 4    // keys a World Editor string may name in turn, as the editor's ED_STRING_DEPTH
#define MAPTOOL_FIELDS 8   // vertex fields -v counts: height, water level, layer, cliff type, ground, flags, variations
#define MAPTOOL_BINS 0x4000 // values a counted vertex field takes at most: a 14-bit height or water level

/* The map edge's vertex fields -v counts, as W3E_DecodeVertex gives them, and the values each takes. */
static struct { cstring_t key; uint32_t bins; } const maptool_new_fields[MAPTOOL_FIELDS] = {
    { "height", MAPTOOL_BINS },
    { "water", MAPTOOL_BINS },
    { "layer", 16 },
    { "cliff", 16 },
    { "ground", 16 },
    { "flags", 256 },
    { "gvar", 32 },
    { "cvar", 8 },
};

/* The vertex at index i of either version of war3map.w3e. */
static war3mapVertex_t MapTool_Vertex(w3eFile_t const *e, size_t i) {
    war3mapVertex_t v;
    uint8_t const *raw = e->version >= 12 ? (uint8_t const *)&e->verts12[i] : (uint8_t const *)&e->verts[i];
    W3E_DecodeVertex(raw, e->version, &v);
    return v;
}

/* The most common of n values counted in hist and its share. */
static void MapTool_Mode(cstring_t key, uint32_t const *hist, uint32_t bins, uint32_t n) {
    uint32_t best = 0;
    FOR_LOOP(i, bins) if (hist[i] > hist[best]) best = i;
    printf(" %s=0x%X (%.2f)", key, best, n ? (double)hist[best] / n : 0.0);
}

/* -v: the map's own choices where New Map makes one. The ground byte's flags are the version 11 byte's high nibble. */
static void MapTool_NewMapFacts(w3eFile_t const *e, w3iFile_t const *w, wtsFile_t const *wts, bool crlf) {
    static uint32_t hist[MAPTOOL_FIELDS][MAPTOOL_BINS], dry[MAPTOOL_BINS];
    uint32_t n = 0, wet = 0;
    memset(hist, 0, sizeof(hist)), memset(dry, 0, sizeof(dry));
    FOR_LOOP(i, (size_t)e->width * e->height) {
        war3mapVertex_t const v = MapTool_Vertex(e, i);
        uint8_t const flags = e->version >= 12 ? 0 : e->verts[i].ground & 0xF0;
        if (!v.water) dry[v.waterlevel]++, wet++;
        if (!v.mapedge) continue;
        uint32_t const value[MAPTOOL_FIELDS] = { v.accurate_height, v.waterlevel, v.level, v.cliff, v.ground, flags,
                                                 v.groundVariation, v.cliffVariation };
        FOR_LOOP(f, MAPTOOL_FIELDS) hist[f][MIN(value[f], maptool_new_fields[f].bins - 1)]++;
        n++;
    }
    printf("  map edge:");
    FOR_LOOP(f, MAPTOOL_FIELDS) MapTool_Mode(maptool_new_fields[f].key, hist[f], maptool_new_fields[f].bins, n);
    MapTool_Mode(" dry water", dry, MAPTOOL_BINS, wet);
    printf("\n  war3map.w3i: format %u, editor %u, flags 0x%X, fog %u %g %g %g %02X%02X%02X%02X, "
           "water %02X%02X%02X%02X, background %d, tables %d%d%d%d, %u players, %u forces\n", w->format, w->editor,
           w->flags, w->fogStyle,
           w->fogStart, w->fogEnd, w->fogDense, w->fogColor[0], w->fogColor[1], w->fogColor[2], w->fogColor[3],
           w->water[0], w->water[1], w->water[2], w->water[3], (int)w->background, w->hasUpg, w->hasTech, w->hasUnits,
           w->hasItems, ARRAY_COUNT(w->playerList), ARRAY_COUNT(w->forces));
    if (wts && ARRAY_COUNT(wts->strings))
        printf("  war3map.wts: %u texts from id %u, %s\n", ARRAY_COUNT(wts->strings), wts->strings[0].id,
               crlf ? "ending CR LF CR LF" : "ending otherwise");
}

/* -newmap <map>: New Map's map at the map's size, tileset, tile lists and margins against the map. Exit status 0 when
 * the centre, every vertex's map edge flag, the playable area and the camera bounds agree. */
static int MapTool_NewMapCompare(cstring_t mpq, cstring_t map, bool verbose) {
    static uint32_t const none[W3_CELL_IDS];
    uint32_t size;
    char err[160] = "";
    w3MapDoc_t doc, made;
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("newmap %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *fe = W3Map_Find(&doc, "war3map.w3e"), *fi = W3Map_Find(&doc, "war3map.w3i");
    w3MapFile_t const *fs = W3Map_Find(&doc, "war3map.wts");
    w3eFile_t const *e = fe ? fe->data : NULL;
    w3iFile_t const *w = fi ? fi->data : NULL;
    w3NewMap_t in = { .rarity = none, .layer = 2, .texts = { "", "", "", "", "", "" } };
    if (e && w) {
        in.width = e->width - 1, in.height = e->height - 1, in.tileset = e->tileset;
        in.grounds = e->grounds, ARRAY_COUNT(in.grounds) = ARRAY_COUNT(e->grounds);
        in.cliffs = e->cliffs, ARRAY_COUNT(in.cliffs) = ARRAY_COUNT(e->cliffs);
        memcpy(in.margins, w->margins, sizeof(in.margins));
    }
    if (!e || !w || !W3_NewMap(&in, &made, err, sizeof(err))) {
        cstring_t const why = !e ? "no war3map.w3e the codecs read" : !w ? "no war3map.w3i the codecs read" : err;
        printf("newmap %s: %s\n", map, why);
        W3Map_Free(&doc), free(data);
        return 1;
    }
    w3eFile_t const *ne = W3Map_Find(&made, "war3map.w3e")->data;
    w3iFile_t const *ni = W3Map_Find(&made, "war3map.w3i")->data;
    uint32_t edges = 0;
    FOR_LOOP(i, (size_t)e->width * e->height) edges += MapTool_Vertex(e, i).mapedge != MapTool_Vertex(ne, i).mapedge;
    bool const centre = ne->center[0] == e->center[0] && ne->center[1] == e->center[1];
    bool const play = ni->width == w->width && ni->height == w->height;
    bool const camera = !memcmp(ni->camera, w->camera, sizeof(w->camera));
    printf("newmap %s: %ux%u %c; centre %s, map edge differs on %u of %u vertices, playable area %s, "
           "camera bounds %s\n", map, in.width, in.height, e->tileset, centre ? "same" : "DIFFERS", edges, e->width * e->height,
           play ? "same" : "DIFFERS", camera ? "same" : "DIFFER");
    bool crlf = false;
    if (verbose && fs) {
        uint32_t const n = ARRAY_COUNT(fs->bytes);
        crlf = n >= W3_WTS_END && !memcmp(fs->bytes + n - W3_WTS_END, "\r\n\r\n", W3_WTS_END);
    }
    if (verbose) MapTool_NewMapFacts(e, w, fs ? fs->data : NULL, crlf);
    W3Map_Free(&made), W3Map_Free(&doc), free(data);
    return !centre || edges || !play || !camera;
}

/* A World Editor string of the -data archives, a value that names another key followed as the editor follows it,
 * quotes taken off; the key itself, logged, when the strings lack it. */
static void MapTool_String(stbIniCache_t const *ini, cstring_t key, char *out) {
    cstring_t value = Stb_IniCacheFind(ini, "WorldEditStrings", key), next;
    for (int i = 0; value && i < MAPTOOL_DEPTH && !strncmp(value, "WESTRING_", 9); i++) {
        if (!(next = Stb_IniCacheFind(ini, "WorldEditStrings", value))) break;
        value = next;
    }
    /* on stderr: -trigtext's stdout is the triggers' text (it was "newmap:" on stdout when only -newmap asked) */
    if (!value) fprintf(stderr, "maptool: World Editor's strings have no %s; the key stands for it\n", key), value = key;
    size_t const len = strlen(value), quoted = len >= 2 && value[0] == '"' && value[len - 1] == '"';
    snprintf(out, MAPTOOL_TEXT, "%.*s", (int)(len - 2 * quoted), value + quoted);
}

/* The first of the tileset's cliff types whose CliffTypes.slk groundTile is the tile, as the editor's New Map picks it
 * (ed_newmap.c's Ed_NewMapCliff); the list's first when none is. */
static uint32_t MapTool_NewCliff(mapToolList_t const *l, uint32_t tile) {
    FOR_LOOP(i, l->num) FOR_LOOP(r, l->count) if (l->rows[r].id == l->list[i] && l->rows[r].ground == tile) return i;
    return 0;
}

/* A text file of the -data archives as one string; NULL when they lack it. */
static char *MapTool_Text(cstring_t name) {
    void *buf;
    int const size = MapTool_DataRead(name, &buf);
    char *text = size >= 0 ? malloc((size_t)size + 1) : NULL;
    if (text) memcpy(text, buf, (size_t)size), text[size] = '\0';
    if (size >= 0) MapTool_DataRelease(buf);
    return text;
}

/* -newmap -save: the map New Map makes with World Editor's own choices: [WorldEditMisc]'s DefaultMapSize and
 * DefaultTileset, the tileset's first tile and the cliff type on it, ground zero, no water, no random heights, the
 * camera margins every size takes, and the DEFAULT_ texts; a .w3x is The Frozen Throne's. */
static int MapTool_NewMapSave(cstring_t save) {
    static cstring_t const keys[W3N_COUNT] = { "WESTRING_DEFAULT_MAPNAME", "WESTRING_DEFAULT_MAPSUGGESTEDPLAYERS",
                                               "WESTRING_DEFAULT_MAPDESC", "WESTRING_DEFAULT_MAPAUTHOR",
                                               "WESTRING_PLAYER", "WESTRING_FORCE" };
    char *we = MapTool_Text("UI\\WorldEditStrings.txt"), *game = MapTool_Text("UI\\WorldEditGameStrings.txt");
    char *misc = MapTool_Text("UI\\WorldEditData.txt"), texts[W3N_COUNT][MAPTOOL_TEXT], err[160] = "", letter = 0;
    char *both = we && game ? malloc(strlen(we) + strlen(game) + 2) : NULL;
    stbIniCache_t strings = { 0 }, data = { 0 };
    mapToolTileRow_t *tiles = NULL, *cliffs = NULL;
    uint32_t grounds[W3_MAX_GROUNDS], types[W3_MAX_GROUNDS], ng = 0, nc = 0, rarity[W3_CELL_IDS] = { 0 }, w = 0, h = 0;
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3ShadowTables_t shades = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3MinimapTables_t mini = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    if (both) strcat(strcat(strcpy(both, we), "\n"), game); /* one text: a key is looked up in both, as in the editor */
    bool ok = both && Stb_IniCacheLoadBuffer(&strings, both) && misc && Stb_IniCacheLoadBuffer(&data, misc);
    cstring_t const size = ok ? Stb_IniCacheFind(&data, "WorldEditMisc", "DefaultMapSize") : NULL;
    cstring_t const set = ok ? Stb_IniCacheFind(&data, "WorldEditMisc", "DefaultTileset") : NULL;
    ok = size && set && sscanf(size, "%u , %u", &w, &h) == 2 && (letter = set[0]);
    FOR_LOOP(i, ok ? W3_CELL_IDS : 0) {
        char key[16];
        snprintf(key, sizeof(key), "%02u", i);
        cstring_t const weight = Stb_IniCacheFind(&data, "TerrainCellRarity", key);
        rarity[i] = weight ? (uint32_t)atoi(weight) : 0;
    }
    uint32_t const nt = MapTool_Table("TerrainArt\\Terrain.slk", maptool_tile_schema, &tiles);
    uint32_t const nr = MapTool_Table("TerrainArt\\CliffTypes.slk", maptool_cliff_schema, &cliffs);
    FOR_LOOP(i, ok ? nt : 0)
        if (W3_InTileset(tiles[i].id, (uint8_t)letter, W3_TILESET_TILE) && ng < W3_MAX_GROUNDS)
            grounds[ng++] = tiles[i].id;
    FOR_LOOP(i, ok ? nr : 0)
        if (W3_InTileset(cliffs[i].id, (uint8_t)letter, W3_TILESET_CLIFF) && nc < W3_MAX_GROUNDS)
            types[nc++] = cliffs[i].id;
    FOR_LOOP(i, W3N_COUNT) if (ok) MapTool_String(&strings, keys[i], texts[i]);
    size_t const ext = strlen(save);
    w3NewMap_t in = { .width = w, .height = h, .tileset = (uint8_t)letter, .grounds = grounds, .cliffs = types,
                      .layer = 2, .tft = ext >= 4 && !strcmp(save + ext - 4, ".w3x"), .seed = MAPTOOL_NEW_SEED,
                      .rarity = rarity, .path = &path, .shadows = &shades, .minimap = &mini };
    ARRAY_COUNT(in.grounds) = MIN(ng, W3E_GROUNDS), ARRAY_COUNT(in.cliffs) = nc;
    memcpy(in.margins, w3_new_margins, sizeof(in.margins));
    FOR_LOOP(i, W3N_COUNT) in.texts[i] = texts[i];
    mapToolList_t const list = { "cliff types", cliffs, nr, W3_TILESET_CLIFF, (uint8_t)letter, types, nc };
    in.cliff = ng ? MapTool_NewCliff(&list, grounds[0]) : 0;
    cstring_t const why = !ok ? "the -data archives lack UI\\WorldEditStrings.txt, UI\\WorldEditGameStrings.txt or "
                                "[WorldEditMisc]'s DefaultMapSize and DefaultTileset"
                        : !ng ? "the tileset has no ground tiles in the -data archives"
                        : !W3_LoadPathTables(&path) || !W3_LoadShadowTables(&shades) || !W3_LoadMinimapTables(&mini)
                            ? "a table missing from the -data archives" : NULL;
    w3MapDoc_t made;
    w3Triggers_t triggers;
    if (!why && MapTool_DefaultTriggers(&strings, in.tft, &triggers)) in.triggers = &triggers;
    bool const built = !why && W3_NewMap(&in, &made, err, sizeof(err));
    if (in.triggers) W3_FreeTriggers(&triggers);
    bool const saved = built && W3Map_Save(&made, save, err, sizeof(err));
    if (built) W3Map_Free(&made);
    printf("newmap -save %s: %s\n", save, why ? why : !saved ? err : "written");
    W3_FreePathTables(&path), W3_FreeShadowTables(&shades), W3_FreeMinimapTables(&mini);
    FS_SLKFreeRows(maptool_tile_schema, tiles, nt, sizeof(*tiles));
    FS_SLKFreeRows(maptool_cliff_schema, cliffs, nr, sizeof(*cliffs));
    Stb_IniCacheFree(&strings), Stb_IniCacheFree(&data), free(both), free(we), free(game), free(misc);
    return !saved;
}
