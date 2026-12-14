/*
 * test_editor_trigger_tip_under_window.c - a module window over the Trigger Editor hides the Trigger Editor's
 * tooltips (#1643). The Trigger Editor (window "triggers") and the module windows (Import Manager, Sound Editor) both
 * take the workspace's centre (Ed_WorkspaceCenterRect); the toolbar buttons once opened their tooltips from the bare
 * rectangle under the pointer, so "Variablenliste-R" showed over the Import Manager's list. The Outliner had the same
 * leak (#1497, test_editor_tip_under_window.c). On Maps\Launch-generated.w3m (Reign of Chaos, the fixture's
 * WESTRING_TOOLBAR_SE_VAR): with the Import Manager over the toolbar the pointer on the Variables button opens no
 * tooltip; once the window is closed the same point opens it again.
 */
#include "test_editor.h"

#define TTU_MAP "Maps\\Launch-generated.w3m" /* the new map of the fixture data with default triggers */
#define TTU_ICON "Test-Variables-R.blp"      /* the toolbar's first button, [WorldEditArt]'s icon in the fixture */
#define TTU_TIP "Variablenliste-R"           /* its tooltip: the fixture's WESTRING_TOOLBAR_SE_VAR */
#define TTU_WINDOW "imports"                 /* the Import Manager's Nuklear window (ed_import.c's ed_imp_id) */

static struct nk_vec2 ttu_at; /* the Variables button's centre */

static void TTU_Step(void) {
    struct nk_window const *win;
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Drawn(TTU_MAP)) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 1:
        if (!TE_Icon(TTU_ICON, &ttu_at.x, &ttu_at.y)) break;
        /* the tooltip opens with nothing over the button (the case below is not passing for want of hovering) */
        TE_Move(ttu_at.x, ttu_at.y), te.wait = 2, te.stage++;
        break;
    case 2:
        T_ASSERT(TE_Find(TTU_TIP) != NULL);
        TE_Key(SDLK_F12, 0), te.stage++;
        break;
    case 3:
        /* the module window lies over the Trigger Editor's toolbar */
        if (!(win = nk_window_find(ed.nk, TTU_WINDOW)) || win->flags & NK_WINDOW_HIDDEN) break;
        T_ASSERT(NK_INBOX(ttu_at.x, ttu_at.y, win->bounds.x, win->bounds.y, win->bounds.w, win->bounds.h));
        TE_Move(ttu_at.x + 1, ttu_at.y), te.wait = 2, te.stage++;
        break;
    case 4:
        /* the pointer is on the module's window: the button under it opens no tooltip */
        T_ASSERT(TE_Find(TTU_TIP) == NULL);
        nk_window_close(ed.nk, TTU_WINDOW), te.wait = 2, te.stage++;
        break;
    case 5:
        if (nk_window_find(ed.nk, TTU_WINDOW) && !(nk_window_find(ed.nk, TTU_WINDOW)->flags & NK_WINDOW_HIDDEN)) break;
        TE_Move(ttu_at.x, ttu_at.y), te.wait = 2, te.stage++;
        break;
    case 6:
        /* the window is gone: the button's tooltip is back */
        if (!TE_Find(TTU_TIP)) break;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, a_module_window_hides_the_trigger_editor_tooltips_under_it) {
    TE_Begin(TTU_Step);
    Cvar_Set("fs_expansion", "0");
    TE_Run(TTU_MAP);
    T_EQ(te.stage, 7u);
}
