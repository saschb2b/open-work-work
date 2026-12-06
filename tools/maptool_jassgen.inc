/*
 * maptool_jassgen.inc - maptool -jassgen and -scenario (included by maptool.c). -jassgen regenerates the parts of
 * war3map.j World Editor 1.29.2 writes from war3map.w3i (games/warcraft-3/common/w3_jassgen.c) and compares each with
 * the map's own script, then rewrites the whole script and checks that it comes back byte for byte
 * (docs/editor/scenario.md#the-map-script); -scenario prints and edits players and forces (docs/editor/scenario.md).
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

/* -jassgen: each part, generated against the map's (same, DIFFER, absent from both, foreign), then the rewrite of the
 * whole script against the script. Exit status 0 only when the rewrite leaves the script as it is. */
static int MapTool_JassGen(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size, same = 0;
    char err[160] = "", *wedata = NULL, *abil = NULL;
    w3MapDoc_t doc;
    stbIniCache_t ini = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("jassgen %s: %s\n", map, data ? err : "cannot read the map");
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
    if (!ok) printf("jassgen %s: no war3map.w3i, war3map.w3e or war3map.j, or no UI\\WorldEditData.txt\n", map);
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
    W3_TextFree(&out), Stb_IniCacheFree(&ini), free(wedata), free(abil), W3Map_Free(&doc), free(data);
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
static bool MapTool_ScenarioScript(w3MapDoc_t *doc, w3iFile_t const *w, w3eFile_t const *e) {
    char *wedata = NULL, *abil = NULL;
    stbIniCache_t ini = { 0 };
    w3MapFile_t *fj = W3Map_Find(doc, "war3map.j");
    blobFile_t *j = fj ? fj->data : NULL;
    w3Text_t out = { 0 };
    if (!j || !e || MapTool_DataRead("UI\\WorldEditData.txt", (void **)&wedata) <= 0)
        return printf("scenario: no war3map.j, war3map.w3e or UI\\WorldEditData.txt to rewrite the script with\n"), false;
    Stb_IniCacheLoadBuffer(&ini, wedata);
    if (!maptool_abilities && MapTool_DataRead("Units\\AbilityData.slk", (void **)&abil) > 0)
        maptool_num_abilities = Stb_SlkLoadBuffer(abil, maptool_ability_schema, (void **)&maptool_abilities, 4);
    w3JassIn_t in = { .w3i = w, .w3e = e, .ability = MapTool_IsAbility };
    W3_JassEnv(&ini, w, &in.env);
    w3JassResult_t const r = W3_JassRewrite(&in, (char const *)j->bytes, ARRAY_COUNT(j->bytes), &out);
    free(j->bytes), j->bytes = (uint8_t *)out.text, ARRAY_COUNT(j->bytes) = out.len;
    Stb_IniCacheFree(&ini), free(wedata), free(abil);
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
    w3MapFile_t *fu = W3Map_Find(&doc, "war3mapUnits.doo"), *fe = W3Map_Find(&doc, "war3map.w3e");
    static unitsFile_t none;
    w3iFile_t *w = fi ? fi->data : NULL;
    unitsFile_t *units = fu && fu->data ? fu->data : &none;
    bool ok = w != NULL;
    if (!ok) printf("scenario %s: no war3map.w3i the codecs read\n", s->map);
    if (ok && (s->num_players || s->num_forces || s->num_teams || s->num_techs))
        ok = MapTool_ScenarioEdit(s, w, fs ? fs->data : NULL, units) && MapTool_ScenarioScript(&doc, w, fe ? fe->data : NULL);
    if (ok) MapTool_ScenarioPrint(s->map, w, fs ? fs->data : NULL, units);
    if (ok && s->save && !W3Map_Save(&doc, s->save, err, sizeof(err))) printf("scenario: save failed: %s\n", err), ok = 0;
    W3Map_Free(&doc), free(data);
    return !ok;
}
