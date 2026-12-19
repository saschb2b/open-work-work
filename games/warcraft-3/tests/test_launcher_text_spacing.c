/*
 * test_launcher_text_spacing.c - the launcher's text keeps its font's own spacing (client/cl_setup.c, #2958). It is the
 * launcher's interface, not a game text: 1.29.2's ink-box steps ran Noto Sans's "ll", "il" and "ni" together. What is
 * measured must step as what is drawn, or a label outgrows the pill made for it, and in the same scene, or the renderer
 * bakes the glyphs for both sizes in every frame.
 */

#include "test_launcher.h"

static struct {
    uint32_t drawn, measured;
    uint32_t plain;   /* texts without DRAW_OWN_SPACING */
    uint32_t outside; /* texts in another scene than the launcher's text scene */
    float scene_h;
} lts;

static void LTS_SetUIScene(rect_t const *rect) { lts.scene_h = rect->h; }
static void LTS_Check(drawText_t const *d) {
    lts.plain += !(d->flags & DRAW_OWN_SPACING);
    lts.outside += lts.scene_h != 0.6f * look.k;
}
static vec2_t LTS_GetTextSize(drawText_t const *d) { return lts.measured++, LTS_Check(d), (vec2_t){ 0.1f, 0.01f }; }
static void LTS_DrawText(drawText_t const *d) { lts.drawn++, LTS_Check(d); }

TEST(launcher, text_is_drawn_and_measured_with_its_fonts_own_spacing) {
    refExport_t const saved = re;
    float const k = look.k;
    font_t const *font = (font_t const *)&lts;
    char out[64];
    memset(&lts, 0, sizeof(lts));
    re = (refExport_t){ .SetUIScene = LTS_SetUIScene, .GetTextSize = LTS_GetTextSize, .DrawText = LTS_DrawText };
    look.k = 0.75f;
    CL_SceneFDF();
    CL_SetupText(&(setupText_t){ font, "buildings", 0, 0, 1, { 255, 255, 255, 255 }, FONT_JUSTIFYLEFT, true });
    T_EQ(lts.drawn, 1);
    T_EQ(lts.measured, 1);
    CL_SetupMeasure(font, "buildings", 1);
    T_EQ(lts.measured, 2);
    T_FEQ(CL_SetupWidth(font, "buildings"), 0.1f / 0.75f, 1e-5f);
    T_EQ(lts.measured, 3);
    CL_SetupFit(font, "/home/player/Warcraft III", 1, out, sizeof(out));
    T_ASSERT(lts.measured > 3);
    T_EQ(lts.plain, 0);
    T_EQ(lts.outside, 0);
    T_FEQ(lts.scene_h, 0.6f, 1e-5f); /* the shapes' scene is back for the next shape */
    re = saved, look.k = k;
}
