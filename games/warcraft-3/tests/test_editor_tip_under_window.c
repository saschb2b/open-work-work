/*
 * test_editor_tip_under_window.c - a docked module window hides the tooltips of the panels under it (#1497). A module
 * window (Import Manager, Sound Editor) takes the workspace's whole centre band (Ed_WorkspaceCenterRect), so it lies
 * over the Outliner; the Outliner's owner badge once opened its tooltip ("Neutral Passive", "Spieler 1-R") from the
 * bare rectangle under the pointer, and the box showed over the module's list. On the pathing map (Reign of Chaos,
 * player 0's badge "S1", named "Spieler 1-R" by the fixture's strings): with the Import Manager over the badge the
 * pointer there opens no tooltip; once the window is closed the same point opens it again.
 */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TTW_BADGE "S1"           // player 0's owner badge in the Outliner (test_editor_outliner_rows.c)
#define TTW_OWNER "Spieler 1-R"  // its tooltip: the fixture's name of player 0
#define TTW_WINDOW "imports"     // the Import Manager's Nuklear window (ed_import.c's ed_imp_id)

static struct nk_vec2 ttw_at; /* the badge's centre */

static void TTW_Step(void) {
    teText_t const *t;
    struct nk_window const *win;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_OutlinerSetFilter(LAYER_UNITS);
        Edp_PanelActivate(Ed_WorkspaceDock(), "wc3.palette");
        te.stage++;
        break;
    case 1:
        if (!(t = TE_Find(TTW_BADGE))) break;
        ttw_at = nk_vec2(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2);
        TE_Key(SDLK_F12, 0), te.stage++;
        break;
    case 2:
        /* the module window is docked over the Outliner's badge */
        if (!(win = nk_window_find(ed.nk, TTW_WINDOW))) break;
        T_ASSERT(NK_INBOX(ttw_at.x, ttw_at.y, win->bounds.x, win->bounds.y, win->bounds.w, win->bounds.h));
        TE_Move(ttw_at.x, ttw_at.y), te.wait = 2, te.stage++;
        break;
    case 3:
        /* the pointer is on the module's window: the badge under it opens no tooltip */
        T_ASSERT(TE_Find(TTW_OWNER) == NULL);
        nk_window_close(ed.nk, TTW_WINDOW), te.wait = 2, te.stage++;
        break;
    case 4:
        if (nk_window_find(ed.nk, TTW_WINDOW) && !(nk_window_find(ed.nk, TTW_WINDOW)->flags & NK_WINDOW_HIDDEN)) break;
        TE_Move(ttw_at.x + 1, ttw_at.y), te.wait = 2, te.stage++;
        break;
    case 5:
        /* the window is gone: the badge's tooltip is back */
        if (!TE_Find(TTW_OWNER)) break;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, a_module_window_hides_the_outliner_tooltip_under_it) {
    TE_Begin(TTW_Step);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 6u);
}
