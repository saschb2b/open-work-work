/*
 * maptool_jassgen.inc - maptool -jassgen and -scenario (included by maptool.c). -jassgen regenerates the parts of
 * war3map.j World Editor 1.29.2 writes from the map's files (games/warcraft-3/common/w3_jassgen*.c) and compares each
 * with the map's own script, rewrites the script and checks that it comes back byte for byte, then makes the whole
 * script from the map's files and triggers and compares that (docs/editor/map-script.md); -scenario prints and edits
 * players and forces (docs/editor/scenario.md).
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

/* What the generator asks of the data (w3_jassdata.c): the unit tables and the sound and order tables of the -data
 * archives, read once, and the map's own objects and files, which change with each map. */
static w3PathTables_t maptool_jass_path = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
static w3UnitTables_t maptool_jass_units = { .path = &maptool_jass_path };
static w3MapDoc_t *maptool_jass_doc;

/* A sound's file as the game finds it: the map's own (an imported file) before the -data archives'. */
static int MapTool_JassRead(cstring_t name, void **buf) {
    w3MapFile_t const *own = maptool_jass_doc ? W3Map_Find(maptool_jass_doc, name) : NULL;
    if (!own) return MapTool_DataRead(name, buf);
    if (!(*buf = malloc(MAX(ARRAY_COUNT(own->bytes), 1u)))) return -1;
    return memcpy(*buf, own->bytes, ARRAY_COUNT(own->bytes)), (int)ARRAY_COUNT(own->bytes);
}

static w3JassData_t maptool_jass_data = { .read = MapTool_JassRead, .release = MapTool_DataRelease };

static void *MapTool_JassFile(w3MapDoc_t *doc, cstring_t name) {
    w3MapFile_t *f = W3Map_Find(doc, name);
    return f ? f->data : NULL;
}

/* The generator's inputs for a decoded map: its files and the data's tables. False, said, when the map lacks
 * war3map.w3i or war3map.w3e or the -data archives lack a table. ini is the caller's to free. */
static bool MapTool_JassIn(w3MapDoc_t *doc, w3JassIn_t *in, stbIniCache_t *ini, char **wedata) {
    char *abil = NULL;
    static bool tables;
    *in = (w3JassIn_t){ .w3i = MapTool_JassFile(doc, "war3map.w3i"), .w3e = MapTool_JassFile(doc, "war3map.w3e"),
                        .w3r = MapTool_JassFile(doc, "war3map.w3r"), .w3c = MapTool_JassFile(doc, "war3map.w3c"),
                        .w3s = MapTool_JassFile(doc, "war3map.w3s"), .units = MapTool_JassFile(doc, "war3mapUnits.doo"),
                        .doo = MapTool_JassFile(doc, "war3map.doo"), .wts = MapTool_JassFile(doc, "war3map.wts"),
                        .ability = MapTool_IsAbility, .data = &maptool_jass_data };
    if (!maptool_abilities && MapTool_DataRead("Units\\AbilityData.slk", (void **)&abil) > 0)
        maptool_num_abilities = Stb_SlkLoadBuffer(abil, maptool_ability_schema, (void **)&maptool_abilities, 4);
    free(abil);
    if (!tables && !(tables = W3_LoadUnitTables(&maptool_jass_units)))
        return printf("jassgen: a unit table is missing from the -data archives\n"), false;
    maptool_jass_doc = doc;
    maptool_jass_data.units = &maptool_jass_units, maptool_jass_data.w3u = MapTool_JassFile(doc, "war3map.w3u");
    maptool_jass_data.w3t = MapTool_JassFile(doc, "war3map.w3t"), maptool_jass_data.w3a = MapTool_JassFile(doc, "war3map.w3a");
    if (!in->w3i || !in->w3e || MapTool_DataRead("UI\\WorldEditData.txt", (void **)wedata) <= 0 || !Stb_IniCacheLoadBuffer(ini, *wedata))
        return printf("jassgen: no war3map.w3i or war3map.w3e, or no UI\\WorldEditData.txt in the -data archives\n"), false;
    return W3_JassEnv(ini, in->w3i, &in->env), true;
}

static void MapTool_FirstDiff(char const *a, uint32_t na, char const *b, uint32_t nb);
static stbIniCache_t const *MapTool_TriggerData(void); /* maptool_mapscript.inc */

/* Whether the script holds text as it stands. */
static bool MapTool_Holds(char const *script, uint32_t len, w3Text_t const *t) {
    for (uint32_t i = 0; t->len && i + t->len <= len; i++) {
        char const *at = memchr(script + i, t->text[0], len - t->len - i + 1);
        if (!at) return false;
        if (!memcmp(at, t->text, t->len)) return true;
        i = (uint32_t)(at - script);
    }
    return false;
}

/* Whether the script holds a generated piece as it stands; with -v, a piece it does not hold is named and, where
 * the script has the piece's line number anchor (0 a function's head, 1 a trigger's "// Trigger:" line), the first
 * line the two part at is printed. */
static bool MapTool_Piece(cstring_t name, w3Text_t const *t, uint32_t anchor, w3Text_t const *script, bool verbose) {
    char const *line = t->text;
    if (!t->len || MapTool_Holds(script->text, script->len, t)) return t->len != 0;
    if (!verbose) return false;
    FOR_LOOP(i, anchor) line = strchr(line, '\n') ? strchr(line, '\n') + 1 : line;
    w3Text_t const key = { (char *)line, (uint32_t)strcspn(line, "\n") + 1, 0 };
    uint32_t at = 0;
    while (at + key.len <= script->len && memcmp(script->text + at, key.text, key.len)) at++;
    printf("  %s is not in the script as generated\n", name);
    if (at + key.len <= script->len) MapTool_FirstDiff(line, t->len - (uint32_t)(line - t->text), script->text + at, script->len - at);
    return false;
}

/* What the triggers write into a script (w3_jassgen_trig.c), a piece each, against the map's own script: the piece
 * stands in it as generated (ok), does not (DIFFER), or the triggers have none (none); then how many of the
 * custom-text triggers' sections stand in it, and of the GUI triggers' those the writer has a form for (the others
 * named with -v). */
static void MapTool_JassTriggers(w3JassWhole_t const *w, cstring_t map, w3Text_t const *script, cstring_t eol, bool verbose) {
    static cstring_t const names[JT_REFS] = { "variables", "InitGlobals", "custom script", "InitCustomTriggers", "RunInitializationTriggers" };
    uint32_t custom = 0, held = 0, gui = 0, same = 0, n = 0;
    char sum[256] = "", why[256];
    FOR_EACH_ARRAY(wtgTrigger_t, g, w->triggers->triggers) {
        w3Text_t t = { 0 };
        w3Triggers_t one = *w->triggers;
        one.triggers = g, ARRAY_COUNT(one.triggers) = 1;
        bool const fits = W3_JassTriggersFit(&one, w->trigdata, why, sizeof(why));
        if (fits) W3_JassTrigger(w, g, eol, &t);
        else if (verbose) printf("  %s\n", why);
        if (g->custom) custom += t.len != 0, held += MapTool_Piece(g->name, &t, 1, script, verbose);
        else gui += t.len != 0 || !fits, same += MapTool_Piece(g->name, &t, 1, script, verbose);
        W3_TextFree(&t);
    }
    FOR_LOOP(part, JT_REFS) {
        w3Text_t t = { 0 };
        W3_JassTrigPart(w, part, eol, &t);
        bool const ok = MapTool_Piece(names[part], &t, part == JT_CODE ? 2 : part >= JT_INIT, script, verbose);
        n += (uint32_t)snprintf(sum + n, sizeof(sum) - n, " %s %s,", names[part], !t.len ? "none" : ok ? "ok" : "DIFFER");
        W3_TextFree(&t);
    }
    printf("jassgen %s: triggers:%s custom text %u of %u, GUI %u of %u\n", map, sum, held, custom, same, gui);
}

/* The whole script made from the map's files (W3_JassWhole) against the map's own, with the date its header holds:
 * for a map whose war3map.wtg the editor reads. A map with more in its triggers says what. */
static void MapTool_JassWhole(w3MapDoc_t *doc, w3JassIn_t const *in, cstring_t map, bool verbose) {
    static cstring_t const marks[3] = { "//   Date: ", "//   Map Author: ", "// " };
    stbIniCache_t const *trig = MapTool_TriggerData();
    w3MapFile_t const *fj = W3Map_Find(doc, "war3map.j") ? W3Map_Find(doc, "war3map.j") : W3Map_Find(doc, "scripts\\war3map.j");
    char const *script = (char const *)fj->bytes;
    uint32_t const len = ARRAY_COUNT(fj->bytes);
    cstring_t const eol = memchr(script, '\r', MIN(len, 4096u)) ? "\r\n" : "\n";
    char err[160] = "", head[3][256] = { "", "", "" };
    w3Triggers_t t;
    w3Text_t out = { 0 };
    if (!trig)
        return (void)printf("jassgen %s: no UI\\TriggerData.txt in the -data archives\n", map);
    if (!W3Map_ReadTriggers(doc, trig, &t, err, sizeof(err)))
        return (void)printf("jassgen %s: whole script not made: %s\n", map, err);
    MapTool_JassTriggers(&(w3JassWhole_t){ "", "", "", &t, trig }, map, &(w3Text_t){ (char *)script, len, 0 }, eol, verbose);
    if (!W3_JassTriggersFit(&t, trig, err, sizeof(err)))
        return W3_FreeTriggers(&t), (void)printf("jassgen %s: whole script not made: %s\n", map, err);
    /* the header's date, author and name are the script's own: the date is the save's, and a localised install's
     * war3map.wts names the map in its language where the script keeps the English name (its third line) */
    FOR_LOOP(k, 3) for (uint32_t i = 0, line = 0; i + strlen(marks[k]) < len && !head[k][0]; i++) {
        char const *at = script + i + strlen(marks[k]);
        if ((k < 2 || line == 2) && (!i || script[i - 1] == '\n') && !memcmp(script + i, marks[k], strlen(marks[k])))
            snprintf(head[k], sizeof(head[k]), "%.*s", (int)strcspn(at, "\r\n"), at);
        if (script[i] == '\n') line++;
    }
    W3_JassWhole(in, &(w3JassWhole_t){ head[2], head[1], head[0], &t, trig }, eol, &out);
    bool const same = out.len == len && !memcmp(out.text, script, len);
    printf("jassgen %s: whole script %s\n", map, same ? "byte-identical" : "DIFFERS");
    if (!same && verbose) MapTool_FirstDiff(out.text ? out.text : "", out.len, script, len);
    W3_TextFree(&out), W3_FreeTriggers(&t);
}

/* The first line where a and b part ways, printed from both. */
static void MapTool_FirstDiff(char const *a, uint32_t na, char const *b, uint32_t nb) {
    uint32_t i = 0, s = 0;
    for (; i < na && i < nb && a[i] == b[i]; i++) if (a[i] == '\n') s = i + 1;
    int const la = (int)(memchr(a + s, '\n', na - s) ? (char *)memchr(a + s, '\n', na - s) - (a + s) : na - s);
    int const lb = (int)(memchr(b + s, '\n', nb - s) ? (char *)memchr(b + s, '\n', nb - s) - (b + s) : nb - s);
    printf("    made: %.*s\n    map:  %.*s\n", MIN(la, 200), a + s, MIN(lb, 200), b + s);
}

/* -jassgen: each part, generated against the map's (same, DIFFER, absent from both, foreign), then the rewrite of the
 * whole script against the script. Exit status 0 only when the rewrite leaves the script as it is. */
static int MapTool_JassGen(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, same = 0;
    char err[160] = "", *wedata = NULL;
    w3MapDoc_t doc;
    stbIniCache_t ini = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("jassgen %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t *fj = W3Map_Find(&doc, "war3map.j");
    w3JassIn_t in;
    if (!fj) fj = W3Map_Find(&doc, "scripts\\war3map.j");
    bool const ok = MapTool_JassIn(&doc, &in, &ini, &wedata) && fj;
    if (!ok) printf("jassgen %s: nothing to measure\n", map);
    if (ok) W3_JassRefs((char const *)fj->bytes, ARRAY_COUNT(fj->bytes), &in.refs);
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
        printf("jassgen %s: %-21s %s\n", map, w3_jass_parts[part], eq ? (found ? "same" : "absent") : "DIFFER");
        if (!eq && verbose) MapTool_FirstDiff(t.text ? t.text : "", t.len, found ? script + start : "", end - start);
        W3_TextFree(&t);
    }
    w3Text_t out = { 0 };
    w3JassResult_t const r = ok ? W3_JassRewrite(&in, script, len, &out) : (w3JassResult_t){ 0 };
    bool const kept = ok && out.len == len && !memcmp(out.text, script, len);
    if (ok)
        printf("jassgen %s: %u of %u parts the same; rewrite %s (changed 0x%X, foreign 0x%X)\n", map, same, JG_COUNT,
               kept ? "byte-identical" : "DIFFERS", r.changed, r.foreign);
    if (ok) MapTool_JassWhole(&doc, &in, map, verbose);
    maptool_jass_doc = NULL;
    W3_TextFree(&out), Stb_IniCacheFree(&ini), free(wedata), W3Map_Free(&doc), free(data);
    return !kept;
}

/* -scenario: the edits to make before printing, as the Scenario dialog makes them, and where to save. */
typedef struct {
    cstring_t mpq, map, save;
    uint32_t players[MAPTOOL_MAX_SETS][3]; /* -player N,TYPE,RACE: number, controller, race */
    uint32_t forces[MAPTOOL_MAX_SETS][2];  /* -force I,FLAGS: a force's index and flags */
    uint32_t teams[MAPTOOL_MAX_SETS][2];   /* -team N,I: a player's force */
    uint32_t techs[MAPTOOL_MAX_SETS];      /* -unavailable ID: a unit no player may have */
    uint32_t num_players, num_forces, num_teams, num_techs;
} mapToolScen_t;

/* -player N,TYPE,RACE, -force I,FLAGS, -team N,I and -unavailable ID at argv[*i], which takes its value: 1 when it
 * was one of them, 0 when not (or past MAPTOOL_MAX_SETS of its kind, or with no value), -1 when the value is
 * malformed. */
static int MapTool_ScenarioArg(mapToolScen_t *sc, int argc, char **argv, int *i) {
    cstring_t const opt = argv[*i], val = *i + 1 < argc ? argv[*i + 1] : NULL;
    uint32_t *v;
    bool ok;
    if (!val) return 0;
    if (!strcmp(opt, "-player") && sc->num_players < MAPTOOL_MAX_SETS)
        v = sc->players[sc->num_players++], ok = sscanf(val, "%u,%u,%u", &v[0], &v[1], &v[2]) == 3;
    else if (!strcmp(opt, "-force") && sc->num_forces < MAPTOOL_MAX_SETS)
        v = sc->forces[sc->num_forces++], ok = sscanf(val, "%u,%i", &v[0], (int *)&v[1]) == 2;
    else if (!strcmp(opt, "-team") && sc->num_teams < MAPTOOL_MAX_SETS)
        v = sc->teams[sc->num_teams++], ok = sscanf(val, "%u,%u", &v[0], &v[1]) == 2;
    else if (!strcmp(opt, "-unavailable") && sc->num_techs < MAPTOOL_MAX_SETS)
        ok = strlen(val) == 4 && (memcpy(&sc->techs[sc->num_techs++], val, 4), true);
    else
        return 0;
    return ++*i, ok ? 1 : -1;
}

/* What war3map.w3i holds of the Scenario dialog's pages, one line each: every player (number, type, race, flags, ally
 * masks, name as war3map.wts gives it) and how many start locations stand for it, every force (flags, players, name),
 * the map's scenario flags and how many upgrade and tech entries it lists. */
static void MapTool_ScenarioPrint(cstring_t map, w3iFile_t const *w, wtsFile_t const *wts, unitsFile_t const *units) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) {
        uint32_t starts = 0;
        FOR_EACH_ARRAY(dooUnit_t, u, units->units) starts += u->id == W3_START_LOCATION && u->player == p->number;
        printf("scenario %s: player %u type %u race %u flags 0x%X low 0x%X high 0x%X starts %u name \"%s\"\n", map,
               p->number, p->type, p->race, p->flags, p->allyLow, p->allyHigh, starts, W3_TextOf(wts, p->name));
    }
    FOR_EACH_ARRAY(dooUnit_t, u, units->units) {
        bool listed = false;
        FOR_EACH_ARRAY(w3iPlayer_t, p, w->playerList) listed |= p->number == u->player;
        if (u->id == W3_START_LOCATION && !listed)
            printf("scenario %s: start location of player %u, no such player\n", map, u->player);
    }
    FOR_EACH_ARRAY(w3iForce_t, f, w->forces)
        printf("scenario %s: force flags 0x%X players 0x%X name \"%s\"\n", map, f->flags, f->players,
               W3_TextOf(wts, f->name));
    printf("scenario %s: w3i %u editor %u flags 0x%X players %u forces %u upgrades %u techs %u\n", map, w->format,
           w->editor, w->flags, ARRAY_COUNT(w->playerList), ARRAY_COUNT(w->forces), ARRAY_COUNT(w->upgrades),
           ARRAY_COUNT(w->techs));
}

/* The -scenario edits on the map's files: players added (named with WESTRING_PLAYER of the -data archives' strings,
 * a start location placed only where the map has one: maptool reads no unit tables), forces' flags (forces added up
 * to the index, custom forces on), players' forces, units no player may have (custom tech tree on). False, logged,
 * when one does not apply. */
static bool MapTool_ScenarioEdit(mapToolScen_t const *s, w3iFile_t *w, wtsFile_t *wts, unitsFile_t *units) {
    bool ok = true;
    char *strings = NULL;
    stbIniCache_t ini = { 0 };
    if (MapTool_DataRead("UI\\WorldEditStrings.txt", (void **)&strings) > 0) Stb_IniCacheLoadBuffer(&ini, strings);
    cstring_t const player = Stb_IniCacheFind(&ini, "WorldEditStrings", "WESTRING_PLAYER");
    cstring_t const force = Stb_IniCacheFind(&ini, "WorldEditStrings", "WESTRING_ICON_FORCE");
    if ((s->num_players && !player) || (s->num_forces && !force))
        printf("scenario: the -data archives' UI\\WorldEditStrings.txt lacks WESTRING_PLAYER or WESTRING_ICON_FORCE\n");
    FOR_LOOP(i, s->num_players) {
        w3NewPlayer_t const p = { s->players[i][0], s->players[i][1], s->players[i][2], player, NULL };
        ok &= W3_AddPlayer(w, wts, units, &p);
    }
    FOR_LOOP(i, s->num_forces) {
        while (ok && ARRAY_COUNT(w->forces) <= s->forces[i][0]) ok &= W3_AddForce(w, wts, force);
        if (ok) w->forces[s->forces[i][0]].flags = s->forces[i][1], w->flags |= use_custom_forces;
    }
    FOR_LOOP(i, s->num_teams) {
        if (s->teams[i][1] < ARRAY_COUNT(w->forces)) W3_SetForce(w, s->teams[i][0], s->teams[i][1]);
        else printf("scenario: -team %u,%u names no force\n", s->teams[i][0], s->teams[i][1]), ok = false;
    }
    FOR_LOOP(i, s->num_techs) {
        w3iTech_t *techs = realloc(w->techs, (ARRAY_COUNT(w->techs) + 1) * sizeof(*techs));
        if (!(ok &= techs != NULL)) break;
        w->techs = techs, techs[ARRAY_COUNT(w->techs)++] = (w3iTech_t){ ~0u, s->techs[i] };
        w->flags |= use_custom_techtree, w->hasTech = true;
    }
    Stb_IniCacheFree(&ini), free(strings);
    return ok;
}

/* war3map.j's parts World Editor writes from war3map.w3i, rewritten after the edits (w3_jassgen.c), as the Scenario
 * dialog's OK does; false, logged, when the -data archives lack UI\WorldEditData.txt or the script is not World
 * Editor's. */
static bool MapTool_ScenarioScript(w3MapDoc_t *doc) {
    char *wedata = NULL;
    stbIniCache_t ini = { 0 };
    w3MapFile_t *fj = W3Map_Find(doc, "war3map.j");
    blobFile_t *j = fj ? fj->data : NULL;
    w3Text_t out = { 0 };
    w3JassIn_t in;
    if (!j || !MapTool_JassIn(doc, &in, &ini, &wedata))
        return printf("scenario: no war3map.j, war3map.w3e or UI\\WorldEditData.txt to rewrite the script with\n"), false;
    w3JassResult_t const r = W3_JassRewrite(&in, (char const *)j->bytes, ARRAY_COUNT(j->bytes), &out);
    free(j->bytes), j->bytes = (uint8_t *)out.text, ARRAY_COUNT(j->bytes) = out.len;
    maptool_jass_doc = NULL, Stb_IniCacheFree(&ini), free(wedata);
    if (r.foreign) printf("scenario: war3map.j is not World Editor's (parts 0x%X); it was left as it was\n", r.foreign);
    return !r.foreign;
}

/* -scenario: the map's players, forces and scenario flags, after any -player, -force, -team and -unavailable edit,
 * which -save writes with war3map.j rewritten. Exit status 0 unless the map is unread or an edit failed. */
static int MapTool_Scenario(mapToolScen_t const *s) {
    uint32_t size;
    char err[160] = "";
    w3MapDoc_t doc;
    uint8_t *data = MapTool_ReadMap(s->mpq, s->map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("scenario %s: %s\n", s->map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t *fi = W3Map_Find(&doc, "war3map.w3i"), *fs = W3Map_Find(&doc, "war3map.wts");
    w3MapFile_t *fu = W3Map_Find(&doc, "war3mapUnits.doo");
    static unitsFile_t none;
    w3iFile_t *w = fi ? fi->data : NULL;
    unitsFile_t *units = fu && fu->data ? fu->data : &none;
    bool ok = w != NULL;
    if (!ok) printf("scenario %s: no war3map.w3i the codecs read\n", s->map);
    if (ok && (s->num_players || s->num_forces || s->num_teams || s->num_techs))
        ok = MapTool_ScenarioEdit(s, w, fs ? fs->data : NULL, units) && MapTool_ScenarioScript(&doc);
    if (ok) MapTool_ScenarioPrint(s->map, w, fs ? fs->data : NULL, units);
    if (ok && s->save && !W3Map_Save(&doc, s->save, err, sizeof(err))) printf("scenario: save failed: %s\n", err), ok = 0;
    W3Map_Free(&doc), free(data);
    return !ok;
}
