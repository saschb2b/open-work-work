/*
 * test_editor_stroke.c - what a terrain edit hands the renderer (games/warcraft-3/editor/ed_terrain.c,
 * docs/editor/terrain.md, "The renderer"): the file and the rectangle of vertices that can have changed
 * (refExport_t's UpdateMapFilePart), so a brush stroke on a large map costs what it touches. The stand-in renderer
 * keeps each part's rectangle and counts every vertex whose bytes changed outside it; test_editor.h's hand does the
 * rest. On the pathing fixture's 9 by 9 vertices (test_editor_cliff.c describes them).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

/* The stand-in renderer's UpdateMapFilePart: the rectangle is kept, a vertex that differs from the file it had but
 * lies outside the rectangle (or a byte of the file's head) is a stray, and the file is taken as UpdateMapFile's. */
bool TE_UpdateMapFilePart(cstring_t name, mapFilePart_t const *part) {
    uint8_t const *data = part->data;
    uint32_t const head = part->size - (uint32_t)Ed_VertBytes(), sz = Ed_VertSize(), w = ed.doc.w3e->width;
    FOR_LOOP(i, te.update && ARRAY_COUNT(te.update) == part->size ? part->size : 0) {
        uint32_t const v = i < head ? 0 : (i - head) / sz, x = v % w, y = v / w;
        if (te.update[i] == data[i]) continue;
        if (i < head || x < part->x || x >= part->x + part->w || y < part->y || y >= part->y + part->h) te.strays++;
    }
    te.part = *part, te.part.data = NULL, te.parts++;
    return ed.re->UpdateMapFile(name, part->data, part->size);
}

/* The stand-in renderer registers a map: the terrain file kept from an edit of the last one is not this map's, and
 * a part of this one is not compared with it (a test that opens the same fixture twice counted strays so). */
void TE_ForgetUpdate(void) { free(te.update), te.update = NULL, ARRAY_COUNT(te.update) = 0; }

/* True when the last part named the rectangle of a brush n vertices across at vertex (vx, vy), with reach more
 * vertices around it, cut to the map: as Ed_Footprint centres a brush, an even one on the cell north-east of it. */
static bool TS_Part(uint32_t n, uint32_t reach, uint32_t vx, uint32_t vy) {
    int32_t const w = (int32_t)ed.doc.w3e->width, h = (int32_t)ed.doc.w3e->height, r = (int32_t)reach;
    int32_t const fx = (int32_t)lroundf(vx - (n - 1) * 0.5f), fy = (int32_t)lroundf(vy - (n - 1) * 0.5f);
    int32_t const x0 = MAX(0, fx - r), y0 = MAX(0, fy - r), x1 = MIN(fx + (int32_t)n + r, w), y1 = MIN(fy + (int32_t)n + r, h);
    return te.part.x == (uint32_t)x0 && te.part.y == (uint32_t)y0 && te.part.w == (uint32_t)(x1 - x0) &&
           te.part.h == (uint32_t)(y1 - y0);
}

/* Blight cells of the document's mask within reach vertices of vertex (vx, vy). */
static uint32_t TS_Blight(uint32_t vx, uint32_t vy, uint32_t reach) {
    terrainMask_t const *m = &ed.doc.blight;
    uint32_t count = 0;
    FOR_LOOP(y, m->height) FOR_LOOP(x, m->width)
        if (abs((int32_t)x - (int32_t)vx) <= (int32_t)reach && abs((int32_t)y - (int32_t)vy) <= (int32_t)reach)
            count += m->cells[y * m->width + x] != 0;
    return count;
}

/* Every application of a brush, and an undo or a redo, hands the renderer the file with the rectangle that can have
 * changed and nothing changed outside it: a height or texture brush its footprint, Ramp the vertices beside it, a
 * cliff brush the layers it settles around it. An application that changes nothing hands nothing. The blight mask
 * gets a new generation (the renderer builds its blight again) only where blight lies or went, not for every edit. A
 * whole file is still handed where no rectangle is known. */
TEST(editor, a_brush_stroke_hands_the_renderer_only_its_rectangle) {
    static cstring_t const editions[] = { "0", "1" };
    FOR_LOOP(e, 2) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", editions[e]);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(TE_PATHING));
        Ed_Redraw(); /* the whole file, as Modify Tileset hands it: the stand-in compares each part with what it has */
        T_ASSERT(te.updates == 1 && te.parts == 0 && TE_RendererHasDoc());

        /* a height brush: its footprint, at the press and at each tick; letting go hands nothing more */
        uint32_t const n = (uint32_t)ed.pal[PAL_SIZE_SQUARE].rows[1].value, gen = ed.doc.blight.generation;
        T_ASSERT(n > 1 && n < 5 && !TS_Blight(7, 7, 3)); /* 3 or 4, by the edition: vertices 6 to 8, no blight near */
        ed.brush.tool = BRUSH_RAISE, ed.brush.shape = 1, ed.brush.size = 1;
        T_ASSERT(Ed_BrushBegin(TE_V(7), TE_V(7)));
        ed.drag = DRAG_BRUSH; /* as the viewport sets it on the press */
        T_ASSERT(te.parts == 1 && te.updates == 2 && TS_Part(n, 0, 7, 7) && te.part.w <= n && TE_RendererHasDoc());
        ed.time += ED_BRUSH_TICK;
        Ed_BrushFrame();
        T_ASSERT(te.parts == 2 && TS_Part(n, 0, 7, 7) && TE_RendererHasDoc());
        Ed_EndDrag();
        T_ASSERT(te.parts == 2 && te.updates == 3);
        T_EQ(ed.doc.blight.generation, gen); /* no blight under the brush: the renderer's blight stays as built */

        /* undo and redo: the edit's rectangle */
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_TERRAIN);
        edTerrainCmd_t const t = cmd ? cmd->rec.terrain : (edTerrainCmd_t){ 0 };
        Ed_Undo();
        T_ASSERT(te.parts == 3 && te.part.x == t.x && te.part.y == t.y && te.part.w == t.w && te.part.h == t.h);
        T_ASSERT(TE_RendererHasDoc());
        Ed_Redo();
        T_ASSERT(te.parts == 4 && te.part.x == t.x && te.part.w == t.w && TE_RendererHasDoc());
        T_EQ(ed.doc.blight.generation, gen);

        /* a texture brush: one vertex at the press and one where the pointer goes; the same again hands nothing */
        ed.brush.tool = BRUSH_TILE, ed.brush.ground = 1, ed.brush.shape = 0, ed.brush.size = 0;
        T_EQ(ed.pal[PAL_SIZE_CIRCLE].rows[0].value, 1u);
        T_ASSERT(Ed_BrushBegin(TE_V(6), TE_V(2)));
        ed.drag = DRAG_BRUSH;
        T_ASSERT(te.parts == 5 && TS_Part(1, 0, 6, 2));
        Ed_BrushMove(TE_V(7), TE_V(2));
        T_ASSERT(te.parts == 6 && TS_Part(1, 0, 7, 2) && TE_RendererHasDoc());
        Ed_BrushMove(TE_V(7), TE_V(2));
        T_EQ(te.parts, 6u);
        Ed_EndDrag();

        /* blight under or beside the brush: a new generation, painted or not (a cliff's tiles keep blight off) */
        T_ASSERT(ed.doc.blight.cells[3 * 9 + 3]);
        ed.brush.tool = BRUSH_RAISE;
        T_ASSERT(Ed_BrushBegin(TE_V(4), TE_V(4))); /* one vertex, the blight at (3, 3) beside it */
        ed.drag = DRAG_BRUSH;
        T_ASSERT(te.parts == 7 && TS_Part(1, 0, 4, 4) && ed.doc.blight.generation == gen + 1);
        Ed_EndDrag();
        ed.brush.tool = BRUSH_BLIGHT;
        T_ASSERT(!TS_Blight(8, 8, 2) && Ed_BrushBegin(TE_V(8), TE_V(8)));
        ed.drag = DRAG_BRUSH;
        T_ASSERT(te.parts == 8 && ed.doc.blight.cells[8 * 9 + 8] && ed.doc.blight.generation == gen + 2);
        Ed_EndDrag();

        /* a cliff brush: the vertices its layers settle over; Ramp: the vertices beside its foot */
        uint32_t const reach = (ED_MAX_LAYER + ED_LAYER_SPAN - 1) / ED_LAYER_SPAN;
        ed.brush.tool = BRUSH_INC_ONE;
        T_ASSERT(Ed_BrushBegin(TE_V(4), TE_V(1)));
        ed.drag = DRAG_BRUSH;
        T_ASSERT(te.parts == 9 && TS_Part(1, reach, 4, 1) && TE_RendererHasDoc());
        Ed_EndDrag();
        ed.brush.tool = BRUSH_RAMP;
        T_ASSERT(Ed_BrushBegin(TE_V(3), TE_V(1))); /* the foot west of the vertex raised */
        ed.drag = DRAG_BRUSH;
        T_ASSERT(te.parts == 10 && TS_Part(1, 1, 3, 1) && Ed_Vertex(2, 1).ramp && Ed_Vertex(4, 1).ramp);
        T_ASSERT(TE_RendererHasDoc());
        Ed_EndDrag();
        T_ASSERT(Ed_BrushBegin(TE_V(7), TE_V(3))); /* no cliff there: nothing changes, nothing is handed */
        ed.drag = DRAG_BRUSH;
        Ed_EndDrag();
        T_EQ(te.parts, 10u);

        T_EQ(te.strays, 0u);
        Ed_Redraw();
        T_ASSERT(te.parts == 10 && te.updates == 12 && TE_RendererHasDoc());
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
