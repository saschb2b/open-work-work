/*
 * test_editor_ai_batch_spawn.c - ed_spawn inside ed_begin (ed_ai.c, ed_batch.c, docs/editor/ai-batch.md), the way the
 * MCP server and tools/oww_editor.py always send a request: the edit waits in the batch, so the last edit Undo would
 * take back is the batch's, not the history's. Before, Ed_UndoCmd read history[done - 1] with the batch open: on a
 * map with no edit yet that was history[-1] (the editor crashed), and on one with edits ed_spawn named the unit of an
 * older edit. The user's chosen palette and brush are theirs again after the request, as Unity's and Unreal's
 * scripting never changes the active tool: before, the next click placed the AI's unit.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_unit.h"

static uint32_t tb_ran, tb_count;
static int32_t tb_tool;

static void TB_Run(cstring_t cmds) {
    char text[256];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tb_done %u\n", cmds, ++tb_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static unitsFile_t const *TB_File(void) { return ed.doc.place[LAYER_UNITS]; }

static void TB_Step(void) {
    if (Cvar_Integer("tb_done", 0) != (int)tb_ran || !ed.doc.open) return;
    edCmd_t const *last = NULL;
    switch (te.stage) {
    case 0: /* the user paints with the terrain palette's first brush; the map has no edit yet */
        T_EQ(ed.doc.done, 0u);
        edd.palette = PALETTE_TERRAIN, ed.brush.tool = tb_tool = 0;
        tb_count = ARRAY_COUNT(TB_File()->units);
        TB_Run("ed_begin\ned_spawn nXcr hostile 256 256");
        break;
    case 1:
        last = Ed_UndoCmd();
        T_ASSERT(Ed_BatchOpen());
        T_EQ(ARRAY_COUNT(TB_File()->units), tb_count + 1);
        T_ASSERT(last && last->layer == LAYER_UNITS && last->index == tb_count);
        T_EQ(edd.palette, PALETTE_TERRAIN);
        T_EQ(ed.brush.tool, tb_tool);
        TB_Run("ed_spawn nXcr hostile -256 256\ned_end");
        break;
    case 2: /* two units, one entry; the user's brush still theirs */
        T_ASSERT(!Ed_BatchOpen());
        T_EQ(ARRAY_COUNT(TB_File()->units), tb_count + 2);
        T_EQ(ed.doc.done, 1u);
        T_EQ(edd.palette, PALETTE_TERRAIN);
        T_EQ(ed.brush.tool, tb_tool);
        TB_Run("ed_undo");
        break;
    case 3: /* the map as opened, so it closes without asking to save */
        T_EQ(ARRAY_COUNT(TB_File()->units), tb_count);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_batch_spawn, spawn_in_a_batch_names_its_unit_and_keeps_the_users_brush) {
    tb_ran = 0;
    TE_Begin(TB_Step);
    Cvar_Set("tb_done", "0");
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 4u);
}
