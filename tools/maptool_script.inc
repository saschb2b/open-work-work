/*
 * maptool_script.inc - maptool -script (included by maptool.c): regenerate the parts of war3map.j World Editor 1.29.2
 * writes from war3map.w3i (games/warcraft-3/common/w3_jassgen.c) and compare each with the map's own script, then
 * rewrite the whole script and check that it comes back byte for byte. docs/editor.md#the-map-script.
 */

/* AbilityData.slk's ids: a tech list id among them is an ability. */
static slkField_t const maptool_ability_schema[] = {
    { "", 0, STB_SLK_FOURCC },
    { NULL, 0, 0 },
};

static uint32_t *maptool_abilities;
static uint32_t maptool_num_abilities;

static bool MapTool_IsAbility(uint32_t id) {
    FOR_LOOP(i, maptool_num_abilities) if (maptool_abilities[i] == id) return true;
    return false;
}

/* The first line where a and b part ways, printed from both. */
static void MapTool_FirstDiff(char const *a, uint32_t na, char const *b, uint32_t nb) {
    uint32_t i = 0, s = 0;
    for (; i < na && i < nb && a[i] == b[i]; i++) if (a[i] == '\n') s = i + 1;
    int const la = (int)(memchr(a + s, '\n', na - s) ? (char *)memchr(a + s, '\n', na - s) - (a + s) : na - s);
    int const lb = (int)(memchr(b + s, '\n', nb - s) ? (char *)memchr(b + s, '\n', nb - s) - (b + s) : nb - s);
    printf("    made: %.*s\n    map:  %.*s\n", MIN(la, 200), a + s, MIN(lb, 200), b + s);
}

/* -script: each part, generated against the map's (same, DIFFER, absent from both, foreign), then the rewrite of the
 * whole script against the script. Exit status 0 only when the rewrite leaves the script as it is. */
static int MapTool_Script(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, same = 0;
    char err[160] = "", *wedata = NULL, *abil = NULL;
    w3MapDoc_t doc;
    stbIniCache_t ini = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("script %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t *fi = W3Map_Find(&doc, "war3map.w3i"), *fe = W3Map_Find(&doc, "war3map.w3e");
    w3MapFile_t *fj = W3Map_Find(&doc, "war3map.j");
    if (!fj) fj = W3Map_Find(&doc, "scripts\\war3map.j");
    bool ok = fi && fi->data && fe && fe->data && fj && MapTool_DataRead("UI\\WorldEditData.txt", (void **)&wedata) > 0
              && Stb_IniCacheLoadBuffer(&ini, wedata);
    if (!maptool_abilities && MapTool_DataRead("Units\\AbilityData.slk", (void **)&abil) > 0)
        maptool_num_abilities = Stb_SlkLoadBuffer(abil, maptool_ability_schema, (void **)&maptool_abilities, 4);
    if (!ok) printf("script %s: no war3map.w3i, war3map.w3e or war3map.j, or no UI\\WorldEditData.txt\n", map);
    w3JassIn_t in = { .w3i = ok ? fi->data : NULL, .w3e = ok ? fe->data : NULL, .ability = MapTool_IsAbility };
    if (ok) W3_JassEnv(&ini, in.w3i, &in.env);
    char const *script = ok ? (char const *)fj->bytes : NULL;
    uint32_t const len = ok ? ARRAY_COUNT(fj->bytes) : 0;
    cstring_t const eol = ok && memchr(script, '\r', MIN(len, 4096u)) ? "\r\n" : "\n";
    FOR_LOOP(part, ok ? JG_COUNT : 0) {
        uint32_t start = 0, end = 0;
        w3Text_t t = { 0 };
        bool const found = W3_JassFind(script, len, part, &start, &end);
        W3_JassPart(&in, part, eol, &t);
        bool const eq = found ? t.len == end - start && !memcmp(t.text, script + start, t.len) : !t.len;
        same += eq;
        printf("script %s: %-21s %s\n", map, w3_jass_parts[part], eq ? (found ? "same" : "absent") : "DIFFER");
        if (!eq && verbose) MapTool_FirstDiff(t.text ? t.text : "", t.len, found ? script + start : "", end - start);
        W3_TextFree(&t);
    }
    w3Text_t out = { 0 };
    w3JassResult_t const r = ok ? W3_JassRewrite(&in, script, len, &out) : (w3JassResult_t){ 0 };
    bool const kept = ok && out.len == len && !memcmp(out.text, script, len);
    if (ok)
        printf("script %s: %u of %u parts the same; rewrite %s (changed 0x%X, foreign 0x%X)\n", map, same, JG_COUNT,
               kept ? "byte-identical" : "DIFFERS", r.changed, r.foreign);
    W3_TextFree(&out), Stb_IniCacheFree(&ini), free(wedata), free(abil), W3Map_Free(&doc), free(data);
    return !kept;
}
