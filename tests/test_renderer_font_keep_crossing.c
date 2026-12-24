/* A cut line with DRAW_KEEP_CROSSING ends after the glyph that crosses its end, as a wrapped line does: 1.29.2 draws
 * "Inactive" in a multiboard cell of 0.026 to 0.031 as "Inactiv", its whole "v" for every width in between (#2987).
 * Without the flag a cut line still ends before its first glyph that does not fit whole, as 1.29.2's leaderboard cuts a
 * label (test_renderer_font_cut_at_wrap.c). A clip decides neither: under one the crossing glyph used to stay. */
#include "tests/test_font_build.h"

#define KC_CHARS 4.5f // box advances; room for four boxes and half of a fifth

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t kc_fonts[] = {
    { "keepcrossing.ttf", { 'A', 'B' }, 1000, 800 }, /* A and B: one 1000-unit box each */
};

static font_t *kc_font(void) {
    fb_use_fonts(kc_fonts, sizeof(kc_fonts) / sizeof(*kc_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("keepcrossing.ttf", FB_SIZE);
}

static float kc_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")).x; }

/* How many boxes of `text` draw in `boxes` of their advances with these flags beside a cut's; a space draws none. */
static uint32_t kc_drawn(font_t *font, cstring_t text, float boxes, uint16_t flags) {
    float const width = boxes * kc_box(font);
    drawText_t const dt = {
        .font = font, .text = text, .rect = { 0.0f, 0.0f, width, 1.0f }, .color = COLOR32_WHITE,
        .flags = DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP | flags, .clip = { 0.0f, 0.0f, width, 1.0f },
        .textWidth = width, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
    uint32_t drawn = 0;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    FOR_LOOP(i, font_test_quad_count) if (font_test_quads[i].w > 0.0f) drawn++;
    return drawn;
}

TEST(renderer_font_keep_crossing, a_cut_line_keeps_the_glyph_across_its_end_with_the_flag) {
    font_t *font = kc_font();
    T_EQ(kc_drawn(font, "AAAAAAAAAA", KC_CHARS, DRAW_KEEP_CROSSING), 5u); /* four that fit and the one across the end */
    T_EQ(kc_drawn(font, "AAAAAAAAAA", KC_CHARS, 0), 4u); /* the leaderboard's cut */
    T_EQ(kc_drawn(font, "AAAAAAAAAA", KC_CHARS, DRAW_CLIP), 4u); /* a clip is no reason to keep it */
    T_EQ(kc_drawn(font, "AAAAAAAAAA", 0.5f, DRAW_KEEP_CROSSING), 1u);
}

TEST(renderer_font_keep_crossing, words_past_the_wrap_are_still_dropped) {
    font_t *font = kc_font();
    T_EQ(kc_drawn(font, "AA BB AA", KC_CHARS, DRAW_KEEP_CROSSING), 2u); /* "BB" would wrap: the cut drops its line */
}

TEST(renderer_font_keep_crossing, a_line_without_room_draws_nothing) {
    T_EQ(kc_drawn(kc_font(), "AA", 0.0f, DRAW_KEEP_CROSSING), 0u); /* no glyph begins on it */
}
