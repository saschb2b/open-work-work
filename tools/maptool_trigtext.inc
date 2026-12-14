/*
 * maptool_trigtext.inc - maptool -trigtext (included by maptool.c, docs/editor/trigger-text.md): a map's GUI triggers
 * as text on stdout, one Trigger Editor row a line (w3_trigtext.c), so two versions of war3map.wtg and war3map.wct
 * diff as words instead of bytes.
 */

/* What the words read: the -data archives' WorldEditStrings.txt and the map's war3map.wts. */
typedef struct {
    stbIniCache_t const *strings;
    wtsFile_t const *wts;
} mapToolTrig_t;

/* A World Editor string without its menu accelerators: "En&abled" shows as Enabled, "&&" as one &, as the editor's
 * Ed_Resolve draws it. */
static cstring_t MapTool_TrigWord(void *ctx, cstring_t key) {
    static char text[MAPTOOL_TEXT];
    cstring_t const from = MapTool_TriggerText((void *)((mapToolTrig_t *)ctx)->strings, key);
    size_t n = 0;
    for (cstring_t at = from; *at && n + 1 < sizeof(text); at++) {
        if (*at == '&' && !*++at) break;
        text[n++] = *at;
    }
    return text[n] = '\0', text;
}

/* A TRIGSTR_ value as the map's war3map.wts holds it. TODO: the editor names a generated global by its object
 * (ed_trigtext.c, which reads the open document); maptool shows gg_ names as they are. */
static bool MapTool_TrigValue(void *ctx, cstring_t value, char *out, size_t size) {
    wtsFile_t const *wts = ((mapToolTrig_t *)ctx)->wts;
    return wts && !strncmp(value, "TRIGSTR_", 8) && snprintf(out, size, "%s", W3_TextOf(wts, value)) >= 0;
}

/* -trigtext: the triggers in words, with the -data archives' UI\TriggerData.txt, UI\TriggerStrings.txt and
 * UI\WorldEditStrings.txt. Exit status 1, with the reason, when the map, the data or its triggers do not read. */
static int MapTool_TrigText(cstring_t mpq, cstring_t map) {
    uint32_t size;
    char err[160] = "", *words_text = MapTool_Text("UI\\TriggerStrings.txt"), *strings_text = MapTool_Text("UI\\WorldEditStrings.txt");
    stbIniCache_t words = { 0 }, strings = { 0 };
    stbIniCache_t const *data = MapTool_TriggerData();
    w3MapDoc_t doc = { 0 };
    w3Triggers_t t = { 0 };
    w3Text_t out = { 0 };
    uint8_t *bytes = MapTool_ReadMap(mpq, map, &size);
    bool const open = bytes && W3Map_Open(&doc, bytes, size, err, sizeof(err));
    bool const texts = words_text && strings_text && Stb_IniCacheLoadBuffer(&words, words_text) && Stb_IniCacheLoadBuffer(&strings, strings_text);
    if (open) W3Map_Decode(&doc);
    bool const ok = open && data && texts && W3Map_ReadTriggers(&doc, data, &t, err, sizeof(err));
    if (ok) {
        w3MapFile_t const *wts = W3Map_Find(&doc, "war3map.wts");
        mapToolTrig_t ctx = { &strings, wts ? wts->data : NULL };
        w3TrigWords_t const w = { .words = &words, .data = data, .text = MapTool_TrigWord, .value = MapTool_TrigValue, .ctx = &ctx };
        W3_TrigDump(&w, &t, &out);
        fwrite(out.text, 1, out.len, stdout);
    } else {
        fprintf(stderr, "trigtext %s: %s\n", map, !bytes ? "cannot read the map" : !open ? err : !data ? "no UI\\TriggerData.txt in the -data archives"
                : !texts ? "no UI\\TriggerStrings.txt or UI\\WorldEditStrings.txt in the -data archives" : err);
    }
    W3_TextFree(&out), W3_FreeTriggers(&t), W3Map_Free(&doc), free(bytes);
    Stb_IniCacheFree(&words), Stb_IniCacheFree(&strings), free(words_text), free(strings_text);
    return !ok;
}
