/* How far apart glyphs are set (issues #905, #953). 1.29.2 steps a glyph by its ink box, the glyf xMin to xMax, and
 * draws that box from the pen; a glyph with no outline, a space, steps by its advance; the font's kern table moves a
 * pair closer. The renderer stepped by the advance and never kerned, so FRIZQT text ran 5-10 % wider and every
 * digit took the same room (docs/text-glyph-spacing.md). The fonts' one glyph is a box from x 50 to 450 of 1000. */
#include "tests/test_font_build.h"
#include "common/ui_constants.h"

#define SPACING_UNIT (FB_SIZE / 1000.0f / UI_FONT_COORD_SCALE) // UI units per font unit at FB_SIZE
#define SPACING_BOX 400.0f // font units; the box glyph's ink, x 50 to 450
#define SPACING_NOTDEF 300.0f // font units; the empty .notdef's advance, what a code the font lacks steps by
#define SPACING_BAKED (0.5f / UI_FONT_COORD_SCALE) // UI units; one pixel of a glyph page baked at FB_SIZE
#define SPACING_EPS SPACING_UNIT // UI units; one font unit, a thirtieth of a baked pixel

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t spacing_fonts[] = {
    { "spacing-wide.ttf", { 'A' }, 1000, 800 }, /* advances 1000, two and a half times its ink */
    { "spacing-tight.ttf", { 'A' }, 600, 800 },
    { "spacing-kern.ttf", { 'A' }, 1000, 800, .kern = -100 },
};

static float spacing_width(cstring_t font, cstring_t text) {
    fb_use_fonts(spacing_fonts, sizeof(spacing_fonts) / sizeof(*spacing_fonts));
    R_SetFontFallbacks(NULL, 0);
    return fb_width(font, text);
}

TEST(renderer_font_spacing, a_glyph_steps_by_its_ink_box_not_its_advance) {
    T_FEQ(spacing_width("spacing-wide.ttf", "AAAA"), 4 * SPACING_BOX * SPACING_UNIT, SPACING_EPS);
    T_FEQ(spacing_width("spacing-tight.ttf", "AAAA"), 4 * SPACING_BOX * SPACING_UNIT, SPACING_EPS);
}

TEST(renderer_font_spacing, a_glyph_without_an_outline_steps_by_its_advance) {
    float const gap = spacing_width("spacing-wide.ttf", "ABA") - spacing_width("spacing-wide.ttf", "AA");

    /* 'B' is not in the font: the empty .notdef draws, as a space does, one advance wide (floored to a baked pixel). */
    T_ASSERT(gap > SPACING_NOTDEF * SPACING_UNIT - SPACING_BAKED && gap <= SPACING_NOTDEF * SPACING_UNIT);
}

TEST(renderer_font_spacing, a_kerned_pair_steps_by_the_kern) {
    T_FEQ(spacing_width("spacing-kern.ttf", "A"), SPACING_BOX * SPACING_UNIT, SPACING_EPS);
    T_FEQ(spacing_width("spacing-kern.ttf", "AA"), (2 * SPACING_BOX - 100) * SPACING_UNIT, SPACING_EPS);
    /* A colour code between two glyphs ends the pair. */
    T_FEQ(spacing_width("spacing-kern.ttf", "A|cffff0000A"), 2 * SPACING_BOX * SPACING_UNIT, SPACING_EPS);
}

TEST(renderer_font_spacing, a_glyph_draws_its_ink_from_the_pen) {
    float const lsb = 50 * SPACING_UNIT; /* the box's left side bearing */
    float ink;

    spacing_width("spacing-wide.ttf", "");
    font_test_quad_count = 0;
    R_DrawText(&MAKE(drawText_t, .font = R_LoadFont("spacing-wide.ttf", FB_SIZE), .text = "AA",
                     .rect = { 10.0f, 0.0f, 1.0f, 1.0f }, .color = COLOR32_WHITE, .halign = FONT_JUSTIFYLEFT,
                     .valign = FONT_JUSTIFYTOP));
    T_EQ(font_test_quad_count, 2);
    T_FEQ(font_test_quads[1].x - font_test_quads[0].x, SPACING_BOX * SPACING_UNIT, SPACING_EPS);
    /* The bitmap starts on a whole baked pixel at or left of the ink, so its ink begins lsb past where it starts, less
     * the whole baked pixels of the bearing: at the text's left edge, not one bearing right of it. */
    ink = font_test_quads[0].x + fmodf(lsb, SPACING_BAKED);
    T_FEQ(ink, 10.0f, SPACING_EPS);
}
