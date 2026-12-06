/*
 * ed_path.c - war3map.wpm and war3map.shd follow the edits (docs/editor.md#pathing, #shadows). An edit rebuilds the
 * pathing cells it touches from the terrain, the placed doodads and the game's tables (w3_pathing.c), and bakes the
 * shadow cells it can change from the terrain, the cliff models and the shadow doodads (w3_shadow.c); every other cell
 * stays as the map holds it. A height stroke rebuilds the pathing around the vertices it changed and the shadows from
 * there along the sun; a doodad's move, delete or placement the pathing under its footprint and the shadows under and
 * along the sun from its model, where it stood and where it stands. The edit keeps those cells before and after, which
 * undo and redo put back, and the renderer redraws the shadows from the cells as they then are. The tables are the
 * edition's in use, read at Ed_Init; the pathing's reader also reads the Doodad palette's tables (ed_doodad.c).
 */
#include "ed_newmap.h"
#include <stdlib.h>

static w3PathTables_t ed_tables;
static bool ed_tables_read; /* every table is there */
static w3ShadowTables_t ed_shades;
static bool ed_shades_read; /* every table and the sun are there */

static int Ed_PathRead(cstring_t name, void **buf) { return ed.ei.FS_ReadFile(name, buf); }
static void Ed_PathRelease(void *buf) { ed.ei.FS_FreeFile(buf); }

w3PathTables_t *Ed_PathTables(void) { return &ed_tables; }

void Ed_LoadPathing(void) {
    ed_tables = (w3PathTables_t){ .read = Ed_PathRead, .release = Ed_PathRelease };
    ed_tables_read = W3_LoadPathTables(&ed_tables);
    ed_shades = (w3ShadowTables_t){ .read = Ed_PathRead, .release = Ed_PathRelease };
    ed_shades_read = W3_LoadShadowTables(&ed_shades);
}

void Ed_PathSets(w3PathTables_t **path, w3ShadowTables_t **shades) {
    *path = ed_tables_read ? &ed_tables : NULL, *shades = ed_shades_read ? &ed_shades : NULL;
}

void Ed_FreePathing(void) {
    W3_FreePathTables(&ed_tables), W3_FreeShadowTables(&ed_shades);
    ed_tables_read = ed_shades_read = false;
}

/* The open map's pathing and shadows. war3map.wpm follows the edits when it is decoded and as large as the terrain, the
 * doodads are decoded and the tables are there; war3map.shd likewise with the shadows' tables and sun. Otherwise its
 * cells stay as read, and the log says why. */
void Ed_PathOpen(void) {
    edDoc_t *doc = &ed.doc;
    w3MapFile_t const *wpm = W3Map_Find(&doc->map, "war3map.wpm"), *doo = W3Map_Find(&doc->map, "war3map.doo");
    w3MapFile_t const *shd = W3Map_Find(&doc->map, "war3map.shd");
    cstring_t const why = !wpm ? "it has no war3map.wpm"
                          : !wpm->data ? "its war3map.wpm is kept as read"
                          : !W3_PathingFits(doc->w3e, wpm->data) ? "its war3map.wpm is not as large as its terrain"
                          : doo && !doo->data ? "its war3map.doo is kept as read, so its footprints are not known"
                          : !ed_tables_read ? "the game data lacks a table pathing is built from" : NULL;
    cstring_t const shy = !shd ? "it has no war3map.shd"
                          : !shd->data ? "its war3map.shd is kept as read"
                          : !W3_ShadowsFit(doc->w3e, ARRAY_COUNT(((blobFile_t const *)shd->data)->bytes))
                              ? "its war3map.shd is not as large as its terrain's pathing"
                          : doo && !doo->data ? "its war3map.doo is kept as read, so its shadow doodads are not known"
                          : !ed_shades_read ? "the game data lacks a table or the sun shadows are baked from" : NULL;
    if (why) fprintf(stderr, "editor: %s keeps its pathing as read: %s\n", doc->path, why);
    if (shy) fprintf(stderr, "editor: %s keeps its shadows as read: %s\n", doc->path, shy);
    if (!why) {
        doc->pathing = (w3Pathing_t){ .w3e = doc->w3e, .doo = doc->place[LAYER_DOODADS] };
        W3_PathingFor(&ed_tables, &doc->pathing, doc->path);
        doc->repath = true;
    }
    if (!shy) {
        doc->shadows = (w3Shadows_t){ .w3e = doc->w3e, .doo = doc->place[LAYER_DOODADS] };
        W3_ShadowsFor(&ed_shades, &doc->shadows, doc->path);
        doc->shd = shd->data;
    }
}

/* A doodad move, delete, placement or properties edit: the pathing under its footprint and the shadows its model
 * casts, where it stood and, moved, where it stands; for a properties edit under the record as it is and as the edit
 * makes it (another facing, scale or variation). The record is in its list, at to for a move, or for a placement in
 * the command, which also holds a properties edit's new record. Units, and doodads that stamp or cast nothing, leave
 * the cells as they are. */
void Ed_PathPlace(edCmd_t *cmd) {
    edPathCmd_t *p = &cmd->path, *s = &cmd->shade;
    if (cmd->layer != LAYER_DOODADS) return;
    dooDoodad_t const *list = (dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs;
    dooDoodad_t at[2] = { cmd->kind == CMD_PLACE ? cmd->rec.doodad : list[cmd->index], cmd->rec.doodad };
    uint32_t const n = cmd->kind == CMD_MOVE || cmd->kind == CMD_MODIFY ? 2 : 1;
    if (cmd->kind == CMD_MOVE) {
        at[1] = at[0];
        memcpy(at[0].pos, cmd->from, sizeof(cmd->from)), memcpy(at[1].pos, cmd->to, sizeof(cmd->to));
    }
    FOR_LOOP(i, n) {
        w3CellRect_t r;
        if (ed.doc.repath) p->count += W3_StampRect(&ed.doc.pathing, &at[i], &p->at[p->count]);
        if (ed.doc.shd && W3_CasterCells(&ed.doc.shadows, &at[i], &r))
            s->at[s->count++] = W3_ShadowsOver(&ed.doc.shadows, r);
    }
    Ed_PathBegin(cmd);
}

static size_t Ed_PathCells(edPathCmd_t const *p) {
    size_t n = 0;
    FOR_LOOP(i, p->count) n += (size_t)p->at[i].w * p->at[i].h;
    return n;
}

/* Copy p's rectangles between a grid of cells width wide and a half of p's cells: 0 before, 1 after. All before-cells
 * are taken at one moment and all after-cells at another, so where two rectangles overlap they agree, in either
 * order. */
static void Ed_PathCopy(edPathCmd_t const *p, uint8_t *grid, uint32_t width, uint32_t half, bool keep) {
    uint8_t *c = p->cells + half * Ed_PathCells(p);
    FOR_LOOP(i, p->count) FOR_LOOP(y, (uint32_t)p->at[i].h) {
        uint8_t *row = grid + (size_t)(p->at[i].y + y) * width + p->at[i].x;
        keep ? memcpy(c, row, (size_t)p->at[i].w) : memcpy(row, c, (size_t)p->at[i].w);
        c += p->at[i].w;
    }
}

/* p's rectangles clipped to a grid of w by h cells, and their cells kept as they are; none without a grid, a file the
 * editor keeps as read. */
static void Ed_PathKeep(edPathCmd_t *p, uint8_t *grid, uint32_t w, uint32_t h, cstring_t file) {
    uint32_t n = 0;
    FOR_LOOP(i, grid ? p->count : 0) {
        w3CellRect_t r = p->at[i];
        int32_t const x1 = MIN(r.x + r.w, (int32_t)w), y1 = MIN(r.y + r.h, (int32_t)h);
        r.x = MAX(r.x, 0), r.y = MAX(r.y, 0), r.w = x1 - r.x, r.h = y1 - r.y;
        if (r.w > 0 && r.h > 0) p->at[n++] = r;
    }
    p->count = n;
    if (!n) return;
    if (!(p->cells = malloc(2 * Ed_PathCells(p)))) {
        p->count = 0;
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the undo of %s; it misses this edit", file);
        return;
    }
    Ed_PathCopy(p, grid, w, 0, true);
}

/* The shadows' cells: one per pathing cell. */
static uint32_t Ed_ShadeWidth(void) { return (ed.doc.w3e->width - 1) * W3_PATH_SCALE; }
static uint32_t Ed_ShadeHeight(void) { return (ed.doc.w3e->height - 1) * W3_PATH_SCALE; }

/* Before an edit changes anything: its rectangles, clipped to the map, keep their cells as they are. A terrain edit's
 * shadows are those its vertices can change, or the whole map's when it changes the tile lists (a cliff type's models
 * change everywhere it stands). */
void Ed_PathBegin(edCmd_t *cmd) {
    edTerrainCmd_t const *t = &cmd->rec.terrain;
    wpmFile_t *wpm = ed.doc.repath ? ed.doc.wpm : NULL;
    uint8_t *shd = ed.doc.shd ? ed.doc.shd->bytes : NULL;
    w3CellRect_t const all = { 0, 0, shd ? (int32_t)Ed_ShadeWidth() : 0, shd ? (int32_t)Ed_ShadeHeight() : 0 };
    if (shd && cmd->kind >= CMD_TERRAIN && !cmd->shade.count && (t->sets || t->w))
        cmd->shade = (edPathCmd_t){ .at = { t->sets ? all : W3_VertexShadows(&ed.doc.shadows, t->x, t->y, t->w, t->h) },
                                    .count = 1 };
    Ed_PathKeep(&cmd->path, wpm ? wpm->cells : NULL, wpm ? wpm->width : 0, wpm ? wpm->height : 0, "war3map.wpm");
    Ed_PathKeep(&cmd->shade, shd, (uint32_t)all.w, (uint32_t)all.h, "war3map.shd");
}

/* The renderer's shadows from war3map.shd's cells as they are; it logs a size it cannot take. */
static void Ed_ShadeRedraw(void) {
    ed.re->UpdateMapFile("war3map.shd", ed.doc.shd->bytes, ARRAY_COUNT(ed.doc.shd->bytes));
}

/* After the edit: its rectangles rebuilt, and their cells kept as the edit leaves them. */
void Ed_PathEnd(edCmd_t *cmd) {
    edPathCmd_t const *p = &cmd->path, *s = &cmd->shade;
    FOR_LOOP(i, p->count) W3_BuildPathing(&ed.doc.pathing, ed.doc.wpm, p->at[i]);
    if (p->count) Ed_PathCopy(p, ed.doc.wpm->cells, ed.doc.wpm->width, 1, true);
    FOR_LOOP(i, s->count) W3_BuildShadows(&ed.doc.shadows, ed.doc.shd->bytes, s->at[i]);
    if (!s->count) return;
    Ed_PathCopy(s, ed.doc.shd->bytes, Ed_ShadeWidth(), 1, true);
    Ed_ShadeRedraw();
}

void Ed_PathApply(edCmd_t const *cmd, bool forward) {
    if (cmd->path.count) Ed_PathCopy(&cmd->path, ed.doc.wpm->cells, ed.doc.wpm->width, forward, false);
    if (!cmd->shade.count) return;
    Ed_PathCopy(&cmd->shade, ed.doc.shd->bytes, Ed_ShadeWidth(), forward, false);
    Ed_ShadeRedraw();
}

/* Modify Tileset changed the map's tiles or its tileset: the pathing takes their flags and its water. */
void Ed_PathTiles(void) {
    if (ed.doc.repath) W3_PathingTiles(&ed_tables, &ed.doc.pathing, ed.doc.path);
}

void Ed_PathFree(edCmd_t *cmd) {
    free(cmd->path.cells), free(cmd->shade.cells);
    cmd->path.cells = cmd->shade.cells = NULL, cmd->path.count = cmd->shade.count = 0;
}
