/*
 * test_editor_chrome.c - the workspace chrome (games/warcraft-3/editor/ed_chrome.c, editor/edp_chrome.c,
 * docs/editor/chrome.md) with test_editor.h's hand: the top bar's theme toggle restyles every docked panel, and the
 * toolbar centres Test Map between World Editor's groups and the dock toggles.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_workspace.h"

/* The window background Nuklear draws panels with, as the frame's style holds it. */
static struct nk_color TC_PanelColor(void) { return ed.nk->style.window.fixed_background.data.color; }

static bool TC_Same(struct nk_color a, struct nk_color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

/* A click on the top bar's "Light" turns the theme light; the next frames draw the panels with the light surface,
 * not with the dark one the bar's own style scope held while the click ran, and "Dark" turns it back. */
static void TC_StepTheme(void) {
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Find("Light")) break;
        T_EQ(Edp_ThemeId(), EDP_THEME_DARK);
        T_ASSERT(TC_Same(TC_PanelColor(), Edp_Theme()->surface));
        te.stage += TE_Click("Light");
        break;
    case 1:
        if (Edp_ThemeId() != EDP_THEME_LIGHT || !TE_Find("Dark")) break;
        te.wait = 1, te.stage++;
        break;
    case 2:
        T_ASSERT(TC_Same(TC_PanelColor(), Edp_Theme()->surface));
        te.stage += TE_Click("Dark");
        break;
    case 3:
        if (Edp_ThemeId() != EDP_THEME_DARK || !TE_Find("Light")) break;
        te.wait = 1, te.stage++;
        break;
    case 4:
        T_ASSERT(TC_Same(TC_PanelColor(), Edp_Theme()->surface));
        /* Test Map's icon stands at the toolbar's middle, right of the modules and left of the dock toggles */
        T_ASSERT(TE_Icon("Editor-TestMap.blp", &x, &y) == 255);
        T_ASSERT(fabsf(x - TE_WINDOW_W / 2.0f) < TE_WINDOW_W / 8.0f);
        T_ASSERT(TE_Find("Console") && x < TE_Find("Console")->rect.x);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_chrome, theme_toggle_restyles_panels_and_test_map_is_centred) {
    TE_Begin(TC_StepTheme);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 5u);
}
