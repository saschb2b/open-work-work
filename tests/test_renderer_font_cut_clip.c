/* A cut line under a clip (DRAW_CUT_AT_WRAP | DRAW_CLIP) keeps the glyph that crosses its end, and the clip draws its
 * part inside: 1.29.2 cuts a multiboard cell's text pixel by pixel at the cell's right edge, so "Inactive" in a cell a
 * little too narrow shows the "v"'s left stroke (#1345). Without the clip a cut line still ends before its first
 * glyph that does not fit whole, as 1.29.2's leaderboard cuts a label (test_renderer_font_cut_at_wrap.c). */
#include "tests/test_font_build.h"

#define CC_CHARS 4.5f // box advances; room for four boxes and half of a fifth

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t cc_fonts[] = {
    { "cutclip.ttf", { 'A', 'B' }, 1000, 800 }, /* A and B: one 1000-unit box each */
};

static font_t *cc_font(void) {
    fb_use_fonts(cc_fonts, sizeof(cc_fonts) / sizeof(*cc_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("cutclip.ttf", FB_SIZE);
}

static float cc_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")).x; }

static drawText_t cc_text(font_t *font, cstring_t text) {
    float const width = CC_CHARS * cc_box(font);
    return (drawText_t){
        .font = font, .text = text, .rect = { 0.0f, 0.0f, width, 1.0f }, .color = COLOR32_WHITE,
        .flags = DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP | DRAW_CLIP, .clip = { 0.0f, 0.0f, width, 1.0f },
        .textWidth = width, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
}

TEST(renderer_font_cut_clip, a_clipped_cut_keeps_the_glyph_across_the_edge) {
    font_t *font = cc_font();
    drawText_t dt = cc_text(font, "AAAAAAAAAA");
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 5u); /* four whole boxes and the fifth, which the clip cuts in half */
    T_ASSERT(font_test_quads[4].x < dt.clip.x + dt.clip.w);
    dt.flags &= ~DRAW_CLIP;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 4u); /* the leaderboard's whole-glyph cut */
}

TEST(renderer_font_cut_clip, words_past_the_wrap_are_still_dropped) {
    font_t *font = cc_font();
    drawText_t const dt = cc_text(font, "AA BB AA");
    uint32_t boxes = 0;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    FOR_LOOP(i, font_test_quad_count) if (font_test_quads[i].w > 0.0f) boxes++; /* the space's .notdef is empty */
    T_EQ(boxes, 2u); /* "BB" would wrap: it moves to the next line, which the cut drops */
}
