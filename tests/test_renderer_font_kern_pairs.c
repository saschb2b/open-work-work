/* On a screen a kerned pair moves by whole pixels (#1016): the font's kern at the whole-pixel em truncated toward
 * zero, plus the pixels the game names for the pair by code point (re.SetKernPairs), in a font with or without kerns.
 * 1.29.2's title kerns FRIZQT's 17 (-128 of 1000) by -1 pixel at a 13 px em, not -2, and sets 11 a pixel wider than
 * that in every font (docs/text-glyph-spacing.md). The engine added the fractional kern. */
#include "tests/test_font_build.h"

extern rect_t font_test_scene; /* test_renderer_font.c's R_UISceneRect */

/* The box glyph spans 400 of 1000 units, 8.8 pixels at the suite's 22 px em: its bitmap steps 9. */
static fbFont_t kp_fonts[] = {
    { "kp-plain.ttf", { 'A', 'B' }, 1000, 800 },
    { "kp-kern.ttf", { 'A', 'B' }, 1000, 800, .kern = -130 }, /* -2.86 pixels: truncates to -2, rounds to -3 */
};

/* The width of text in kp_fonts' font on an 1100-pixel-wide screen showing the 0.8-wide UI, in its pixels. */
static float kp_pixels(cstring_t font, cstring_t text) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    float width;
    fb_use_fonts(kp_fonts, sizeof(kp_fonts) / sizeof(*kp_fonts));
    R_SetFontFallbacks(NULL, 0);
    tr.drawableSize = (size2_t){ 1100, 825 };
    font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    width = fb_width(font, text) * 1100 / 0.8f;
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
    return width;
}

TEST(renderer_font_kern_pairs, a_kern_truncates_to_whole_pixels) {
    R_SetKernPairs(NULL, 0);
    T_FEQ(kp_pixels("kp-plain.ttf", "AA"), 18.0f, 0.001f);
    T_FEQ(kp_pixels("kp-kern.ttf", "AA"), 16.0f, 0.001f);
}

TEST(renderer_font_kern_pairs, a_named_pair_adds_its_pixels_after_the_kern) {
    R_SetKernPairs((kernPair_t[]){ { 'A', 'B', 1 } }, 1);
    T_FEQ(kp_pixels("kp-kern.ttf", "AB"), 17.0f, 0.001f);
    /* Whatever the font: a face without kerns sets the pair apart too. */
    T_FEQ(kp_pixels("kp-plain.ttf", "AB"), 19.0f, 0.001f);
    /* By code point and in order: BA and AA keep the font's own kern. */
    T_FEQ(kp_pixels("kp-kern.ttf", "BA"), 16.0f, 0.001f);
    T_FEQ(kp_pixels("kp-kern.ttf", "AA"), 16.0f, 0.001f);
    /* A colour code between them ends the pair. */
    T_FEQ(kp_pixels("kp-plain.ttf", "A|cffff0000B"), 18.0f, 0.001f);
    R_SetKernPairs(NULL, 0);
    T_FEQ(kp_pixels("kp-plain.ttf", "AB"), 18.0f, 0.001f);
}
