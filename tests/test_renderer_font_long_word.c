/* Where a word wider than its line breaks (issue #906). 1.29.2 keeps on the line the glyph that crosses the line's
 * end: a glyph that begins inside the line stays, even when it ends past it, in game messages and text tags alike.
 * A line cut at the wrap (DRAW_CUT_AT_WRAP, the leaderboard's labels) still ends before its first glyph that does
 * not fit whole. The renderer moved the crossing glyph to the next line (docs/text-line-breaking.md). */
#include "tests/test_font_build.h"

#define LONG_WORD_CHARS 2.5f // box advances; the wrap width: the third box begins inside it and ends past it

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t long_word_fonts[] = {
    { "long-word.ttf", { 'A' }, 1000, 800 }, /* 'A': one 1000-unit box */
};

static drawText_t long_word_text(cstring_t text, uint32_t flags) {
    fb_use_fonts(long_word_fonts, sizeof(long_word_fonts) / sizeof(*long_word_fonts));
    R_SetFontFallbacks(NULL, 0);
    font_t *font = R_LoadFont("long-word.ttf", FB_SIZE);
    float const box = R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")).x;
    return (drawText_t){
        .font = font, .text = text, .rect = { 0.0f, 0.0f, LONG_WORD_CHARS * box, 1.0f }, .color = COLOR32_WHITE,
        .flags = flags, .textWidth = LONG_WORD_CHARS * box, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
}

TEST(renderer_font_long_word, the_glyph_that_crosses_the_line_end_stays_on_the_line) {
    drawText_t const dt = long_word_text("AAAAAAA", DRAW_WORD_WRAP);
    float const box = R_GetTextSize(&MAKE(drawText_t, .font = dt.font, .text = "A")).x;

    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 7u);
    /* Three boxes a line: the third begins at 2 of the 2.5 and stays; the fourth begins the next line. */
    T_FEQ(font_test_quads[2].y, font_test_quads[0].y, 0.0001f);
    T_FEQ(font_test_quads[3].x, font_test_quads[0].x, 0.0001f);
    T_ASSERT(font_test_quads[3].y > font_test_quads[2].y);
    T_FEQ(font_test_quads[6].x, font_test_quads[0].x, 0.0001f);
    T_FEQ(R_GetTextSize(&dt).x, 3.0f * box, 0.0001f);
}

TEST(renderer_font_long_word, a_line_cut_at_the_wrap_keeps_only_whole_glyphs) {
    drawText_t const dt = long_word_text("AAAAAAA", DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP);

    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 2u);
}
