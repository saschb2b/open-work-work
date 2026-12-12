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

/* The lift ed_gl.c drew the first image of the texture whose name ends in suffix with; -1 when none was drawn. */
static float TC_Lift(cstring_t suffix) {
    FOR_LOOP(i, te.num_images) {
        cstring_t const name = te.images[i].id > 0 ? te.textures[te.images[i].id - 1] : "";
        size_t const n = strlen(name), k = strlen(suffix);
        if (n >= k && !strcmp(name + n - k, suffix)) return te.images[i].lift;
    }
    return -1.0f;
}

/* Images of other textures than World Editor's UI art (the palette's tiles, the minimap) are never lifted. */
static bool TC_GameArtFlat(void) {
    FOR_LOOP(i, te.num_images) {
        cstring_t const name = te.images[i].id > 0 ? te.textures[te.images[i].id - 1] : "";
        if (!strstr(name, "WorldEditUI") && te.images[i].lift != 0.0f) return false;
    }
    return true;
}

/* World Editor drew its toolbar icons dark on a light grey bar: on the dark theme their strokes are lifted (Undo's
 * faded arrows were near black on near black), on the light theme they are drawn as the data has them. */
static void TC_StepIcons(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Find("Light")) break;
        T_ASSERT(Edp_Theme()->icon_lift > 0.0f);
        T_EQ(TC_Lift("Editor-Toolbar-Undo.blp"), Edp_Theme()->icon_lift);
        T_EQ(TC_Lift("Editor-TestMap.blp"), Edp_Theme()->icon_lift);
        T_EQ(TC_Lift("TestRaise-R"), Edp_Theme()->icon_lift); /* the terrain palette's brushes are World Editor's too */
        T_ASSERT(TC_GameArtFlat());
        te.stage += TE_Click("Light");
        break;
    case 1:
        if (Edp_ThemeId() != EDP_THEME_LIGHT || !TE_Find("Dark")) break;
        te.wait = 1, te.stage++;
        break;
    case 2:
        T_EQ(TC_Lift("Editor-Toolbar-Undo.blp"), 0.0f);
        T_ASSERT(TC_GameArtFlat());
        te.stage += TE_Click("Dark");
        break;
    case 3:
        if (Edp_ThemeId() == EDP_THEME_DARK) TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_chrome, dark_theme_lifts_world_editor_icons) {
    TE_Begin(TC_StepIcons);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 4u);
}
