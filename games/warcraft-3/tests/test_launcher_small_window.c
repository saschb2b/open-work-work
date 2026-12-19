/*
 * test_launcher_small_window.c - the launcher's text in a window shorter than its 720-pixel reference layout
 * (client/cl_setup.c, CL_SetupLayout): the page is the reference layout scaled down whole, so its text fits its boxes.
 * The AppImage catalog's test runs on an 800x600 screen, where the window is its 800x450 minimum.
 */

#include "test_launcher.h"

static uint8_t sw_sizes[64]; /* one font per size: the pointer says which size the launcher asked for */

static font_t *SW_LoadFont(cstring_t name, uint32_t size) { return (void)name, (font_t *)&sw_sizes[MIN(size, 63u)]; }
static void SW_SetUIScene(rect_t const *rect) { (void)rect; }

/* As the renderer measures: a line is 2 pixels per font unit, in scene units of one per 2000 baked pixels. R_LoadFont
 * takes any size since the small text tags (it made at least 9), so the least size left is CL_SetupFont's 8. */
static vec2_t SW_GetTextSize(drawText_t const *d) {
    uint32_t const size = (uint32_t)((uint8_t const *)d->font - sw_sizes);
    return (vec2_t){ 0, size * 2.0f / 2000.0f };
}

/* A body line's height as a share of the window, in a window of this height. */
static float SW_LineShare(uint32_t height) {
    look.body = NULL;
    T_ASSERT(CL_SetupLayout((size2_t){ height * 16 / 9, height }));
    return CL_SetupMeasure(look.body, "A", 1.0f) / 0.6f;
}

/* At 800x450 (the window's minimum) a line of text takes the share of the window it takes at 720, as the boxes do.
 * Fonts made for 450 pixels stopped at CL_SetupFont's least size, 8: a line took 1.6 times its
 * share and the chooser's empty state ran over its box and under its buttons. Above 720 it keeps that share too: the
 * body was named 14 reference pixels, which 720 rounds up to 16, so a 1440-pixel window drew it an eighth smaller. */
TEST(launcher, small_window_scales_the_reference_text) {
    refExport_t const saved = re;
    re = (refExport_t){ .LoadFont = SW_LoadFont, .SetUIScene = SW_SetUIScene, .GetTextSize = SW_GetTextSize };
    float const ref = SW_LineShare(720);
    T_FEQ(SW_LineShare(450), ref, 1e-5f);
    T_FEQ(SW_LineShare(1440), ref, 1e-5f); /* 16 reference px * 2 = 16 units, baked as drawn: 32 px */
    re = saved, look.body = NULL, look.font_height = 0;
}
