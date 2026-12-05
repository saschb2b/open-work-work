/*
 * ed_path.c - war3map.wpm follows the edits (docs/editor.md#pathing). An edit rebuilds the pathing cells it touches from
 * the terrain, the placed doodads and the game's tables (w3_pathing.c) and leaves every other cell as the map holds it:
 * a height stroke the cells around the vertices it changed, a doodad's move, delete or placement the cells under its
 * footprint where it stood and where it stands. The edit keeps those cells before and after, which undo and redo put
 * back. The tables are the edition's in use, read at Ed_Init; their reader also reads the Doodad palette's tables
 * (ed_doodad.c).
 */
#include "ed_local.h"
#include <stdlib.h>

static w3PathTables_t ed_tables;
static bool ed_tables_read; /* every table is there */

static int Ed_PathRead(cstring_t name, void **buf) { return ed.ei.FS_ReadFile(name, buf); }
static void Ed_PathRelease(void *buf) { ed.ei.FS_FreeFile(buf); }

w3PathTables_t *Ed_PathTables(void) { return &ed_tables; }

void Ed_LoadPathing(void) {
    ed_tables = (w3PathTables_t){ .read = Ed_PathRead, .release = Ed_PathRelease };
    ed_tables_read = W3_LoadPathTables(&ed_tables);
}

void Ed_FreePathing(void) {
    W3_FreePathTables(&ed_tables);
    ed_tables_read = false;
}

/* The open map's pathing. war3map.wpm follows the edits when it is decoded and as large as the terrain, the doodads are
 * decoded and the tables are there; otherwise its cells stay as read, and the log says why. */
void Ed_PathOpen(void) {
    edDoc_t *doc = &ed.doc;
    w3MapFile_t const *wpm = W3Map_Find(&doc->map, "war3map.wpm"), *doo = W3Map_Find(&doc->map, "war3map.doo");
    cstring_t why = !wpm ? "it has no war3map.wpm"
                    : !wpm->data ? "its war3map.wpm is kept as read"
                    : !W3_PathingFits(doc->w3e, wpm->data) ? "its war3map.wpm is not as large as its terrain"
                    : doo && !doo->data ? "its war3map.doo is kept as read, so its footprints are not known"
                    : !ed_tables_read ? "the game data lacks a table pathing is built from" : NULL;
    if (why) {
        fprintf(stderr, "editor: %s keeps its pathing as read: %s\n", doc->path, why);
        return;
    }
    doc->pathing = (w3Pathing_t){ .w3e = doc->w3e, .doo = doc->place[LAYER_DOODADS] };
    W3_PathingFor(&ed_tables, &doc->pathing, doc->path);
    doc->repath = true;
}

/* A doodad move, delete or placement: the cells under its footprint where it stood and, moved, where it stands. The
 * record is in its list, at to for a move, or for a placement in the command. Units, and doodads that stamp nothing,
 * leave the pathing as it is. */
void Ed_PathPlace(edCmd_t *cmd) {
    edPathCmd_t *p = &cmd->path;
    if (!ed.doc.repath || cmd->layer != LAYER_DOODADS) return;
    dooDoodad_t const *list = (dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs;
    dooDoodad_t at = cmd->kind == CMD_PLACE ? cmd->rec.doodad : list[cmd->index];
    float const *pos[2] = { cmd->kind == CMD_MOVE ? cmd->from : at.pos, cmd->kind == CMD_MOVE ? cmd->to : NULL };
    FOR_LOOP(i, 2) {
        if (!pos[i]) continue;
        at.pos[0] = pos[i][0], at.pos[1] = pos[i][1];
        p->count += W3_StampRect(&ed.doc.pathing, &at, &p->at[p->count]);
    }
    Ed_PathBegin(cmd);
}

static size_t Ed_PathCells(edPathCmd_t const *p) {
    size_t n = 0;
    FOR_LOOP(i, p->count) n += (size_t)p->at[i].w * p->at[i].h;
    return n;
}

/* Copy p's rectangles between the document and a half of p's cells: 0 before, 1 after. All before-cells are taken at
 * one moment and all after-cells at another, so where two rectangles overlap they agree, in either order. */
static void Ed_PathCopy(edPathCmd_t const *p, uint32_t half, bool keep) {
    wpmFile_t *wpm = ed.doc.wpm;
    uint8_t *c = p->cells + half * Ed_PathCells(p);
    FOR_LOOP(i, p->count) FOR_LOOP(y, (uint32_t)p->at[i].h) {
        uint8_t *row = wpm->cells + (size_t)(p->at[i].y + y) * wpm->width + p->at[i].x;
        keep ? memcpy(c, row, (size_t)p->at[i].w) : memcpy(row, c, (size_t)p->at[i].w);
        c += p->at[i].w;
    }
}

/* Before an edit changes anything: its rectangles, clipped to the map, keep their cells as they are. */
void Ed_PathBegin(edCmd_t *cmd) {
    edPathCmd_t *p = &cmd->path;
    uint32_t n = 0;
    FOR_LOOP(i, ed.doc.repath ? p->count : 0) {
        w3CellRect_t r = p->at[i];
        int32_t const x1 = MIN(r.x + r.w, (int32_t)ed.doc.wpm->width), y1 = MIN(r.y + r.h, (int32_t)ed.doc.wpm->height);
        r.x = MAX(r.x, 0), r.y = MAX(r.y, 0), r.w = x1 - r.x, r.h = y1 - r.y;
        if (r.w > 0 && r.h > 0) p->at[n++] = r;
    }
    p->count = n;
    if (!n) return;
    if (!(p->cells = malloc(2 * Ed_PathCells(p)))) {
        p->count = 0;
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the pathing's undo; war3map.wpm misses this edit");
        return;
    }
    Ed_PathCopy(p, 0, true);
}

/* After the edit: its rectangles rebuilt, and their cells kept as the edit leaves them. */
void Ed_PathEnd(edCmd_t *cmd) {
    edPathCmd_t const *p = &cmd->path;
    FOR_LOOP(i, p->count) W3_BuildPathing(&ed.doc.pathing, ed.doc.wpm, p->at[i]);
    if (p->count) Ed_PathCopy(p, 1, true);
}

void Ed_PathApply(edCmd_t const *cmd, bool forward) {
    if (cmd->path.count) Ed_PathCopy(&cmd->path, forward, false);
}

/* Modify Tileset changed the map's tiles or its tileset: the pathing takes their flags and its water. */
void Ed_PathTiles(void) {
    if (ed.doc.repath) W3_PathingTiles(&ed_tables, &ed.doc.pathing, ed.doc.path);
}

void Ed_PathFree(edCmd_t *cmd) {
    free(cmd->path.cells);
    cmd->path.cells = NULL, cmd->path.count = 0;
}
