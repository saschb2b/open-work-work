/*
 * maptool_roundtrip.inc - maptool -roundtrip (included by maptool.c, docs/editor/codecs.md): every file of a map
 * read through the map-file codecs, written back and compared, the map repacked and compared file by file. With
 * -data archives that hold UI\TriggerData.txt, war3map.wtg and war3map.wct are read as triggers too
 * (w3_triggers.c, docs/editor/triggers.md) and must come back byte for byte.
 */

/* -roundtrip -v tags a decoded file with the layout bits (W3L_*) its codec chose. */
static cstring_t const maptool_layouts[8] = {
    "", "  [ext]", "  [skin]", "  [ext] [skin]",
    "  [local]", "  [ext] [local]", "  [skin] [local]", "  [ext] [skin] [local]",
};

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
        /* An empty file's bytes may be NULL, and memcmp(NULL, ..., 0) is undefined (UBSan, #1463). */
        bool const same = copy && ARRAY_COUNT(copy->bytes) == ARRAY_COUNT(file->bytes) &&
                          (!ARRAY_COUNT(file->bytes) || !memcmp(copy->bytes, file->bytes, ARRAY_COUNT(file->bytes)));
        if (!same || verbose)
            printf("  saved %-6s %-40s %s\n", same ? "same" : "DIFFER", file->name, copy ? "" : "(missing)");
        bad += !same;
    }
    uint32_t const head = ARRAY_COUNT(doc->prefix);
    if (ARRAY_COUNT(saved.prefix) != head || (head && memcmp(saved.prefix, doc->prefix, head))) /* no header: NULL */
        printf("  saved copy's %u-byte header differs from the map's %u bytes\n", ARRAY_COUNT(saved.prefix), head), bad++;
    W3Map_Free(&saved);
    free(data);
    return bad;
}

/* What a walk over a trigger's functions counts: the functions, nested ones and calls included, and how deep. */
typedef struct { uint32_t funcs, params, deep; } mapToolTrigCount_t;

static void MapTool_CountFunc(wtgFunc_t const *f, uint32_t depth, mapToolTrigCount_t *c);

static void MapTool_CountParam(wtgParam_t const *p, uint32_t depth, mapToolTrigCount_t *c) {
    c->params++;
    if (p->call) MapTool_CountFunc(p->call, depth + 1, c);
    if (p->index) MapTool_CountParam(p->index, depth + 1, c);
}

static void MapTool_CountFunc(wtgFunc_t const *f, uint32_t depth, mapToolTrigCount_t *c) {
    c->funcs++, c->deep = MAX(c->deep, depth);
    FOR_EACH_ARRAY(wtgParam_t, p, f->params) MapTool_CountParam(p, depth, c);
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) MapTool_CountFunc(s, depth + 1, c);
}

/* war3map.wtg and war3map.wct read as triggers and written back: 0 when both come back byte for byte or the map
 * has neither, 1 when they do not read or differ. The line says what they hold. */
static uint32_t MapTool_RoundTripTriggers(w3MapDoc_t *doc, cstring_t map) {
    stbIniCache_t const *trig = MapTool_TriggerData();
    w3MapFile_t const *fg = W3Map_Find(doc, "war3map.wtg"), *fc = W3Map_Find(doc, "war3map.wct");
    w3Bytes_t g = { 0 }, c = { 0 }, og = { 0 }, oc = { 0 };
    mapToolTrigCount_t n = { 0 };
    uint32_t custom = 0, comments = 0;
    char err[160] = "";
    w3Triggers_t t;
    if (!trig) return printf("roundtrip %s: triggers not read: no UI\\TriggerData.txt in the -data archives\n", map), 1;
    if (!fg && !fc) return printf("roundtrip %s: triggers none\n", map), 0;
    g.bytes = (uint8_t *)W3Map_Blob(fg, &ARRAY_COUNT(g.bytes)), c.bytes = (uint8_t *)W3Map_Blob(fc, &ARRAY_COUNT(c.bytes));
    if (!fg || !fc || !W3_ReadTriggers(g, c, trig, &t, err, sizeof(err)))
        return printf("roundtrip %s: triggers UNREAD: %s\n", map,fg && fc ? err : "one of war3map.wtg and war3map.wct is missing"), 1;
    bool const wrote = W3_WriteTriggers(&t, &og, &oc);
    bool const same = wrote && ARRAY_COUNT(og.bytes) == ARRAY_COUNT(g.bytes) && !memcmp(og.bytes, g.bytes, ARRAY_COUNT(g.bytes)) &&
                      ARRAY_COUNT(oc.bytes) == ARRAY_COUNT(c.bytes) && !memcmp(oc.bytes, c.bytes, ARRAY_COUNT(c.bytes));
    FOR_EACH_ARRAY(wtgTrigger_t, tr, t.triggers) {
        custom += tr->custom != 0, comments += tr->comment != 0;
        FOR_EACH_ARRAY(wtgFunc_t, f, tr->funcs) MapTool_CountFunc(f, 1, &n);
    }
    printf("roundtrip %s: triggers %s: wtg %u, wct %u, %u categories, %u variables, %u triggers (%u custom text, %u comments), ", map, same ? "ok" : "DIFFER", t.version, t.wct, ARRAY_COUNT(t.categories), ARRAY_COUNT(t.vars), ARRAY_COUNT(t.triggers), custom, comments);
    printf("%u functions, %u parameters, %u deep, %u bytes of custom script\n", n.funcs, n.params, n.deep, ARRAY_COUNT(t.code));
    free(og.bytes), free(oc.bytes), W3_FreeTriggers(&t);
    return !same;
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
    uint32_t const trig_bad = archives[0] ? MapTool_RoundTripTriggers(&doc, map) : 0;
    W3Map_Free(&doc);
    free(data);
    return unread || differ || saved_bad || lost || trig_bad;
}

