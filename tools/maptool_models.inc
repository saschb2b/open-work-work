/*
 * maptool_models.inc - maptool -models (included by maptool.c): resolve every placement of a map's war3map.doo and
 * war3mapUnits.doo to the model the editor's viewport draws for it (games/warcraft-3/common/w3_models.c) and count
 * what they resolve to. docs/editor/models.md.
 */

/* Whether the map or the -data archives hold a model, with the renderer's own retry (R_LoadModel): where the path is
 * missing, its extension and one trailing digit go and .mdx comes on. */
static bool MapTool_ModelExists(cstring_t path) {
    size_t const n = sizeof(archives) / sizeof(archives[0]);
    char stem[MAX_PATHLEN];
    if (Viewer_FileExists(archives, n, path)) return true;
    snprintf(stem, sizeof(stem), "%s", path);
    char *end = strrchr(stem, '.') ? strrchr(stem, '.') : stem + strlen(stem);
    if (end > stem && isdigit((unsigned char)end[-1])) end--;
    snprintf(end, sizeof(stem) - (size_t)(end - stem), ".mdx");
    return Viewer_FileExists(archives, n, stem);
}

/* What -models counts a placement as: its own model (a custom object's among them), its row's model missing, a start
 * location, a random unit or building, no row. */
typedef enum {
    MODEL_OWN, MODEL_CUSTOM, MODEL_MISSING, MODEL_START, MODEL_RANDOM, MODEL_UNLISTED, MODEL_KINDS
} mapToolModel_t;
static cstring_t const maptool_model_kinds[MODEL_KINDS] = { "model", "custom", "missing", "start", "random",
                                                            "unlisted" };

/* One placement of war3map.doo (units false) or war3mapUnits.doo: what its model resolves to; -v names a missing
 * model or an unlisted id the first time it comes. */
static mapToolModel_t MapTool_Model(w3ModelTables_t const *t, w3MapObjects_t const *objs, bool units, uint32_t id,
                                    uint32_t var, bool verbose) {
    static uint32_t named[4096], num_named;
    w3ModelTable_t table;
    char path[MAX_PATHLEN] = "";
    w3ModelRow_t row;
    w3ModelRow_t const *base = W3_MapModelRow(t, objs, units, id, &table, &row);
    /* The Frozen Throne's models: without War3x.mpq among the -data archives none of them is there to pick. */
    w3ModelPick_t const pick = { var, 1, MapTool_ModelExists };
    bool const random = units && (id == W3_RANDOM_UNIT || id == W3_RANDOM_BUILDING);
    mapToolModel_t const kind = units && id == W3_START_LOCATION ? MODEL_START : random ? MODEL_RANDOM :
                                !base ? MODEL_UNLISTED :
                                !W3_RowModel(&row, table, &pick, path, sizeof(path)) ||
                                !MapTool_ModelExists(path) ? MODEL_MISSING : base->id != id ? MODEL_CUSTOM : MODEL_OWN;
    bool seen = false;
    FOR_LOOP(i, num_named) seen |= named[i] == id;
    if (verbose && !seen && (kind == MODEL_MISSING || kind == MODEL_UNLISTED)) {
        if (num_named < sizeof(named) / sizeof(*named)) named[num_named++] = id;
        printf("  %-8s %.4s  %s\n", maptool_model_kinds[kind], (char const *)&id, path);
    }
    return kind;
}

/* The types a map shows, as the editor keeps a model for each (ed_models.c): war3map.doo's by id and variation,
 * war3mapUnits.doo's by id; at most MAPTOOL_TYPES. */
#define MAPTOOL_TYPES 8192 // types -models tells apart in one map: far past the editor's ED_MODEL_SLOTS / 2 (1024)
static uint32_t MapTool_Types(uint64_t *keys, uint32_t n, bool units, uint32_t id, uint32_t variation) {
    uint64_t const key = (uint64_t)id << 32 | (units ? 1u << 31 : variation);
    FOR_LOOP(i, n) if (keys[i] == key) return n;
    if (n < MAPTOOL_TYPES) keys[n++] = key;
    return n;
}

/* -models: every placement of war3map.doo (its terrain doodads drawn with the cliffs, so not counted) and
 * war3mapUnits.doo resolved to the model the editor draws for it, from the -data archives' tables (w3_models.c) and the
 * map's and the archives' files; counted by what it resolves to. Exit status 1 only when the map or a table cannot be
 * read. */
static int MapTool_Models(cstring_t mpq, cstring_t map, bool verbose) {
    static cstring_t const names[W3_MODEL_TABLES] = { "war3map.w3d", "war3map.w3b", "war3map.w3u", "war3map.w3t" };
    static uint64_t keys[MAPTOOL_TYPES];
    uint32_t size, counts[2][MODEL_KINDS] = { { 0 } }, types = 0;
    w3MapObjects_t objs = { { NULL } };
    char err[160] = "";
    w3MapDoc_t doc;
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3ModelTables_t tables = { .path = &path };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("models %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo"), *units = W3Map_Find(&doc, "war3mapUnits.doo");
    FOR_LOOP(i, W3_MODEL_TABLES) {
        w3MapFile_t const *f = W3Map_Find(&doc, names[i]);
        objs.files[i] = f ? f->data : NULL;
        if (f && !f->data) printf("models %s: %s is unread; its objects are counted unlisted\n", map, names[i]);
    }
    cstring_t const why = (doo && !doo->data) || (units && !units->data) ? "a placement file the codecs do not read" :
                          !W3_LoadModelTables(&tables) ? "a table missing from the -data archives" : NULL;
    if (why) {
        printf("models %s: %s\n", map, why);
        W3_FreeModelTables(&tables), W3Map_Free(&doc), free(data);
        return 1;
    }
    dooFile_t const *d = doo ? doo->data : NULL;
    unitsFile_t const *u = units ? units->data : NULL;
    if (d) FOR_EACH_ARRAY(dooDoodad_t, p, d->doodads) {
        counts[0][MapTool_Model(&tables, &objs, false, p->id, p->variation, verbose)]++;
        types = MapTool_Types(keys, types, false, p->id, p->variation);
    }
    if (u) FOR_EACH_ARRAY(dooUnit_t, p, u->units) {
        counts[1][MapTool_Model(&tables, &objs, true, p->id, p->variation, verbose)]++;
        types = MapTool_Types(keys, types, true, p->id, 0);
    }
    printf("models %s: %u types;", map, types);
    FOR_LOOP(i, 2) {
        printf(" %s", i ? "; units" : "doodads");
        FOR_LOOP(k, MODEL_KINDS) printf(" %u %s", counts[i][k], maptool_model_kinds[k]);
    }
    printf("\n");
    W3_FreeModelTables(&tables), W3Map_Free(&doc), free(data);
    return 0;
}
