/*
 * maptool_script.inc - maptool -script (included by maptool.c): check a map's war3map.j as World Editor 1.29.2 checks
 * a script before it saves (jass_check, games/warcraft-3/jass/jcheck.c), and put another script in the map.
 * docs/editor/script.md.
 */

/* -script reads the scripts a map's war3map.j stands on, as the game loads them: the map's own copy, else the -data
 * archives'. */
static cstring_t const maptool_script_bases[] = { "Scripts\\common.j", "Scripts\\Blizzard.j" };

#define MAPTOOL_SCRIPT_ERRORS 64 // errors; the most -script lists, enough for any script World Editor would refuse

/* -script: the map's war3map.j, or the file -j names in its place, checked as World Editor checks a script before it
 * saves (jass_check, jcheck.c) against Scripts\common.j and Scripts\Blizzard.j; each error is listed with its line
 * and World Editor's name for it. -save writes the map with that script, and only when it passes, as World Editor
 * never writes a script that does not compile. Exit status 0 only when the script has no error. */
static int MapTool_Script(cstring_t mpq, cstring_t map, cstring_t script, cstring_t save, bool verbose) {
    uint32_t const bases = sizeof(maptool_script_bases) / sizeof(*maptool_script_bases);
    jassSource_t src[sizeof(maptool_script_bases) / sizeof(*maptool_script_bases) + 1] = { 0 };
    void *bufs[sizeof(maptool_script_bases) / sizeof(*maptool_script_bases)] = { 0 };
    jassCheckError_t errors[MAPTOOL_SCRIPT_ERRORS];
    uint32_t size, count = 0, num = 0;
    char err[160] = "";
    w3MapDoc_t doc = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size), *text = NULL;
    bool ok = data && W3Map_Open(&doc, data, size, err, sizeof(err));
    if (ok) W3Map_Decode(&doc);
    w3MapFile_t *file = ok ? W3Map_Find(&doc, "war3map.j") : NULL;
    if (ok && !file) file = W3Map_Find(&doc, "scripts\\war3map.j");
    /* A map without a script, as New Map makes one (w3_newmap.c), takes the -j file as its war3map.j. */
    w3MapFile_t const empty = { .name = "war3map.j", .kind = W3F_J, .data = calloc(1, sizeof(blobFile_t)) };
    bool const add = ok && !file && script;
    if (add && W3Map_Add(&doc, &empty, err, sizeof(err))) file = W3Map_Find(&doc, "war3map.j");
    if (!add) free(empty.data); /* else W3Map_Add took it, or freed it when it failed */
    blobFile_t *blob = file ? file->data : NULL;
    if (!data || !ok || !blob) {
        printf("script %s: %s\n", map, !data ? "cannot read the map" : !ok || add ? err : "no war3map.j decoded");
        W3Map_Free(&doc), free(data);
        return 1;
    }
    if (script && !(text = MapTool_ReadMap(NULL, script, &num))) {
        printf("script %s: cannot read %s\n", map, script);
        W3Map_Free(&doc), free(data);
        return 1;
    }
    if (text) free(blob->bytes), blob->bytes = text, ARRAY_COUNT(blob->bytes) = num;
    FOR_LOOP(i, bases) {
        w3MapFile_t const *own = W3Map_Find(&doc, maptool_script_bases[i]);
        int const got = own ? (int)ARRAY_COUNT(own->bytes) : MapTool_DataRead(maptool_script_bases[i], &bufs[i]);
        if (got < 0) printf("script %s: no %s in the -data archives\n", map, maptool_script_bases[i]), ok = false;
        src[i] = (jassSource_t){ own ? (cstring_t)own->bytes : bufs[i], got < 0 ? 0 : (uint32_t)got };
    }
    src[bases] = (jassSource_t){ (cstring_t)blob->bytes, ARRAY_COUNT(blob->bytes) };
    count = ok ? jass_check(src, bases + 1, errors, MAPTOOL_SCRIPT_ERRORS) : 0;
    FOR_LOOP(i, MIN(count, MAPTOOL_SCRIPT_ERRORS)) {
        cstring_t const where = errors[i].source < bases ? maptool_script_bases[errors[i].source] : file->name;
        printf("  %s:%u  %s  %s\n", where, errors[i].line, jass_checkname(errors[i].code), errors[i].name);
    }
    if (verbose) FOR_LOOP(i, bases) printf("  %s from %s\n", maptool_script_bases[i], bufs[i] ? "-data" : "the map");
    if (ok && !count && save && !W3Map_Save(&doc, save, err, sizeof(err)))
        printf("  save failed: %s\n", err), ok = false;
    cstring_t const note = count && save ? ", not saved" : "";
    printf("script %s: %u bytes, %u errors%s\n", map, ARRAY_COUNT(blob->bytes), count, note);
    FOR_LOOP(i, bases) free(bufs[i]);
    W3Map_Free(&doc), free(data);
    return !ok || count;
}
