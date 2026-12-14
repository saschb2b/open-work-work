/* Wide glyphs step by their advance (#1429). A Chinese, Japanese or Korean font sets each wide character on a whole
 * em, ink and the gap around it; stepped by its ink box like Latin (docs/text-glyph-spacing.md), Chinese ran together
 * and the full-width comma and full stop took 2 or 3 pixels. The font's one glyph is a box from x 50 to 450 of 1000
 * units that advances 1000. */
#include "tests/test_font_build.h"
#include "common/ui_constants.h"

#define FWD_UNIT (FB_SIZE / 1000.0f / UI_FONT_COORD_SCALE) // UI units per font unit at FB_SIZE
#define FWD_EPS FWD_UNIT // UI units; one font unit

extern rect_t font_test_scene, font_test_quads[64];
extern uint32_t font_test_quad_count;

static fbFont_t fwd_fonts[] = {
    { "wide-box.ttf", { 'A', 0x4E2D, 0xFF0C }, 1000, 800 }, /* A, 中 and the full-width comma */
};

static float fwd_width(cstring_t text) {
    fb_use_fonts(fwd_fonts, 1);
    R_SetFontFallbacks(NULL, 0);
    return fb_width("wide-box.ttf", text);
}

TEST(renderer_font_wide, a_wide_glyph_steps_by_its_advance_and_latin_by_its_ink) {
    T_FEQ(fwd_width("A"), 400 * FWD_UNIT, FWD_EPS);
    T_FEQ(fwd_width("\xe4\xb8\xad"), 1000 * FWD_UNIT, FWD_EPS); /* 中 */
    T_FEQ(fwd_width("\xef\xbc\x8c"), 1000 * FWD_UNIT, FWD_EPS); /* ， */
}

TEST(renderer_font_wide, on_a_screen_a_wide_glyph_steps_whole_pixels_and_draws_at_its_bearing) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    float const pixel = 0.8f / 1100; /* UI units; one pixel of an 1100-pixel-wide screen showing the 0.8-wide UI */

    tr.drawableSize = (size2_t){ 1100, 825 };
    font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    /* The 22 px em: the advance is 22 pixels, and the ink starts 1.1 pixels in, on the bitmap's pixel 1. */
    T_FEQ(fwd_width("\xe4\xb8\xad\xe4\xb8\xad"), 2 * 22 * pixel, FWD_EPS);
    font_test_quad_count = 0;
    R_DrawText(&MAKE(drawText_t, .font = R_LoadFont("wide-box.ttf", FB_SIZE), .text = "\xe4\xb8\xad\xe4\xb8\xad",
                     .rect = { 0.0f, 0.0f, 1.0f, 1.0f }, .color = COLOR32_WHITE, .halign = FONT_JUSTIFYLEFT,
                     .valign = FONT_JUSTIFYTOP));
    T_EQ(font_test_quad_count, 2);
    T_FEQ(font_test_quads[0].x, 1 * pixel, FWD_EPS);
    T_FEQ(font_test_quads[1].x - font_test_quads[0].x, 22 * pixel, FWD_EPS);
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
}
