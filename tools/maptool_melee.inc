/*
 * maptool_melee.inc - maptool -melee (included by maptool.c, docs/editor/melee.md): whether a map is a melee map as
 * World Editor 1.29.2 decides it (w3_melee.c) against war3map.w3i's melee flag, with the -data archives'
 * UI\TriggerData.txt for the default triggers.
 */

/* -melee: the reasons the map is no melee map, by World Editor's string keys, and whether war3map.w3i's melee flag
 * says the same. -v adds what the rule read. Exit status 0 only when the rule predicts the flag. */
static int MapTool_Melee(cstring_t mpq, cstring_t map, bool verbose) {
    uint32_t size;
    char err[160] = "", *text = MapTool_Text("UI\\TriggerData.txt");
    stbIniCache_t ini = { 0 };
    w3DefTriggers_t def;
    w3MapDoc_t doc = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    bool ok = data && W3Map_Open(&doc, data, size, err, sizeof(err));
    if (ok) W3Map_Decode(&doc);
    w3MapFile_t const *fi = ok ? W3Map_Find(&doc, "war3map.w3i") : NULL, *wtg = ok ? W3Map_Find(&doc, "war3map.wtg") : NULL;
    w3iFile_t const *w = fi ? fi->data : NULL;
    bool const defs = text && Stb_IniCacheLoadBuffer(&ini, text) && W3_LoadDefaultTriggers(&ini, &def);
    if (!w || !defs) {
        printf("melee %s: %s\n", map, !data ? "cannot read the map" : !ok ? err : !w ? "no war3map.w3i the codecs read"
               : "no UI\\TriggerData.txt with [DefaultTriggers] in the -data archives");
        Stb_IniCacheFree(&ini), free(text), W3Map_Free(&doc), free(data);
        return 1;
    }
    uint32_t const why = W3_NotMelee(&doc, &def);
    bool const flag = w->flags & melee_map, fits = flag == !why;
    printf("melee %s: flag %s, rule %s%s", map, flag ? "melee" : "custom", why ? "custom" : "melee", fits ? "" : " DIFFER");
    FOR_LOOP(i, W3_NM_COUNT) if (why & 1u << i) printf(" %s", w3_notmelee_keys[i] + strlen("WESTRING_NOTMELEE_"));
    printf("\n");
    if (verbose)
        printf("  w3i %u, flags 0x%X, data set %u, %u players, war3map.wtg %u bytes\n", w->format, w->flags, w->format >= 25 ? w->dataset : 0, ARRAY_COUNT(w->playerList), wtg ? ARRAY_COUNT(wtg->bytes) : 0);
    Stb_IniCacheFree(&ini), free(text), W3Map_Free(&doc), free(data);
    return !fits;
}
