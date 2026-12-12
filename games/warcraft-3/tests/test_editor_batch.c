/*
 * test_editor_batch.c - ed_begin and ed_end (games/warcraft-3/editor/ed_batch.c, docs/editor/ai-batch.md): the edits
 * between them are one entry of the history. The commands run from the command buffer in the host's real loop, as a
 * bridge request's lines do; the step reads the document. Before the batch a request of 300 trees was 300 entries:
 * it pushed the edits before it out of the 256 the history holds, and Ctrl+Z took back one tree.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_group.h"

#define TB_TREES 300  // doodads one batch places: more than ED_MAX_HISTORY, so a batch that leaked would show
#define TB_SCRIPT (TB_TREES * 40 + 512) // bytes; the commands of the big batch, about 32 a tree

static struct { cstring_t expansion, map, doodad; } const tb_editions[] = {
    { "0", TE_PATHING, "XNon" },
    { "1", TE_PATHING_TFT, "XNon" },
};

static uint32_t tb_edition, tb_ran, tb_doodads, tb_done;
static uint8_t *tb_ground; /* the terrain before the first batch */

static uint32_t TB_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* Commands into the buffer, and a cvar set after them: they all ran when tb_done has the count. */
static void TB_Run(cstring_t cmds) {
    static char text[TB_SCRIPT + 32]; /* the script and its sentinel line */
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tb_done %u\n", cmds, ++tb_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static void TB_Step(void) {
    char cmds[TB_SCRIPT];
    cstring_t const id = tb_editions[tb_edition].doodad;
    if (Cvar_Integer("tb_done", 0) != (int)tb_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0: /* a placement, a terrain edit and two more placements, one batch */
        tb_doodads = TB_Doodads(), tb_done = ed.doc.done, tb_ground = TE_Copy();
        snprintf(cmds, sizeof(cmds), "ed_begin\ned_doodad %s 128 128\ned_terrain circle 0 0 192 raise 64\n"
                 "ed_doodad %s -128 128\ned_doodad %s 128 -128\ned_end", id, id, id);
        TB_Run(cmds);
        break;
    case 1:
        T_EQ(TB_Doodads(), tb_doodads + 3);
        T_EQ(ed.doc.done, tb_done + 1);
        T_EQ(ed.doc.history[ed.doc.done - 1].kind, CMD_GROUP);
        T_EQ(ARRAY_COUNT(ed.doc.history[ed.doc.done - 1].rec.group->cmds), 4u);
        T_ASSERT(TE_Changed(tb_ground) > 0);
        T_ASSERT(Ed_Dirty());
        TB_Run("ed_undo");
        break;
    case 2: /* one undo takes back all four, the terrain too; one redo puts them back */
        T_EQ(TB_Doodads(), tb_doodads);
        T_EQ(ed.doc.done, tb_done);
        T_EQ(TE_Changed(tb_ground), 0u);
        T_EQ(ed.sel.index, -1); /* a terrain edit read as a delete had selected a doodad */
        TB_Run("ed_redo");
        break;
    case 3: {
        T_EQ(TB_Doodads(), tb_doodads + 3);
        T_ASSERT(TE_Changed(tb_ground) > 0);
        size_t n = (size_t)snprintf(cmds, sizeof(cmds), "ed_begin\ned_begin\n");
        FOR_LOOP(i, TB_TREES) n += (size_t)snprintf(cmds + n, sizeof(cmds) - n, "ed_doodad %s %d %d\n", id, -384 + (int)(i % 12) * 64, -384 + (int)(i / 12 % 12) * 64);
        snprintf(cmds + n, sizeof(cmds) - n, "ed_end\ned_end");
        TB_Run(cmds);
        break;
    }
    case 4: /* 300 trees, nested once: one entry, and the batch before it still in the history */
        T_EQ(TB_Doodads(), tb_doodads + 3 + TB_TREES);
        T_EQ(ed.doc.done, tb_done + 2);
        T_EQ(ed.doc.history[tb_done].kind, CMD_GROUP);
        TB_Run("ed_undo 2");
        break;
    case 5:
        T_EQ(TB_Doodads(), tb_doodads);
        T_EQ(TE_Changed(tb_ground), 0u);
        /* a batch nobody ended: undo ends it first, then takes it back whole */
        snprintf(cmds, sizeof(cmds), "ed_begin\ned_doodad %s 0 256\ned_doodad %s 256 0\ned_undo", id, id);
        TB_Run(cmds);
        break;
    case 6:
        T_EQ(TB_Doodads(), tb_doodads);
        T_ASSERT(Ed_CanRedo());
        T_ASSERT(!Ed_BatchOpen());
        TB_Run("ed_end"); /* nothing open: says so, changes nothing */
        break;
    case 7:
        T_EQ(TB_Doodads(), tb_doodads);
        free(tb_ground), tb_ground = NULL;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_batch, edits_between_ed_begin_and_ed_end_undo_as_one) {
    FOR_LOOP(e, sizeof(tb_editions) / sizeof(*tb_editions)) {
        tb_edition = e, tb_ran = 0;
        TE_Begin(TB_Step);
        Cvar_Set("fs_expansion", tb_editions[e].expansion);
        Cvar_Set("tb_done", "0");
        TE_Run(tb_editions[e].map);
        T_EQ(te.stage, 8u);
    }
    Cvar_Set("fs_expansion", "0");
}
