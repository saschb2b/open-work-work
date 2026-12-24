/* Where a line in the middle of its box stands on a screen (#2987, docs/text-line-breaking.md#in-the-middle-of-a-box):
 * 1.29.2 centres a box one em tall and puts the baseline on a whole pixel of that em, at the share of the font's ascent
 * in ascent and descent. At 1600x1200, 2000 px a UI unit, FRIZQT's texts of 20 and 22 px have theirs 6 px below the
 * middle. Ours centred the font's whole line box, so they stood a pixel or two lower. The font here has four fifths of
 * its height above the baseline, and its box glyph stands on the baseline. */
#include "tests/test_font_build.h"

#define MLN_UNIT 2000.0f // pixels a UI unit at 1600x1200

extern rect_t font_test_scene, font_test_quads[64];
extern uint32_t font_test_quad_count;

static fbFont_t mln_fonts[] = {
    { "middle-line.ttf", { 'A' }, 640, 800 },
};

/* How many pixels below its box's middle a line of a font of `size` has its baseline: the box glyph's lower edge. */
static float mln_baseline(int size) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene, box = { 0.1f, 0.2f, 0.1f, 0.013f };
    float below = -1000.0f;

    fb_use_fonts(mln_fonts, 1);
    R_SetFontFallbacks(NULL, 0);
    tr.drawableSize = (size2_t){ 1600, 1200 }, font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    font_test_quad_count = 0;
    R_DrawText(&MAKE(drawText_t, .font = R_LoadFont("middle-line.ttf", size), .text = "A", .rect = box,
                     .color = COLOR32_WHITE, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYMIDDLE));
    T_EQ(font_test_quad_count, 1u);
    if (font_test_quad_count) below = (font_test_quads[0].y + font_test_quads[0].h - box.y - box.h / 2) * MLN_UNIT;
    tr.drawableSize = saved_size, font_test_scene = saved_scene;
    return below;
}

TEST(renderer_font_middle_line, a_baseline_is_a_whole_pixel_of_the_em_around_the_middle) {
    T_FEQ(mln_baseline(10), 6.0f, 0.01f);  /* 20 px: 16 of them above the baseline, 10 above the middle */
    T_FEQ(mln_baseline(11), 7.0f, 0.01f);  /* 22 px: 17.6, so 18, less 11 */
    T_FEQ(mln_baseline(13), 8.0f, 0.01f);  /* 26 px: 20.8, so 21, less 13 */
    T_FEQ(mln_baseline(15), 9.0f, 0.01f);  /* 30 px: 24, less 15 */
}
