/*
 * test_editor_ai_cliff_redraw.c - the renderer gets the cliffs an AI edit makes (games/warcraft-3/editor/ed_ai_terrain.c,
 * docs/editor/ai-bridge.md, issue #410). After ed_terrain ... water and ed_terrain ... cliff the stand-in renderer holds
 * the document's war3map.w3e with the new cliff cells in it: the editor hands the whole file, so the faces the live
 * view lacked were the renderer's to draw (the stale segment mask, test_renderer_cliff_rebuild.inc).
 */
#include <stdio.h>
#include <string.h>

#include "games/warcraft-3/common/war3map_vertices.h"
#include "test_editor.h"

static uint32_t tc_ran, tc_updates, tc_cells; /* requests run, renderer updates and cliff cells seen last */

static void TC_Run(cstring_t cmds) {
    char text[256];
    snprintf(text, sizeof(text), "%s\nset tc_done %u\n", cmds, ++tc_ran);
    Cbuf_AddText(text);
    te.stage++;
}

static war3mapVertex_t TC_Vertex(void const *map, uint32_t x, uint32_t y) { (void)map; return Ed_Vertex(x, y); }

/* Cells of the document 1.29.2 draws as a cliff or a ramp, which the renderer bakes from the file it was handed. */
static uint32_t TC_CliffCells(void) {
    w3eGrid_t const g = { NULL, ed.doc.w3e->width, ed.doc.w3e->height, TC_Vertex };
    uint32_t n = 0;
    FOR_LOOP(y, ed.doc.w3e->height - 1) FOR_LOOP(x, ed.doc.w3e->width - 1)
        n += W3E_ClassifyGridCell(&g, (int)x, (int)y).kind != W3E_CELL_GROUND;
    return n;
}

static void TC_Step(void) {
    if (Cvar_Integer("tc_done", 0) != (int)tc_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        tc_updates = te.updates, tc_cells = TC_CliffCells();
        TC_Run("ed_terrain circle 0 0 192 water shallow");
        break;
    case 1:
    case 2:
        T_ASSERT(te.updates > tc_updates);
        T_ASSERT(TE_RendererHasDoc());
        T_ASSERT(TC_CliffCells() > tc_cells); /* the banks' faces, then the plateau's */
        tc_updates = te.updates, tc_cells = TC_CliffCells();
        if (te.stage == 1) TC_Run("ed_terrain circle 640 0 192 cliff 3");
        else TC_Run("ed_undo 2"); /* the map as it opened, so it closes without asking to save */
        break;
    case 3:
        T_ASSERT(TE_RendererHasDoc());
        T_ASSERT(TC_CliffCells() < tc_cells);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_cliff_redraw, the_renderer_gets_the_cliffs_of_an_ai_water_and_cliff_edit) {
    tc_ran = 0;
    TE_Begin(TC_Step);
    Cvar_Set("tc_done", "0");
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 4u);
}
