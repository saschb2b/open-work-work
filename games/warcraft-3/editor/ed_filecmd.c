/*
 * ed_filecmd.c - CMD_FILES (ed_filecmd.h): an edit that holds whole map files before and after. The modules change
 * the document between Ed_FilesBegin and Ed_FilesEnd with the map-file operations (w3_imports.c, w3_sounds.c); undo
 * and redo put each file's other state back: its bytes decoded again, the file added or taken out of the archive.
 */
#include "ed_filecmd.h"
#include "ed_assets.h"

static struct edFiles ed_fc_work; /* the edit under way: state[0] and held[0] taken by Ed_FilesBegin */
static bool ed_fc_open;           /* between Begin and End */
static bool ed_fc_touched;        /* the archive's files changed since the last save (Ed_FilesTouched) */

/* A file as it is now into state side of an edit's file; false, logged, when it does not encode. */
static bool Ed_FcTake(struct edFiles *f, uint32_t i, uint32_t side) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, f->file[i].name);
    char err[160] = "";
    edBytes_t *b = &f->file[i].state[side];
    f->file[i].held[side] = file != NULL;
    if (!file) return true;
    if (W3Map_EncodeFile(file, &b->bytes, &ARRAY_COUNT(b->bytes), err, sizeof(err))) return true;
    return fprintf(stderr, "editor: %s does not write: %s\n", file->name, err), false;
}

void Ed_FilesFree(struct edFiles *f) {
    if (!f) return;
    FOR_LOOP(i, f->count) free(f->file[i].name), free(f->file[i].state[0].bytes), free(f->file[i].state[1].bytes);
    if (f != &ed_fc_work) free(f);
    else *f = (struct edFiles){ 0 };
}

bool Ed_FilesBegin(cstring_t const *names, uint32_t count) {
    Ed_FilesFree(&ed_fc_work);
    FOR_LOOP(i, MIN(count, ED_FILES_MAX)) {
        ed_fc_work.count = i + 1;
        if ((ed_fc_work.file[i].name = strdup(names[i])) && Ed_FcTake(&ed_fc_work, i, 0)) continue;
        return Ed_FilesFree(&ed_fc_work), false;
    }
    return ed_fc_open = true;
}

/* The layers' lists are structs of the document's files: after a file's struct was replaced they are taken again. */
static void Ed_FcRebind(void) {
    FOR_LOOP(l, LAYER_COUNT) {
        w3MapFile_t const *file = ed_places[l].file ? W3Map_Find(&ed.doc.map, ed_places[l].file) : NULL;
        ed.doc.place[l] = file ? file->data : NULL;
    }
}

static bool Ed_FcSame(struct edFiles const *f, uint32_t i) {
    edBytes_t const *a = &f->file[i].state[0], *b = &f->file[i].state[1];
    if (f->file[i].held[0] != f->file[i].held[1] || ARRAY_COUNT(a->bytes) != ARRAY_COUNT(b->bytes)) return false;
    return !ARRAY_COUNT(a->bytes) || !memcmp(a->bytes, b->bytes, ARRAY_COUNT(a->bytes));
}

void Ed_FilesEnd(edString_t title) {
    struct edFiles *w = &ed_fc_work, *kept;
    uint32_t n = 0;
    bool ok = ed_fc_open;
    ed_fc_open = false;
    FOR_LOOP(i, ok ? w->count : 0) ok &= Ed_FcTake(w, i, 1);
    /* only what the edit changed stays in it; a file that joined or left, or one kept raw, marks the archive */
    FOR_LOOP(i, ok ? w->count : 0) {
        w3MapFile_t const *file = W3Map_Find(&ed.doc.map, w->file[i].name);
        if (Ed_FcSame(w, i)) {
            free(w->file[i].name), free(w->file[i].state[0].bytes), free(w->file[i].state[1].bytes);
            continue;
        }
        if (!file || !file->data || !w->file[i].held[0]) ed_fc_touched = true;
        w->file[n++] = w->file[i];
    }
    w->count = ok ? n : w->count, w->title = title;
    if (!ok || !n || !(kept = malloc(sizeof(*kept)))) {
        if (ok && n) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for an edit of %u files; it cannot be undone", n);
        return Ed_FilesFree(w);
    }
    *kept = *w, *w = (struct edFiles){ 0 };
    Ed_FcRebind();
    FOR_LOOP(i, kept->count) Ed_AssetChanged(kept->file[i].name); /* an imported model draws at once (ed_assets.c) */
    Ed_Push(&(edCmd_t){ .kind = CMD_FILES, .rec.files = kept });
}

/* One file put into a state of an edit: gone, or holding those bytes, decoded when the file has a codec. */
static void Ed_FcPut(cstring_t name, edBytes_t const *b, bool held) {
    w3MapDoc_t *doc = &ed.doc.map;
    w3MapFile_t *file = W3Map_Find(doc, name);
    w3FileKind_t const kind = W3_FileKind(name);
    char err[160] = "";
    uint32_t const size = ARRAY_COUNT(b->bytes);
    if (!held) {
        if (file) W3Map_Remove(doc, file), ed_fc_touched = true;
        return;
    }
    uint8_t *bytes = malloc(MAX(size, 1u));
    void *data = kind != W3F_RAW && (!file || file->data) ? W3_DecodeFile(kind, b->bytes, size, &doc->ctx, err, sizeof(err)) : NULL;
    bool const raw = kind == W3F_RAW || (file && !file->data);
    if (!bytes || (!raw && !data)) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "%s does not go back: %s", name, bytes ? err : "out of memory");
        return free(bytes), W3_FreeFile(kind, data);
    }
    memcpy(bytes, b->bytes, size);
    if (file && !raw) {
        /* the file keeps the bytes it was read as, which a save compares with (W3Map_Changed) */
        W3_FreeFile(kind, file->data), file->data = data, free(bytes);
    } else if (file) {
        free(file->bytes), file->bytes = bytes, ARRAY_COUNT(file->bytes) = size, ed_fc_touched = true;
    } else if (raw) {
        if (!W3Map_Add(doc, &(w3MapFile_t){ .name = (char *)name, .kind = W3F_RAW, .bytes = bytes, .bytes_count = size }, err, sizeof(err)))
            Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "%s does not go back: %s", name, err);
        ed_fc_touched = true;
    } else {
        if (!W3Map_AddData(doc, name, data)) W3_FreeFile(kind, data), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for %s", name);
        free(bytes), ed_fc_touched = true;
    }
}

/* Undo and redo. Files leave before files join: a renamed import's old path goes before its new one comes, so two
 * states never need the same name twice. */
void Ed_FilesApply(struct edFiles const *f, bool forward) {
    uint32_t const side = forward ? 1 : 0;
    FOR_LOOP(i, f->count) if (!f->file[i].held[side]) Ed_FcPut(f->file[i].name, &f->file[i].state[side], false);
    FOR_LOOP(i, f->count) if (f->file[i].held[side]) Ed_FcPut(f->file[i].name, &f->file[i].state[side], true);
    Ed_FcRebind();
    FOR_LOOP(i, f->count) Ed_AssetChanged(f->file[i].name);
}

bool Ed_FilesTouched(void) { return ed_fc_touched; }
void Ed_FilesSaved(void) { ed_fc_touched = false; }
