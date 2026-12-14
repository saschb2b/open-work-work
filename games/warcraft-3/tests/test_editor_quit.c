/*
 * test_editor_quit.c - quit (games/warcraft-3/editor/ed_control.c, docs/editor/scripted-control.md): the console's
 * quit ends the editor through the host's loop (client/cl_editor.c), as `tools/oww.py shot editor:MAP --do` sends it
 * after a script's last line. Before, the editor had no quit ("Unknown command"), the frame limit ended the run and
 * the tool reported a failure (#1781). With a changed map it ends too, without the save-changes question, as the
 * game's quit ends an unsaved game; closing the window still asks (test_editor_escape.c).
 */
#include "test_editor.h"

static bool tq_change; /* this run changes the map before it quits */

static void TQ_Step(void) {
    if (!ed.doc.open || te.stage) return;
    if (tq_change) Ed_Delete(LAYER_DOODADS, 0);
    T_EQ(Ed_Dirty(), tq_change);
    Cbuf_AddText("quit\n"), te.stage++;
}

TEST(editor, quit_ends_the_editor_with_and_without_changes) {
    FOR_LOOP(i, 2) {
        tq_change = i;
        TE_Begin(TQ_Step);
        TE_Run(TE_PATHING); /* fails when com_frame_limit ended the editor instead */
        T_EQ(te.stage, 1u);
        T_ASSERT(ed.dialog != DLG_DISCARD);
    }
}
