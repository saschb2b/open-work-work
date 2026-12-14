/*
 * maptool_objects.inc - maptool -objects (included by maptool.c): a map's object data (war3map.w3u, w3t, w3b, w3d,
 * w3q) read with the -data archives' metadata (games/warcraft-3/common/w3_objects.c), and what it cannot place
 * counted; -new, -obj and -place edit it as the editor's Object Editor and Unit palette do, and -save writes the map.
 * docs/editor/object-editor.md.
 */

#define MAPTOOL_MAX_EDITS 256 // -new, -obj and -place options -objects takes, applied in order: an upgrade of ten
                              // levels takes about 40 (a name, a tip and an icon a level); the fixture map uses 10
#define MAPTOOL_MAX_NAMED 8  // modifications -v names per kind and problem

/* -objects: the edits in the order given, and where to save. */
typedef struct {
    cstring_t mpq, map, save;
    struct { char op; cstring_t arg; } edits[MAPTOOL_MAX_EDITS]; /* op: 'n' -new, 'o' -obj, 'p' -place */
    uint32_t num_edits;
    bool verbose;
} mapToolObjects_t;

/* What -objects counts in one kind's file. */
typedef struct {
    uint32_t changed, custom, mods, scheme, unplaced, mistyped, levels, unbased;
} mapToolObjCount_t;

static w3ObjData_t maptool_obj[W3O_KINDS];
static w3ObjEnums_t maptool_enums = { .read = MapTool_DataRead, .release = MapTool_DataRelease };

/* Whether a custom id is World Editor's: the kind's letter (a unit's base's first letter), either case, then
 * W3O_ID_DIGITS digits or capitals. */
static bool MapTool_IdScheme(w3ObjKind_t k, objRecord_t const *r) {
    char const *id = (char const *)&r->id;
    char const want = w3_obj_kinds[k].letter ? w3_obj_kinds[k].letter : (char)(r->base & 0xff);
    bool ok = tolower((unsigned char)id[0]) == tolower((unsigned char)want);
    for (uint32_t i = 1; i <= W3O_ID_DIGITS; i++) ok &= isdigit((unsigned char)id[i]) || isupper((unsigned char)id[i]);
    return ok;
}

/* One record's modifications against the metadata: a field it lacks, a type other than the field's storage, a level
 * the field does not have (a repeated field's 1 to repeat, an upgrade's leveled field's 1 on, else 0). -v names the
 * first few of each. */
static void MapTool_ObjRecord(w3ObjKind_t k, objFile_t const *f, objRecord_t const *r, mapToolObjCount_t *c,
                              bool verbose) {
    w3ObjData_t const *d = &maptool_obj[k];
    uint32_t const id = r->id ? r->id : r->base;
    if (r->id) c->custom++, c->scheme += MapTool_IdScheme(k, r), c->unbased += !W3_ObjStandard(d, r->base);
    else c->changed++;
    FOR_EACH_ARRAY(objSet_t, s, r->sets) {
        FOR_EACH_ARRAY(objMod_t, m, s->mods) {
            w3ObjField_t const *fld = W3_ObjField(d, m->id);
            uint32_t const top = fld ? W3_ObjLeveled(d, fld) ? UINT32_MAX : W3_ObjColumns(d, fld) : 0;
            bool const lvl = fld && (f->head.layout & W3L_EXT) && (fld->repeat ? !m->level || m->level > top
                                                                               : m->level != 0);
            uint32_t *n = !fld ? &c->unplaced : m->type != (uint32_t)fld->store ? &c->mistyped
                        : lvl ? &c->levels : NULL;
            c->mods++;
            if (n && (*n)++ < MAPTOOL_MAX_NAMED && verbose)
                printf("  %s %.4s: %.4s %s (type %u level %u)\n", w3_obj_kinds[k].file + 8, (char const *)&id,
                       (char const *)&m->id, !fld ? "is no field of the metadata" : n == &c->mistyped ?
                       "is stored as another type than its field's" : "is at a level its field does not have",
                       m->type, m->level);
        }
    }
}

/* The kind and file of an object: a custom object of a file, else a kind whose tables list it; the file made empty
 * when the map has none. NULL, logged, when no kind knows it or the map keeps the file raw. */
static objFile_t *MapTool_ObjFile(w3MapDoc_t *doc, uint32_t id, w3ObjKind_t *kind) {
    FOR_LOOP(k, W3O_KINDS) {
        w3MapFile_t const *file = W3Map_Find(doc, w3_obj_kinds[k].file);
        objFile_t *f = file ? file->data : NULL;
        if (f && W3_ObjRecord(f, id) && W3_ObjRecord(f, id)->id == id) return *kind = k, f;
    }
    FOR_LOOP(k, W3O_KINDS) {
        if (!W3_ObjStandard(&maptool_obj[k], id)) continue;
        w3MapFile_t *file = W3Map_Find(doc, w3_obj_kinds[k].file);
        objFile_t *f = file ? file->data : W3_ObjNewFile(k);
        if (!file && f && !W3Map_AddData(doc, w3_obj_kinds[k].file, f)) W3_FreeFile(w3_obj_kinds[k].codec, f), f = NULL;
        if (!f) printf("objects: the map keeps %s raw; it is not edited\n", w3_obj_kinds[k].file);
        return *kind = k, f;
    }
    printf("objects: %.4s is no object of the map or the tables\n", (char const *)&id);
    return NULL;
}

/* -new BASE: a custom object of a standard one with World Editor's new id. */
static bool MapTool_ObjNew(w3MapDoc_t *doc, cstring_t arg) {
    uint32_t const base = FS_SLKKey(arg);
    w3ObjKind_t k;
    objFile_t *f = MapTool_ObjFile(doc, base, &k);
    uint32_t const id = f ? W3_ObjNewId(f, &maptool_obj[k], base) : 0;
    if (!id || !W3_ObjAdd(f, base, id, NULL)) {
        if (f) printf("objects: -new %s made nothing\n", arg);
        return false;
    }
    printf("objects: -new %.4s made %.4s\n", (char const *)&base, (char const *)&id);
    return true;
}

/* -obj ID.FIELD[:LEVEL]=VALUE: a field of an object set as the Object Editor sets it, a text through war3map.wts; a
 * field with a value per level (an upgrade's gnam) at LEVEL, 1 when none is given. */
static bool MapTool_ObjSet(w3MapDoc_t *doc, cstring_t arg) {
    cstring_t const dot = strchr(arg, '.'), eq = strchr(arg, '=');
    w3ObjKind_t k;
    w3ObjValue_t v;
    char fid[5] = "";
    uint32_t level = 1;
    if (dot != arg + 4 || !eq || (eq != arg + 9 && (arg[9] != ':' || sscanf(arg + 10, "%u", &level) != 1 || !level)))
        return printf("objects: -obj %s is not ID.FIELD[:LEVEL]=VALUE\n", arg), false;
    memcpy(fid, dot + 1, 4);
    objFile_t *f = MapTool_ObjFile(doc, FS_SLKKey(arg), &k);
    w3ObjField_t const *fld = f ? W3_ObjField(&maptool_obj[k], FS_SLKKey(fid)) : NULL;
    w3MapFile_t const *wts = W3Map_Find(doc, "war3map.wts");
    if (!fld) {
        if (f) printf("objects: %s is no field of %s\n", fid, w3_obj_kinds[k].meta);
        return false;
    }
    level = W3_ObjLeveled(&maptool_obj[k], fld) ? level : 0;
    if (fld->store == OBJ_STRING)
        return W3_ObjSetText(f, &maptool_obj[k], FS_SLKKey(arg), fld, level, eq + 1, wts ? wts->data : NULL);
    if (!W3_ObjParse(fld->store, eq + 1, &v)) return printf("objects: %s is no number for %s\n", eq + 1, fid), false;
    return W3_ObjSet(f, &maptool_obj[k], FS_SLKKey(arg), fld, level, &v);
}

/* -place ID,X,Y,PLAYER: a unit placed as the Unit palette places it, a custom one on its base's site. */
static bool MapTool_ObjPlace(w3MapDoc_t *doc, cstring_t arg, w3UnitTables_t *t) {
    char id[5] = "";
    float pos[2];
    uint32_t player, seed = 0;
    w3MapFile_t const *w3e = W3Map_Find(doc, "war3map.w3e"), *file = W3Map_Find(doc, "war3mapUnits.doo");
    w3MapFile_t const *w3u = W3Map_Find(doc, "war3map.w3u");
    unitsFile_t *units = file ? file->data : NULL;
    if (sscanf(arg, "%4[^,],%f,%f,%u", id, &pos[0], &pos[1], &player) != 4 || !units || !w3e || !w3e->data)
        return printf("objects: -place %s is not ID,X,Y,PLAYER on a map whose units the codecs read\n", arg), false;
    objRecord_t const *r = w3u && w3u->data ? W3_ObjRecord(w3u->data, FS_SLKKey(id)) : NULL;
    w3UnitSite_t site = { .w3e = w3e->data, .subver = units->subver, .player = player };
    w3MapFile_t const *w3i = W3Map_Find(doc, "war3map.w3i");
    if (!W3_UnitSiteOf(t, r && r->id ? r->base : FS_SLKKey(id), &site))
        return printf("objects: no table lists %s\n", id), false;
    site.id = FS_SLKKey(id), site.hostile = player == W3_NeutralSlot(w3i ? w3i->data : NULL);
    dooUnit_t u = W3_NewUnit(&site, pos, &seed);
    /* the next editor id before the list grows: realloc frees the old units, which this loop read after it */
    FOR_EACH_ARRAY(dooUnit_t, o, units->units) u.editorId = MAX(u.editorId, o->editorId + 1);
    dooUnit_t *grown = realloc(units->units, (ARRAY_COUNT(units->units) + 1) * sizeof(*grown));
    if (!grown) return printf("objects: out of memory for -place %s\n", arg), false;
    units->units = grown, grown[ARRAY_COUNT(units->units)++] = u;
    return true;
}

/* -objects: every object file of the map against the -data archives' metadata (w3_objects.c), after any -new, -obj
 * and -place, which -save writes. Exit status 0 only when every modification has its field, storage and level. */
static int MapTool_Objects(mapToolObjects_t const *p) {
    uint32_t size, bad = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3PathTables_t path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    w3UnitTables_t tables = { .path = &path };
    uint8_t *data = MapTool_ReadMap(p->mpq, p->map, &size);
    bool ok = data && W3Map_Open(&doc, data, size, err, sizeof(err)) && W3_LoadObjEnums(&maptool_enums);
    FOR_LOOP(k, W3O_KINDS) maptool_obj[k] = (w3ObjData_t){ .read = MapTool_DataRead, .release = MapTool_DataRelease };
    FOR_LOOP(k, ok ? W3O_KINDS : 0) ok &= W3_LoadObjData(&maptool_obj[k], (w3ObjKind_t)k, &maptool_enums);
    if (ok) W3Map_Decode(&doc);
    FOR_LOOP(i, ok ? p->num_edits : 0) {
        bool const placing = p->edits[i].op == 'p';
        if (placing && !ARRAY_COUNT(tables.units)) W3_LoadUnitTables(&tables);
        cstring_t const arg = p->edits[i].arg;
        ok &= p->edits[i].op == 'n' ? MapTool_ObjNew(&doc, arg) : p->edits[i].op == 'o' ? MapTool_ObjSet(&doc, arg)
            : MapTool_ObjPlace(&doc, arg, &tables);
    }
    if (!ok) printf("objects %s: %s\n", p->map, !data ? "cannot read the map" : err[0] ? err :
                    "the edits, UI\\UnitEditorData.txt or a metadata table failed");
    FOR_LOOP(k, ok ? W3O_KINDS : 0) {
        w3MapFile_t const *file = W3Map_Find(&doc, w3_obj_kinds[k].file);
        objFile_t const *f = file ? file->data : NULL;
        mapToolObjCount_t c = { 0 };
        if (file && !f) printf("objects %s: %s kept raw: %s\n", p->map, file->name, file->note), bad++;
        if (!f) continue;
        FOR_EACH_ARRAY(objRecord_t, r, f->original) MapTool_ObjRecord((w3ObjKind_t)k, f, r, &c, p->verbose);
        FOR_EACH_ARRAY(objRecord_t, r, f->custom) MapTool_ObjRecord((w3ObjKind_t)k, f, r, &c, p->verbose);
        printf("objects %s: %s version %u: %u standard changed, %u custom (%u by World Editor's ids, %u of a base no "
               "table lists), %u modifications: %u of no field, %u stored otherwise, %u at another level\n", p->map,
               file->name, f->version, c.changed, c.custom, c.scheme, c.unbased, c.mods, c.unplaced, c.mistyped,
               c.levels);
        bad += c.unplaced + c.mistyped + c.levels;
    }
    if (ok && p->save && !W3Map_Save(&doc, p->save, err, sizeof(err)))
        printf("objects: save failed: %s\n", err), ok = false;
    FOR_LOOP(k, W3O_KINDS) W3_FreeObjData(&maptool_obj[k]);
    W3_FreeObjEnums(&maptool_enums), W3_FreeUnitTables(&tables), W3_FreePathTables(&path);
    if (data) W3Map_Free(&doc);
    free(data);
    return !ok || bad;
}
