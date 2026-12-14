/*
 * test_editor_ws_terrain.c - the Terrain workspace (games/warcraft-3/editor/ed_workspace.c,
 * docs/editor/platform.md): choosing it shows the map, so the Import Manager's and the Sound Editor's windows that
 * covered it close, as the Object Editor's already did.
 */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_workspace.h"

static void TW_Step(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_F12, 0), te.stage++; break;
    case 1: if (TE_Find("Import-Verwalter-R")) TE_Key(SDLK_F5, 0), te.stage++; break;
    case 2:
        if (!TE_Find("Klang-Editor-R")) break;
        Ed_WorkspaceApplyPreset(EDP_WS_TERRAIN);
        te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(!TE_Find("Klang-Editor-R") && !TE_Find("Import-Verwalter-R"));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ws_terrain, the_terrain_workspace_closes_the_import_manager_and_sound_editor) {
    TE_Begin(TW_Step);
    TE_Run("Maps\\Launch-generated.w3m");
    T_EQ(te.stage, 4u);
}
