/*
 * test_editor_platform_gui.c - end-to-end GUI integration tests for the modernized WC3 editor platform:
 * Obsidian Dark / Studio Light theme toggle, Ctrl+K Command Palette, Workspace Presets, Scene Outliner,
 * Live Selection Inspector and Multi-Tab map switching.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_workspace.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_tabs.h"
#include "games/warcraft-3/editor/ed_console.h"

/* Drives theme switching, Ctrl+K Command Palette, Outliner, Inspector and Workspace Presets through CL_EditorRun. */
static void TP_StepWorkspace(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(Edp_ThemeId(), EDP_THEME_DARK);
        T_ASSERT(Ed_WorkspaceDock()->left_open && Ed_WorkspaceDock()->right_open);
        T_ASSERT(TE_Find("Outliner") != NULL);
        T_ASSERT(TE_Find("Inspector") != NULL);
        T_ASSERT(TE_Find("Terrain") != NULL);
        /* Open Command Palette with Ctrl+K. */
        TE_Key(SDLK_k, KMOD_LCTRL);
        te.stage++;
        break;
    case 1:
        if (!Edp_PaletteIsOpen()) break;
        TE_Type("focus selection");
        te.stage++;
        break;
    case 2:
        TE_Key(SDLK_RETURN, 0);
        te.stage++;
        break;
    case 3:
        if (Edp_PaletteIsOpen()) break;
        /* Command Palette activated the Selection Inspector in the Right Dock. */
        T_ASSERT(Edp_PanelIsActive(Ed_WorkspaceDock(), "wc3.inspector"));
        /* Toggle theme to Light and verify token update. */
        Ed_WorkspaceToggleTheme();
        T_EQ(Edp_ThemeId(), EDP_THEME_LIGHT);
        Ed_WorkspaceToggleTheme();
        T_EQ(Edp_ThemeId(), EDP_THEME_DARK);
        /* Switch workspace preset to Triggers (opens Console drawer) then back to Terrain. */
        Ed_WorkspaceApplyPreset(EDP_WS_TRIGGERS);
        T_ASSERT(Ed_WorkspaceDock()->bottom_open);
        Ed_WorkspaceApplyPreset(EDP_WS_TERRAIN);
        T_ASSERT(Ed_WorkspaceDock()->left_open && Ed_WorkspaceDock()->right_open && !Ed_WorkspaceDock()->bottom_open);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_platform, modern_workspace_command_palette_theme_and_presets) {
    TE_Begin(TP_StepWorkspace);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 4u);
}

/* Opens two maps in separate tabs, edits one, switches back and forth, and verifies independent dirty/undo state. */
static void TP_StepMultiTab(void) {
    static uint32_t tab_a, tab_b;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(Ed_TabsCount(), 1u);
        tab_a = Ed_TabsActiveId();
        Ed_Delete(LAYER_DOODADS, 0);
        T_ASSERT(Ed_Dirty() && Ed_CanUndo());
        /* Open a second map in a new tab without losing tab A's unsaved edit. */
        T_ASSERT(Ed_TabsOpenNew(TE_PATHING));
        T_EQ(Ed_TabsCount(), 2u);
        tab_b = Ed_TabsActiveId();
        T_ASSERT(tab_b != tab_a && !Ed_Dirty());
        /* Switch back to tab A and verify its edit and undo stack are intact. */
        T_ASSERT(Ed_TabsSwitch(tab_a));
        T_ASSERT(Ed_Dirty() && Ed_CanUndo());
        Ed_Undo();
        T_ASSERT(!Ed_Dirty());
        /* Close tab A and verify tab B becomes active cleanly. */
        Ed_TabsCloseActive();
        T_EQ(Ed_TabsCount(), 1u);
        T_EQ(Ed_TabsActiveId(), tab_b);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_platform, multi_tab_maps_keep_independent_documents_and_undo_stacks) {
    TE_Begin(TP_StepMultiTab);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 1u);
}
