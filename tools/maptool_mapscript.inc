/*
 * maptool_mapscript.inc - maptool -jassgen -save and the triggers of -newmap -save (included by maptool.c,
 * docs/editor/map-script.md): the map script written as the map editor writes it at a save (ed_mapscript.c). A map
 * without war3map.j gets the whole script from its files and its triggers, a map with one gets its World Editor parts
 * rewritten; a new map gets World Editor's default triggers from UI\TriggerData.txt.
 */

#include <time.h>

#define MAPTOOL_DATE 32 // bytes; the header comment's date, "Fri May 09 11:39:44 2003"

/* UI\TriggerData.txt of the -data archives, read once; NULL without it. */
static stbIniCache_t const *MapTool_TriggerData(void) {
    static stbIniCache_t trig;
    static char *text;
    if (text) return &trig;
    if ((text = MapTool_Text("UI\\TriggerData.txt")) && Stb_IniCacheLoadBuffer(&trig, text)) return &trig;
    return free(text), text = NULL, NULL;
}

static cstring_t MapTool_TriggerText(void *ctx, cstring_t key) {
    static char text[MAPTOOL_TEXT];
    return MapTool_String(ctx, key, text), text;
}

/* The triggers World Editor gives a new map, named by the -data archives' strings; false, said, without the data. */
static bool MapTool_DefaultTriggers(stbIniCache_t const *strings, bool tft, w3Triggers_t *out) {
    stbIniCache_t const *trig = MapTool_TriggerData();
    *out = (w3Triggers_t){ 0 };
    if (trig && W3_DefaultTriggers(trig, MapTool_TriggerText, (void *)strings, tft, out)) return true;
    return printf("newmap: no default triggers in the -data archives' UI\\TriggerData.txt; the map gets none\n"), false;
}

/* The whole script of a map that has none, dated now; false with the reason when its triggers are not read. */
static bool MapTool_WholeScript(w3MapDoc_t *doc, w3JassIn_t const *in, w3Text_t *out, char *err, size_t errsz) {
    w3MapFile_t const *wtg = W3Map_Find(doc, "war3map.wtg"), *wct = W3Map_Find(doc, "war3map.wct");
    stbIniCache_t const *trig = MapTool_TriggerData();
    time_t const now = time(NULL);
    char date[MAPTOOL_DATE] = "";
    w3Triggers_t t;
    if (!wtg || !wct) return snprintf(err, errsz, "it has no war3map.wtg and war3map.wct"), false;
    if (!trig) return snprintf(err, errsz, "the -data archives have no UI\\TriggerData.txt"), false;
    w3Bytes_t const g = { wtg->bytes, ARRAY_COUNT(wtg->bytes) }, c = { wct->bytes, ARRAY_COUNT(wct->bytes) };
    if (!W3_ReadTriggers(g, c, trig, &t, err, errsz)) return false;
    strftime(date, sizeof(date), "%a %b %d %H:%M:%S %Y", localtime(&now));
    w3JassWhole_t const whole = { W3_TextOf(in->wts, in->w3i->name), W3_TextOf(in->wts, in->w3i->author), date, &t, trig };
    W3_JassWhole(in, &whole, "\r\n", out);
    return W3_FreeTriggers(&t), true;
}

/* -jassgen -save: the map saved with its script as the editor's save leaves it. Exit status 0 when the map was
 * written with a script made or rewritten, or with one that needed no change; 1 when the script is in another form
 * or the map's triggers are not read, which the line says. */
static int MapTool_JassSave(cstring_t mpq, cstring_t map, cstring_t save) {
    uint32_t size;
    char err[160] = "", *wedata = NULL;
    w3MapDoc_t doc;
    stbIniCache_t ini = { 0 };
    w3JassIn_t in;
    w3Text_t out = { 0 };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size);
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("jassgen %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t *fj = W3Map_Find(&doc, "war3map.j");
    blobFile_t *blob = fj ? fj->data : NULL;
    bool ok = MapTool_JassIn(&doc, &in, &ini, &wedata) && (!fj || blob);
    if (ok && blob && ARRAY_COUNT(blob->bytes)) {
        w3JassResult_t const r = W3_JassRewrite(&in, (char const *)blob->bytes, ARRAY_COUNT(blob->bytes), &out);
        printf("jassgen %s: parts rewritten 0x%X, in another form 0x%X\n", map, r.changed, r.foreign);
        ok = !r.foreign;
    } else if (ok && !(ok = MapTool_WholeScript(&doc, &in, &out, err, sizeof(err)))) {
        printf("jassgen %s: no script made: %s\n", map, err);
    } else if (ok) {
        printf("jassgen %s: whole script made, %u bytes\n", map, out.len);
    }
    if (ok && !blob) {
        w3MapFile_t const made = { .name = "war3map.j", .kind = W3F_J, .data = calloc(1, sizeof(blobFile_t)) };
        ok = made.data && W3Map_Add(&doc, &made, err, sizeof(err)); /* W3Map_Add frees the blob when it fails */
        if (!ok) printf("jassgen %s: no war3map.j to write: %s\n", map, made.data ? err : "out of memory");
        else blob = W3Map_Find(&doc, "war3map.j")->data;
    }
    if (ok) free(blob->bytes), blob->bytes = (uint8_t *)out.text, ARRAY_COUNT(blob->bytes) = out.len, out = (w3Text_t){ 0 };
    if (ok && !(ok = W3Map_Save(&doc, save, err, sizeof(err)))) printf("jassgen %s: save failed: %s\n", map, err);
    maptool_jass_doc = NULL;
    W3_TextFree(&out), Stb_IniCacheFree(&ini), free(wedata), W3Map_Free(&doc), free(data);
    return !ok;
}
