/*
 * ed_resize.c - Scenario > Map Size and Camera Bounds with Modify Map Bounds: the open map made larger or smaller
 * (docs/editor/map-size.md). w3_resize.c resizes the files; this is the edit: every file's bytes before and after,
 * which undo and redo decode back into the document, and everything of the editor that is as large as the terrain
 * built again (the blight mask, the pathing and shadows the edits follow, the renderer's terrain and shadows, the
 * models of the placements).
 */
#include "ed_resize.h"
#include "ed_newmap.h"
#include "ed_unit.h"
#include "ed_models.h"
#include "ed_mapscript.h"
#include "games/warcraft-3/common/w3_resize.h"
#include <stdlib.h>

/* The files of edResizeFile_t: the map file, its codec, its struct's size, and whether it follows the terrain's size
 * (a map that keeps such a file as read cannot be resized). */
static struct {
    cstring_t name;
    w3FileKind_t kind;
    size_t size;
    bool sized;
} const ed_rs_files[RS_COUNT] = {
    [RS_W3E] = { "war3map.w3e", W3F_W3E, sizeof(w3eFile_t), true },
    [RS_W3I] = { "war3map.w3i", W3F_W3I, sizeof(w3iFile_t), true },
    [RS_WTS] = { "war3map.wts", W3F_WTS, sizeof(wtsFile_t), false },
    [RS_J] = { "war3map.j", W3F_J, sizeof(blobFile_t), false },
    [RS_WPM] = { "war3map.wpm", W3F_WPM, sizeof(wpmFile_t), true },
    [RS_SHD] = { "war3map.shd", W3F_SHD, sizeof(blobFile_t), true },
    [RS_DOO] = { "war3map.doo", W3F_DOO, sizeof(dooFile_t), true },
    [RS_UNITS] = { "war3mapUnits.doo", W3F_UNITS, sizeof(unitsFile_t), true },
    [RS_W3R] = { "war3map.w3r", W3F_W3R, sizeof(w3rFile_t), true },
    [RS_W3C] = { "war3map.w3c", W3F_W3C, sizeof(w3cFile_t), true },
};

/* The document's decoded struct of a file; NULL when the map keeps it as read or has none. */
static void *Ed_RsDoc(uint32_t f) {
    w3MapFile_t const *file = W3Map_Find(&ed.doc.map, ed_rs_files[f].name);
    return file ? file->data : NULL;
}

bool Ed_CanResize(cstring_t *why) {
    static char said[ED_MAX_STRING];
    w3PathTables_t *path;
    w3ShadowTables_t *shades;
    Ed_PathSets(&path, &shades);
    FOR_LOOP(f, RS_COUNT) {
        w3MapFile_t const *file = W3Map_Find(&ed.doc.map, ed_rs_files[f].name);
        bool const raw = file && !file->data, tables = f == RS_WPM ? path != NULL : f != RS_SHD || shades;
        if (!ed_rs_files[f].sized || !file || (!raw && tables)) continue;
        snprintf(said, sizeof(said), raw ? "%s is kept as read" : "the game data lacks a table %s is built from", ed_rs_files[f].name);
        return *why = said, false;
    }
    return ed.doc.w3e && ed.doc.w3i;
}

w3eFile_t Ed_Resized(int32_t const add[4]) {
    w3eFile_t const *e = ed.doc.w3e;
    return (w3eFile_t){ .version = e->version, .width = (uint32_t)((int32_t)e->width + add[0] + add[1]),
                        .height = (uint32_t)((int32_t)e->height + add[2] + add[3]),
                        .center = { e->center[0] - TILE_SIZE * (float)add[0], e->center[1] - TILE_SIZE * (float)add[2] } };
}

bool Ed_CameraInOrder(w3iFile_t *w, w3eFile_t const *e) {
    W3_CameraBounds(w, e);
    return w->camera[0] < w->camera[2] && w->camera[1] < w->camera[3];
}

/* A World Editor message with its %d taken by numbers, in order; a number the text has no place for is left out. */
static cstring_t Ed_Numbered(cstring_t text, uint32_t const *nums, uint32_t count) {
    static char out[ED_MAX_STRING];
    size_t n = 0;
    uint32_t used = 0;
    for (; *text && n + 1 < sizeof(out); text++) {
        if (text[0] == '%' && text[1] == 'd' && used < count) n += (size_t)snprintf(out + n, sizeof(out) - n, "%u", nums[used++]), text++;
        else out[n++] = *text;
    }
    out[MIN(n, sizeof(out) - 1)] = '\0';
    return out;
}

/* TODO: World Editor's WESTRING_ERROR_MAPSIZETOOMANYCELLS names a largest area its data does not hold; a side's
 * MaximumMapSize is the only bound here. The multiple is MinimumMapSize, New Map's step: every one of the 227 maps
 * below the 1.29.2 install's Maps folder is whole 32s a side. */
cstring_t Ed_SizeRefused(int32_t const add[4]) {
    w3eFile_t const e = Ed_Resized(add);
    uint32_t const side[2] = { e.width - 1, e.height - 1 }, range[2] = { ednm.min, ednm.max };
    if (!ednm.min || !ednm.max) return NULL; /* the data has no sizes: logged when it was read */
    FOR_LOOP(i, 2) if (side[i] < ednm.min || side[i] > ednm.max) return Ed_Numbered(edp.text[P_WARN_MAPSIZE], range, 2);
    FOR_LOOP(i, 2) if (side[i] % ednm.min) return Ed_Numbered(edp.text[P_ERR_NOTMULTIPLE], &ednm.min, 1);
    return NULL;
}

/* doc takes other's contents and other the old ones, which go when other is freed: whoever holds doc's pointer sees
 * the new file. */
static void Ed_RsSwap(uint32_t f, void *doc, void *other) {
    uint8_t *a = doc, *b = other;
    FOR_LOOP(i, ed_rs_files[f].size) {
        uint8_t const t = a[i];
        a[i] = b[i], b[i] = t;
    }
}

/* Everything of the editor that is as large as the terrain or counts the placements, built again for the document as
 * it is now; the renderer takes the terrain at its new size and the shadows after it. */
static void Ed_RsRefresh(bool script) {
    Ed_EndDrag();
    free(ed.brush.before), ed.brush.before = NULL;
    Ed_TerrainClose(), Ed_TerrainOpen();
    ed.doc.repath = false, ed.doc.shd = NULL;
    Ed_PathOpen();
    Ed_ModelsClose();
    ed.sel.index = -1;
    Ed_UnitOpen();
    Ed_Redraw();
    if (ed.doc.shd) ed.re->UpdateMapFile("war3map.shd", ed.doc.shd->bytes, ARRAY_COUNT(ed.doc.shd->bytes));
    if (script) Ed_ScriptReload();
}

void Ed_ResizeApply(struct edResize const *r, bool forward) {
    FOR_LOOP(f, RS_COUNT) {
        char err[160] = "";
        edBytes_t const *b = &r->file[f][forward];
        void *doc = Ed_RsDoc(f), *file;
        if (!doc || IS_ARRAY_EMPTY(b->bytes)) continue;
        if (!(file = W3_DecodeFile(ed_rs_files[f].kind, b->bytes, ARRAY_COUNT(b->bytes), &ed.doc.map.ctx, err, sizeof(err)))) {
            fprintf(stderr, "editor: %s as the resize wrote it does not read: %s\n", ed_rs_files[f].name, err);
            continue;
        }
        Ed_RsSwap(f, doc, file);
        W3_FreeFile(ed_rs_files[f].kind, file);
    }
    Ed_RsRefresh(!IS_ARRAY_EMPTY(r->file[RS_J][forward].bytes));
}

void Ed_ResizeFree(struct edResize *r) {
    if (!r) return;
    FOR_LOOP(f, RS_COUNT) free(r->file[f][0].bytes), free(r->file[f][1].bytes);
    free(r);
}

/* Every file of the document as bytes into half (0 before, 1 after) of r; false, logged, when one does not write. */
static bool Ed_RsKeep(struct edResize *r, uint32_t half) {
    FOR_LOOP(f, RS_COUNT) {
        char err[160] = "";
        void const *doc = Ed_RsDoc(f);
        edBytes_t *b = &r->file[f][half];
        if (doc && !W3_EncodeFile(ed_rs_files[f].kind, doc, &b->bytes, &ARRAY_COUNT(b->bytes), err, sizeof(err)))
            return Ed_Fail(S_ERROR_SYSTEM, ed_rs_files[f].name, "%s", err), false;
    }
    return true;
}

/* war3map.j's World Editor parts from the document as the resize left it (the camera bounds, and the placements,
 * regions and cameras that went); a script in another form stays, which the status bar says once a map. */
static void Ed_RsScript(void) {
    blobFile_t *j = Ed_RsDoc(RS_J);
    w3Text_t out = { 0 };
    if (!j || !ARRAY_COUNT(j->bytes)) return; /* none: the save writes the whole one */
    w3JassResult_t const r = Ed_MapScriptParts(ed.doc.w3i, j->bytes, ARRAY_COUNT(j->bytes), &out);
    if (r.changed) free(j->bytes), j->bytes = (uint8_t *)out.text, ARRAY_COUNT(j->bytes) = out.len;
    else W3_TextFree(&out);
    Ed_MapScriptTell(r);
}

bool Ed_ResizeOK(edCopies_t *w, int32_t const add[4]) {
    char err[160] = "";
    cstring_t why = "", refused = Ed_SizeRefused(add);
    int32_t margins[4], was[4];
    w3Resized_t gone;
    w3Resize_t in = { .w3e = ed.doc.w3e, .w3i = ed.doc.w3i, .wpm = Ed_RsDoc(RS_WPM), .shd = Ed_RsDoc(RS_SHD),
                      .doo = Ed_RsDoc(RS_DOO), .units = Ed_RsDoc(RS_UNITS), .w3r = Ed_RsDoc(RS_W3R), .w3c = Ed_RsDoc(RS_W3C),
                      .rarity = ed.rarity_sum ? ed.rarity : NULL, .seed = ed.time * 2654435761u, .map = ed.doc.path };
    if (refused) return snprintf(ed.status, sizeof(ed.status), "%s", refused), false;
    if (!Ed_CanResize(&why)) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the map cannot be resized: %s", why), false;
    struct edResize *r = calloc(1, sizeof(*r));
    if (!r || !Ed_RsKeep(r, 0)) return Ed_ResizeFree(r), false;
    Ed_PathSets(&in.path, &in.shadows);
    /* the dialog's properties go in first; the resize needs the margins as they were, to rebuild what stood on them */
    memcpy(margins, w->w3i->margins, sizeof(margins)), memcpy(was, ed.doc.w3i->margins, sizeof(was));
    Ed_RsSwap(RS_W3I, ed.doc.w3i, w->w3i);
    if (w->wts) Ed_RsSwap(RS_WTS, Ed_RsDoc(RS_WTS), w->wts);
    memcpy(ed.doc.w3i->margins, was, sizeof(was));
    if (!W3_Resize(&in, add, margins, &gone, err, sizeof(err))) {
        Ed_RsSwap(RS_W3I, ed.doc.w3i, w->w3i);
        if (w->wts) Ed_RsSwap(RS_WTS, Ed_RsDoc(RS_WTS), w->wts);
        memcpy(w->w3i->margins, margins, sizeof(margins));
        return Ed_ResizeFree(r), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the map was not resized: %s", err), false;
    }
    Ed_RsScript();
    bool same = Ed_RsKeep(r, 1); /* a file that does not write now is logged; the edit keeps what does */
    FOR_LOOP(f, RS_COUNT) {
        edBytes_t *b = r->file[f];
        uint32_t const n = ARRAY_COUNT(b[1].bytes);
        if (n != ARRAY_COUNT(b[0].bytes) || (n && memcmp(b[0].bytes, b[1].bytes, n))) same = false;
        else free(b[0].bytes), free(b[1].bytes), b[0] = b[1] = (edBytes_t){ 0 };
    }
    if (same) Ed_ResizeFree(r);
    else Ed_Push(&(edCmd_t){ .kind = CMD_RESIZE, .rec.resize = r });
    Ed_RsRefresh(!same && !IS_ARRAY_EMPTY(r->file[RS_J][1].bytes));
    return true;
}
