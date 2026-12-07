/*
 * test_editor_water.c - water in the editor's view (games/warcraft-3/editor/ed_view.c, docs/editor.md#water): the view
 * hands the renderer the neutral water tint the client gives a game without CS_SCENE_WATER_COLOR. The terrain shader
 * multiplies water by it, and the zero a view built without it carried drew every water tile with alpha 0: the editor
 * showed the sea floor where the minimap showed water.
 */
#include "test_editor.h"

static void TW_Step(void) {
    if (ed.doc.open && te.renders > 1) TE_Close();
}

TEST(editor, view_draws_water_with_the_neutral_tint) {
    TE_Begin(TW_Step);
    TE_Run(TE_PATHING);
    T_ASSERT(te.renders > 1);
    T_FEQ(te.water.x, 1.0f, 0.0f);
    T_FEQ(te.water.y, 1.0f, 0.0f);
    T_FEQ(te.water.z, 1.0f, 0.0f);
    T_FEQ(te.water.w, 1.0f, 0.0f);
}
