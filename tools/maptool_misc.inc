/*
 * maptool_misc.inc - maptool -misc (included by maptool.c, docs/editor/gameplay-constants.md): a map's
 * war3mapMisc.txt and war3mapSkin.txt read with the -data archives' Units\MiscMetaData.slk and UI\SkinMetaData.slk
 * (games/warcraft-3/common/w3_misc.c), what the metadata cannot place counted, and the text edits checked on every
 * key; -set changes a key as the editor's Gameplay Constants and Game Interface dialogs do, and -save writes the map.
 */
#include "games/warcraft-3/common/w3_misc.c"

#define MAPTOOL_MISC_NAMED 8 // keys -v names per file and problem

/* What -misc counts in one file. */
typedef struct {
    uint32_t pairs, unknown, invalid, refs, lost, moved;
} mapToolMiscCount_t;

/* The map's file of a kind, decoded; made empty when create and the map has none. NULL when it has none. */
static blobFile_t *MapTool_MiscFile(w3MapDoc_t *doc, w3MiscKind_t k, bool create) {
    w3MapFile_t *f = W3Map_Find(doc, w3_misc_kinds[k].file);
    blobFile_t *made = !f && create ? calloc(1, sizeof(*made)) : NULL;
    if (made && !(f = W3Map_AddData(doc, w3_misc_kinds[k].file, made))) free(made);
    return f ? f->data : NULL;
}

/* -set SECTION.KEY=VALUE, or SECTION.KEY to take the key out, on the file whose metadata names the field, as the
 * dialog's Edit Value and Reset Value. False, said, for a field no metadata names or a value it does not take. */
static bool MapTool_MiscSet(w3MapDoc_t *doc, w3MiscData_t const *data, cstring_t set) {
    char section[W3M_MAX_NAME], key[W3M_MAX_NAME];
    cstring_t const eq = strchr(set, '=');
    w3MapFile_t const *fw = W3Map_Find(doc, "war3map.wts");
    if (sscanf(set, "%63[^.=].%63[^=]", section, key) != 2) return printf("misc: -set %s is no SECTION.KEY=VALUE\n", set), false;
    FOR_LOOP(k, W3M_KINDS) {
        w3MiscField_t const *f = W3_MiscField(&data[k], section, key);
        blobFile_t *file = f ? MapTool_MiscFile(doc, k, eq != NULL) : NULL;
        if (!f) continue;
        if (!eq && file) W3_TxtUnset(file, f->section, f->field);
        if (!eq) return true;
        if (!W3_MiscValid(f, eq + 1)) return printf("misc: %s.%s (%s) takes no \"%s\"\n", section, key, f->type, eq + 1), false;
        return file && W3_MiscSet(file, f, eq + 1, fw ? fw->data : NULL);
    }
    return printf("misc: -set %s names no field of the metadata\n", set), false;
}

/* One file against its metadata: keys no field names, values the field does not take, war3map.wts references and the
 * ones that resolve to nothing; and the text edits on a copy: every key set to its own value must leave every byte
 * where it was (moved counts the keys that do not). -v names the first few of each. */
static void MapTool_MiscCount(w3MiscData_t const *d, blobFile_t const *file, wtsFile_t const *wts, mapToolMiscCount_t *c, bool verbose) {
    w3TxtPair_t it = { 0 };
    blobFile_t copy = { .bytes = malloc(MAX(ARRAY_COUNT(file->bytes), 1u)) };
    char value[W3M_MAX_VALUE];
    if (copy.bytes) memcpy(copy.bytes, file->bytes, ARRAY_COUNT(file->bytes)), ARRAY_COUNT(copy.bytes) = ARRAY_COUNT(file->bytes);
    while (W3_TxtNext(file, &it)) {
        w3MiscField_t const *f = W3_MiscField(d, it.section, it.key);
        snprintf(value, sizeof(value), "%.*s", (int)it.len, (char const *)file->bytes + it.value);
        bool const ref = !strncmp(value, "TRIGSTR_", 8), bad = f && !ref && !W3_MiscValid(f, value);
        bool const same = copy.bytes && W3_TxtSet(&copy, it.section, it.key, value) && ARRAY_COUNT(copy.bytes) == ARRAY_COUNT(file->bytes) && !memcmp(copy.bytes, file->bytes, ARRAY_COUNT(file->bytes));
        c->pairs++, c->refs += ref, c->lost += ref && W3_TrigStr(wts, value) < 0, c->moved += !same;
        uint32_t *n = !f ? &c->unknown : bad ? &c->invalid : NULL;
        if (n && (*n)++ < MAPTOOL_MISC_NAMED && verbose)
            printf("  %s [%s] %s=%s: %s\n", w3_misc_kinds[d->kind].file, it.section, it.key, value, f ? "no value its field takes" : "no field of the metadata");
    }
    free(copy.bytes);
}

/* -misc: both files against the metadata, after any -set, which -save writes. Exit status 0 only when every key's
 * line is found where it stands and every reference resolves. */
static int MapTool_Misc(mapToolProps_t const *p, bool verbose) {
    uint32_t size;
    char err[160] = "";
    w3MapDoc_t doc = { 0 };
    w3MiscData_t data[W3M_KINDS];
    uint8_t *bytes = MapTool_ReadMap(p->mpq, p->map, &size);
    bool ok = bytes && W3Map_Open(&doc, bytes, size, err, sizeof(err));
    int status = 0;
    if (!ok) return printf("misc %s: %s\n", p->map, bytes ? err : "cannot read the map"), free(bytes), 1;
    W3Map_Decode(&doc);
    FOR_LOOP(k, W3M_KINDS) {
        data[k] = (w3MiscData_t){ .read = MapTool_DataRead, .release = MapTool_DataRelease };
        ok &= W3_LoadMiscData(&data[k], k);
    }
    FOR_LOOP(i, ok ? p->num_sets : 0) ok &= MapTool_MiscSet(&doc, data, p->sets[i]);
    w3MapFile_t const *fw = W3Map_Find(&doc, "war3map.wts");
    FOR_LOOP(k, ok ? W3M_KINDS : 0) {
        mapToolMiscCount_t c = { 0 };
        blobFile_t const *file = MapTool_MiscFile(&doc, k, false);
        if (!file) continue;
        MapTool_MiscCount(&data[k], file, fw ? fw->data : NULL, &c, verbose);
        printf("misc %s: %s %u bytes, %u keys, %u of no field, %u of no value its field takes, %u references, %u unresolved, %u not found again%s\n",
               p->map, w3_misc_kinds[k].file, ARRAY_COUNT(file->bytes), c.pairs, c.unknown, c.invalid, c.refs, c.lost, c.moved, c.moved || c.lost ? " DIFFER" : "");
        status |= c.moved || c.lost;
    }
    if (ok && p->save && !W3Map_Save(&doc, p->save, err, sizeof(err))) printf("misc: save failed: %s\n", err), ok = false;
    FOR_LOOP(k, W3M_KINDS) W3_FreeMiscData(&data[k]);
    W3Map_Free(&doc), free(bytes);
    return !ok || status;
}
