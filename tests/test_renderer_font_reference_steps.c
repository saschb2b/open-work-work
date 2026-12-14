/* A text drawn with DRAW_REFERENCE_STEPS takes each glyph's step, kern and pair pixels included, at the reference size
 * the game names (re.SetTextStepReference) in whole screen pixels, then scales it by its own em over the reference
 * em and rounds to the pixel. 1.29.2 sets a text tag that way from the 0.05 tag, 36 px high at 720 lines: size 20
 * (33 px) repeats "17" every 6 + 15 = 21 px (#1403, docs/text-glyph-spacing.md). Without the flag the label rule
 * stands at the text's own em. */
#include "tests/test_font_build.h"

extern rect_t font_test_scene; /* test_renderer_font.c's R_UISceneRect */

#define RS_REFERENCE 26 // font size; a 36 px em on the 1100-pixel screen below, as retail's 0.05 tag at 720 lines

/* The box glyph spans x 50..450 of 1000 units: 9 px at the suite's 22 px em, 16 px at a 36 px em. */
static fbFont_t rs_fonts[] = {
    { "rs-plain.ttf", { 'A', 'B' }, 1000, 800 },
    { "rs-kern.ttf", { 'A', 'B' }, 1000, 800, .kern = -130 }, /* -2 px at 22, -4 px at 36, truncated */
};

/* The width of text on an 1100-pixel-wide screen showing the 0.8-wide UI, in its pixels. */
static float rs_pixels(cstring_t font, cstring_t text, uint32_t flags, float em) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    float width;
    fb_use_fonts(rs_fonts, sizeof(rs_fonts) / sizeof(*rs_fonts));
    R_SetFontFallbacks(NULL, 0);
    R_SetKernPairs(NULL, 0);
    tr.drawableSize = (size2_t){ 1100, 825 };
    font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    width = R_GetTextSize(&MAKE(drawText_t, .font = R_LoadFont(font, FB_SIZE), .text = text, .flags = flags, .stepEm = em)).x;
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
    return width * 1100 / 0.8f;
}

TEST(renderer_font_reference_steps, a_tag_scales_the_reference_steps) {
    R_SetTextStepReference(RS_REFERENCE);
    /* Each A steps 16 at 36 px; 16 * 22 / 36 = 9.78 rounds to 10, where the label rule at 22 px steps 9. */
    T_FEQ(rs_pixels("rs-plain.ttf", "AA", DRAW_REFERENCE_STEPS, 0.0f), 20.0f, 0.001f);
    T_FEQ(rs_pixels("rs-plain.ttf", "AA", 0, 0.0f), 18.0f, 0.001f);
    /* The kerned A steps 16 - 4 at 36 px, 7.33 at 22, so 7: the scale takes the combined step, not each part. */
    T_FEQ(rs_pixels("rs-kern.ttf", "AA", DRAW_REFERENCE_STEPS, 0.0f), 17.0f, 0.001f);
    T_FEQ(rs_pixels("rs-kern.ttf", "AA", 0, 0.0f), 16.0f, 0.001f);
    R_SetTextStepReference(0); /* no reference: the label rule */
    T_FEQ(rs_pixels("rs-plain.ttf", "AA", DRAW_REFERENCE_STEPS, 0.0f), 18.0f, 0.001f);
}

/* The em the caller names wins over the font's whole size: 1.29.2 scales a size 20 tag to its 33 px height, where its
 * font, a whole font size, is 33.6 px (#1403). 0.0176 UI units are 24.2 px here, so 24: 16 * 24 / 36 = 10.67, 11. */
TEST(renderer_font_reference_steps, the_named_em_scales_the_steps) {
    R_SetTextStepReference(RS_REFERENCE);
    T_FEQ(rs_pixels("rs-plain.ttf", "AA", DRAW_REFERENCE_STEPS, 0.0176f), 22.0f, 0.001f);
    R_SetTextStepReference(0);
}
