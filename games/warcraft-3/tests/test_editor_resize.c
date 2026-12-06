/*
 * test_editor_resize.c - the map editor's Map Size and Camera Bounds page with Modify Map Bounds
 * (games/warcraft-3/editor/ed_resize.c, games/warcraft-3/common/w3_resize.c, docs/editor/map-size.md) with
 * test_editor.h's hand. Launch-direct.w3m is 32 by 32 tiles with every camera margin 4, a war3map.wpm and no
 * war3map.shd; the pathing maps are 8 by 8 tiles with doodads, units, regions, cameras and baked shadows. The fixture
 * data's [WorldEditMisc] takes 32 to 128 tiles a side in Reign of Chaos and 32 to 96 in The Frozen Throne, its
 * [WorldEditColors] MapSizeDlg_NewTerrain and the two size messages are each edition's own.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_resize.h"
#include "games/warcraft-3/common/w3_resize.h"
#include "games/warcraft-3/common/w3_newmap.h"

#define TZ_TEXTS 4      // edition texts TZ_T keeps at once: a step names at most this many
#define TZ_ARROWS 8     // the Size page's arrows, the last triangles of its frame: each side's grow, then shrink
#define TZ_GROW 32      // tiles the mouse test adds at the left: World Editor takes whole 32s a side
#define TZ_LAUNCH "Maps\\Launch-direct.w3m"
#define TZ_EDGE_BYTE 3  // a war3map.w3e vertex's byte holding the map edge bit: the water word's high byte
#define TZ_EDGE_BIT 0x40

/* The edition a test runs in: its fs_expansion, the letter its strings end in, its pathing map, the saved maps, the
 * message for a size that is no multiple of 32, the new terrain's colour (R, G, B, A of [WorldEditColors]' A,R,G,B). */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, undone, saved, multiple, range;
    struct nk_color fresh;
} const tz_editions[] = {
    { "0", 'R', TE_PATHING, "Maps\\Doc\\Unsized.w3m", "Maps\\Doc\\Resized.w3m", "Kein Vielfaches von 32-R",
      "Seite zwischen 32 und 128-R", { 20, 180, 30, 250 } },
    { "1", 'X', TE_PATHING_TFT, "Maps\\Doc\\Unsized.w3x", "Maps\\Doc\\Resized.w3x", "Vielfaches von 32 fehlt-X",
      "Nur 32 bis 96 je Seite-X", { 30, 190, 20, 240 } },
};

/* What a test keeps of the map before the resize: every file's bytes in one block, the terrain's vertices and corner,
 * the pathing cells. */
static struct {
    uint32_t ed, clicks;
    uint8_t *files, *verts, *cells;
    uint32_t size, w, h, cw;
    float corner[2];
} tz;

static cstring_t TZ_T(cstring_t text) {
    static char out[TZ_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tz_editions[tz.ed].tag, out[next++ % TZ_TEXTS], ED_MAX_STRING);
}

static void TZ_Arrow(uint32_t n) {
    struct nk_vec2 const at = te.tris[te.num_tris - TZ_ARROWS + n];
    TE_Down(at.x, at.y), te.release = true;
}

/* Every file of the document as a save writes it, one after the other. */
static uint8_t *TZ_Files(uint32_t *size) {
    uint8_t *all = NULL;
    *size = 0;
    FOR_EACH_ARRAY(w3MapFile_t, file, ed.doc.map.files) {
        uint8_t *out = NULL;
        uint32_t len = 0;
        char err[160] = "";
        if (!W3Map_EncodeFile(file, &out, &len, err, sizeof(err))) continue;
        all = realloc(all, *size + len + 1);
        memcpy(all + *size, out, len), *size += len;
        free(out);
    }
    return all;
}

static bool TZ_SameFiles(uint8_t const *files, uint32_t size) {
    uint32_t now = 0;
    uint8_t *all = TZ_Files(&now);
    bool const same = all && now == size && !memcmp(all, files, size);
    free(all);
    return same;
}

static void TZ_Keep(void) {
    w3eFile_t const *e = ed.doc.w3e;
    free(tz.files), free(tz.verts), free(tz.cells);
    tz.files = TZ_Files(&tz.size);
    tz.w = e->width, tz.h = e->height, tz.corner[0] = e->center[0], tz.corner[1] = e->center[1];
    tz.verts = malloc(Ed_VertBytes()), memcpy(tz.verts, Ed_Verts(), Ed_VertBytes());
    tz.cw = ed.doc.wpm->width;
    tz.cells = malloc(ARRAY_COUNT(ed.doc.wpm->cells)), memcpy(tz.cells, ed.doc.wpm->cells, ARRAY_COUNT(ed.doc.wpm->cells));
}

/* The terrain holds every kept vertex dx columns and dy rows on, but for its map edge bit, the added ones as World
 * Editor leaves them, and the map edge on each tile outside the playable area and no other. */
static bool TZ_Terrain(int32_t dx, int32_t dy) {
    w3eFile_t const *e = ed.doc.w3e;
    int32_t const *m = ed.doc.w3i->margins, W = (int32_t)e->width - 1, H = (int32_t)e->height - 1;
    FOR_LOOP(y, e->height) FOR_LOOP(x, e->width) {
        int32_t const X = (int32_t)x, Y = (int32_t)y, ox = X - dx, oy = Y - dy;
        w3eVertex_t v = e->verts[y * e->width + x];
        bool const edge = X < W && Y < H && (X < m[0] || X >= W - m[1] || Y < m[2] || Y >= H - m[3]);
        if (!!(v.water & W3E_MAP_EDGE) != edge) return false;
        if (ox >= 0 && oy >= 0 && ox < (int32_t)tz.w && oy < (int32_t)tz.h) {
            w3eVertex_t old;
            memcpy(&old, tz.verts + ((size_t)oy * tz.w + ox) * sizeof(old), sizeof(old));
            old.water &= (uint16_t)~W3E_MAP_EDGE, v.water &= (uint16_t)~W3E_MAP_EDGE;
            if (memcmp(&old, &v, sizeof(v))) return false;
        } else if (v.height != W3_NEW_HEIGHT || (v.water & 0x3FFF) != W3_NEW_DRY || v.ground || v.cliff != 0xF2 ||
                   (v.detail & 31) >= W3_CELL_IDS || v.detail >> 5 >= W3_FILL_CLIFFS)
            return false;
    }
    return true;
}

/* The pathing holds every cell of the old map's tiles from x0 to x1 and y0 to y1 where the resize put them. */
static bool TZ_Cells(int32_t dx, int32_t dy, uint32_t const t[4]) {
    wpmFile_t const *wpm = ed.doc.wpm;
    for (uint32_t y = t[1] * 4; y < t[3] * 4; y++) for (uint32_t x = t[0] * 4; x < t[2] * 4; x++)
        if (wpm->cells[(y + (uint32_t)dy * 4) * wpm->width + x + (uint32_t)dx * 4] != tz.cells[y * tz.cw + x]) return false;
    return true;
}

static bool TZ_Square(struct nk_color c) {
    FOR_LOOP(i, te.num_squares) if (!memcmp(&te.square_colors[i], &c, sizeof(c))) return true;
    return false;
}

/* The saved map read back through the codecs: its terrain's size and corner and its pathing's. */
static void TZ_Saved(cstring_t path, uint32_t w, uint32_t h) {
    uint32_t size = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    uint8_t *saved = TE_ReadSaved(path, &size);
    T_NOT_NULL(saved);
    if (!saved) return;
    T_ASSERT(W3Map_Open(&doc, saved, size, err, sizeof(err)));
    W3Map_Decode(&doc);
    w3MapFile_t const *fe = W3Map_Find(&doc, "war3map.w3e"), *fp = W3Map_Find(&doc, "war3map.wpm");
    w3MapFile_t const *fi = W3Map_Find(&doc, "war3map.w3i");
    T_ASSERT(fe && fe->data && fp && fp->data && fi && fi->data);
    if (fe && fe->data && fp && fp->data && fi && fi->data) {
        w3eFile_t const *e = fe->data;
        T_ASSERT(e->width == w + 1 && e->height == h + 1 && W3_PathingFits(e, fp->data) && W3_CameraFits(fi->data, e));
        T_ASSERT(e->center[0] == ed.doc.w3e->center[0] && e->center[1] == ed.doc.w3e->center[1]);
    }
    W3Map_Free(&doc), free(saved);
}

/* Map Size and Camera Bounds on a 32 by 32 map: Modify Map Bounds is offered, and with it the left arrow adds a column
 * of tiles a click (the new terrain in its colour, the full and playable sizes after it). OK on 33 by 32 is refused
 * with World Editor's message, the dialog stays and nothing is edited; 31 clicks more and OK make one edit: 64 by 32
 * tiles, the corner 32 tiles further left, every vertex and pathing cell where it was in the world, the renderer
 * given the new terrain. Undo puts every file back byte for byte, Redo resizes again, and the save reads back. */
static void TZ_StepGrow(void) {
    w3iFile_t const *w = ed.doc.w3i;
    w3eFile_t const *e = ed.doc.w3e;
    char full[32];
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TZ_T("Szenario-#"))) te.stage++; break;
    case 1: if (TE_Click(TZ_T("Kartengröße und Kameragrenzen-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find(TZ_T("Spielbar-#"))) break;
        T_ASSERT(TE_Find("32 x 32") && !TE_Grey(TZ_T("Kartengrenzen modifizieren-#")) && te.num_tris >= TZ_ARROWS);
        TZ_Keep(), tz.clicks = 0;
        if (TE_Click(TZ_T("Kartengrenzen modifizieren-#"))) te.stage++;
        break;
    case 3: TZ_Arrow(0), tz.clicks = 1, te.stage++; break;
    case 4:
        if (!TE_Find("33 x 32")) break;
        T_ASSERT(TE_Find("25 x 24") != NULL);
        if (TE_Click(TZ_T("OK-#"))) te.stage++, te.wait = 2;
        break;
    case 5:
        T_ASSERT(ed.dialog == DLG_MAPPROPS && ed.doc.count == 0 && e->width == 33);
        T_STREQ(ed.status, tz_editions[tz.ed].multiple);
        te.stage++;
        break;
    case 6:
        snprintf(full, sizeof(full), "%u x 32", 32 + tz.clicks);
        if (!TE_Find(full)) break;
        if (tz.clicks < TZ_GROW) TZ_Arrow(0), tz.clicks++;
        else te.stage++;
        break;
    case 7:
        T_ASSERT(TE_Find("56 x 24") && TZ_Square(tz_editions[tz.ed].fresh));
        if (TE_Click(TZ_T("OK-#"))) te.stage++;
        break;
    case 8:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 1 && Ed_Dirty() && e->width == 65 && e->height == 33);
        T_ASSERT(e->center[0] == tz.corner[0] - TZ_GROW * TILE_SIZE && e->center[1] == tz.corner[1]);
        T_ASSERT(w->width == 56 && w->height == 24 && w->margins[0] == 4 && W3_CameraFits(w, e));
        T_ASSERT(TZ_Terrain(TZ_GROW, 0));
        T_ASSERT(W3_PathingFits(e, ed.doc.wpm) && TZ_Cells(TZ_GROW, 0, (uint32_t[]){ 5, 5, 27, 27 }));
        FOR_LOOP(i, 16 * 4) T_EQ(ed.doc.wpm->cells[i * ed.doc.wpm->width + i % 16], W3_PATH_EDGE); /* the new margin */
        T_STREQ(te.update_name, "war3map.w3e");
        T_ASSERT(ed.doc.blight.width == 65 && ed.doc.blight.origin.x == e->center[0]);
        Ed_Undo();
        T_ASSERT(e->width == 33 && e->center[0] == tz.corner[0] && w->width == 24 && !Ed_Dirty());
        T_ASSERT(TZ_SameFiles(tz.files, tz.size));
        T_ASSERT(Ed_SaveAs(tz_editions[tz.ed].undone));
        Ed_Redo();
        T_ASSERT(e->width == 65 && TZ_Terrain(TZ_GROW, 0) && Ed_SaveAs(tz_editions[tz.ed].saved));
        TZ_Saved(tz_editions[tz.ed].saved, 64, 32);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, map_size_arrows_resize_the_map_as_one_edit) {
    FOR_LOOP(e, 2) {
        TE_Begin(TZ_StepGrow);
        Cvar_Set("fs_expansion", tz_editions[e].expansion);
        tz.ed = e;
        TE_RemoveSaved(tz_editions[e].undone), TE_RemoveSaved(tz_editions[e].saved);
        TE_Run(TZ_LAUNCH);
        T_EQ(te.stage, 9u);
        T_ASSERT(TE_SameAs(tz_editions[e].undone, TZ_LAUNCH)); /* undone, the map saves as it was read */
    }
    Cvar_Set("fs_expansion", "0");
}

/* A resize through the dialog's OK, without its arrows. */
static bool TZ_Resize(int32_t const add[4]) {
    edCopies_t work;
    T_ASSERT(Ed_WorkOpen(&work));
    bool const ok = Ed_ResizeOK(&work, add);
    Ed_WorkClose(&work);
    return ok;
}

/* How many records of a layer stand inside the terrain (a region: reach into it). */
static uint32_t TZ_Inside(edLayer_t layer) {
    w3eFile_t const *e = ed.doc.w3e;
    float const x1 = e->center[0] + TILE_SIZE * (float)(e->width - 1), y1 = e->center[1] + TILE_SIZE * (float)(e->height - 1);
    edList_t const *list = Ed_List(layer);
    uint32_t n = 0;
    FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
        float const *p = Ed_Pos(layer, i);
        if (layer == LAYER_REGIONS) n += p[0] < x1 && p[1] < y1 && p[2] > e->center[0] && p[3] > e->center[1];
        else n += p[0] >= e->center[0] && p[1] >= e->center[1] && p[0] <= x1 && p[1] <= y1;
    }
    return n;
}

/* The pathing maps, 8 by 8 tiles: a size World Editor refuses is refused with its message; 12 tiles more at the left
 * and right, 20 at the bottom and 4 at the top make 32 by 32 with every doodad, unit, region and camera where it was,
 * the old map's pathing kept and its shadows as large as the new terrain, the renderer given both; then 16 tiles
 * taken at the left and added at the right take the old map's left half with what stood on it: those placements go,
 * a region across the new edge is cut, the others stay. Each resize is one edit whose Undo restores every file. */
TEST(editor, resize_keeps_world_positions_and_drops_what_leaves_the_map) {
    static edLayer_t const layers[] = { LAYER_DOODADS, LAYER_UNITS, LAYER_REGIONS, LAYER_CAMERAS };
    FOR_LOOP(e, 2) {
        uint32_t count[LAYER_COUNT] = { 0 }, grown_size = 0, total = 0, left = 0;
        float *pos[LAYER_COUNT] = { 0 };
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", tz_editions[e].expansion);
        tz.ed = e;
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(tz_editions[e].map));
        w3eFile_t const *w3e = ed.doc.w3e;
        T_ASSERT(w3e->width == 9 && w3e->height == 9 && ed.doc.shd && ed.doc.repath);
        TZ_Keep();
        FOR_LOOP(l, 4) {
            edList_t const *list = Ed_List(layers[l]);
            size_t const n = layers[l] == LAYER_REGIONS ? 4 : 2;
            T_NOT_NULL(list);
            count[layers[l]] = list ? ARRAY_COUNT(list->recs) : 0, total += count[layers[l]];
            pos[layers[l]] = malloc((count[layers[l]] + 1) * n * sizeof(float));
            FOR_LOOP(i, count[layers[l]]) memcpy(pos[layers[l]] + i * n, Ed_Pos(layers[l], i), n * sizeof(float));
        }
        T_ASSERT(count[LAYER_DOODADS] && count[LAYER_UNITS]);

        /* a map that keeps a file of the terrain's size as read is not resized: the page greys Modify Map Bounds */
        w3MapFile_t *cams = (w3MapFile_t *)W3Map_Find(&ed.doc.map, "war3map.w3c");
        cstring_t why = "";
        T_ASSERT(cams && cams->data && Ed_CanResize(&why));
        if (cams && cams->data) {
            void *read = cams->data;
            cams->data = NULL;
            T_ASSERT(!Ed_CanResize(&why) && strstr(why, "war3map.w3c"));
            T_ASSERT(!TZ_Resize((int32_t[]){ 12, 12, 20, 4 }) && ed.doc.count == 0 && w3e->width == 9);
            cams->data = read;
        }
        T_ASSERT(!TZ_Resize((int32_t[]){ 1, 0, 0, 0 }) && ed.doc.count == 0 && w3e->width == 9);
        T_STREQ(ed.status, tz_editions[e].range);
        T_ASSERT(!TZ_Resize((int32_t[]){ 12, 12, 20, 5 }) && ed.doc.count == 0);
        T_STREQ(ed.status, tz_editions[e].multiple);

        uint32_t const shades = te.shades, updates = te.updates;
        T_ASSERT(TZ_Resize((int32_t[]){ 12, 12, 20, 4 }));
        T_ASSERT(ed.doc.count == 1 && w3e->width == 33 && w3e->height == 33);
        T_ASSERT(w3e->center[0] == tz.corner[0] - 12 * TILE_SIZE && w3e->center[1] == tz.corner[1] - 20 * TILE_SIZE);
        T_ASSERT(TZ_Terrain(12, 20) && W3_CameraFits(ed.doc.w3i, w3e));
        T_ASSERT(W3_PathingFits(w3e, ed.doc.wpm) && TZ_Cells(12, 20, (uint32_t[]){ 4, 3, 5, 4 }));
        T_ASSERT(ed.doc.shd && W3_ShadowsFit(w3e, ARRAY_COUNT(ed.doc.shd->bytes)));
        T_ASSERT(te.updates > updates && te.shades > shades && ARRAY_COUNT(te.shade) == 128u * 128u);
        FOR_LOOP(l, 4) {
            edList_t const *list = Ed_List(layers[l]);
            size_t const n = layers[l] == LAYER_REGIONS ? 4 : 2;
            T_EQ(ARRAY_COUNT(list->recs), count[layers[l]]);
            FOR_LOOP(i, ARRAY_COUNT(list->recs)) T_ASSERT(!memcmp(pos[layers[l]] + i * n, Ed_Pos(layers[l], i), n * sizeof(float)));
            free(pos[layers[l]]);
        }
        uint8_t *grown = TZ_Files(&grown_size);
        Ed_Undo();
        T_ASSERT(w3e->width == 9 && TZ_SameFiles(tz.files, tz.size) && !Ed_Dirty());
        Ed_Redo();
        T_ASSERT(w3e->width == 33 && TZ_SameFiles(grown, grown_size));

        T_ASSERT(TZ_Resize((int32_t[]){ -16, 16, 0, 0 }));
        T_ASSERT(ed.doc.count == 2 && w3e->width == 33 && w3e->center[0] == tz.corner[0] + 4 * TILE_SIZE);
        FOR_LOOP(l, 4) {
            edList_t const *list = Ed_List(layers[l]);
            left += ARRAY_COUNT(list->recs);
            T_EQ(TZ_Inside(layers[l]), ARRAY_COUNT(list->recs)); /* what stays stands on the map */
            FOR_LOOP(i, layers[l] == LAYER_REGIONS ? ARRAY_COUNT(list->recs) : 0) T_ASSERT(Ed_Pos(LAYER_REGIONS, i)[0] >= w3e->center[0]);
        }
        T_ASSERT(left && left < total); /* the old map's left half went, its right half stayed */
        T_ASSERT(ed.sel.index == -1 && W3_PathingFits(w3e, ed.doc.wpm));
        Ed_Undo();
        T_ASSERT(TZ_SameFiles(grown, grown_size));
        Ed_Undo();
        T_ASSERT(TZ_SameFiles(tz.files, tz.size));
        Ed_Redo(), Ed_Redo(); /* a save writes the script and more, so it comes after the comparisons */
        T_ASSERT(Ed_SaveAs(tz_editions[e].saved));
        TZ_Saved(tz_editions[e].saved, 32, 32);
        free(grown);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
    free(tz.files), free(tz.verts), free(tz.cells);
    memset(&tz, 0, sizeof(tz));
}

/* w3_resize.c on its own: terrain doodads move with their vertex and go with one the map loses, the map edge follows
 * the margins, and a resize that leaves no playable tile changes nothing. */
TEST(editor, resize_moves_terrain_doodads_and_marks_the_map_edge) {
    w3eFile_t e = { .version = 11, .width = 5, .height = 4, .center = { -256, -192 } };
    w3iFile_t i = { .margins = { 1, 0, 0, 1 } };
    dooFile_t doo = { 0 };
    w3Resized_t gone;
    char err[160] = "";
    e.verts = calloc(20, sizeof(w3eVertex_t)), ARRAY_COUNT(e.verts) = 20;
    FOR_LOOP(v, 20) e.verts[v].height = (uint16_t)(100 + v);
    doo.specials = calloc(2, sizeof(dooSpecial_t)), ARRAY_COUNT(doo.specials) = 2;
    doo.specials[0] = (dooSpecial_t){ .id = 7, .x = 0, .y = 1 }, doo.specials[1] = (dooSpecial_t){ .id = 8, .x = 3, .y = 2 };
    w3Resize_t const in = { .w3e = &e, .w3i = &i, .doo = &doo, .map = "a test" };
    T_ASSERT(!W3_Resize(&in, (int32_t[]){ -3, 0, 0, 0 }, i.margins, &gone, err, sizeof(err)) && e.width == 5 && err[0]);
    T_ASSERT(W3_Resize(&in, (int32_t[]){ -1, 2, 1, 0 }, (int32_t[]){ 0, 2, 1, 0 }, &gone, err, sizeof(err)));
    T_ASSERT(e.width == 6 && e.height == 5 && e.center[0] == -128 && e.center[1] == -320 && ARRAY_COUNT(e.verts) == 30);
    T_ASSERT(e.verts[1 * 6 + 0].height == 101 && e.verts[4 * 6 + 3].height == 119); /* old (1,0) and (4,3) */
    T_ASSERT(e.verts[0].height == W3_NEW_HEIGHT && e.verts[1 * 6 + 4].cliff == 0xF2);
    T_ASSERT(gone.specials == 1 && ARRAY_COUNT(doo.specials) == 1 && doo.specials[0].id == 8);
    T_ASSERT(doo.specials[0].x == 2 && doo.specials[0].y == 3);
    T_ASSERT(i.margins[1] == 2 && i.width == 3 && i.height == 3 && W3_CameraFits(&i, &e));
    FOR_LOOP(y, 5) FOR_LOOP(x, 6) /* tiles 0 to 4 by 0 to 3: the bottom row and the two right columns are outside */
        T_EQ(!!(e.verts[y * 6 + x].water & W3E_MAP_EDGE), x < 5 && y < 4 && (x >= 3 || y < 1));
    free(e.verts), free(doo.specials);
}
