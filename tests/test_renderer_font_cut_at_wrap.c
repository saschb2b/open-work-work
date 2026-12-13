/* Text cut where it would wrap (issue #496). 1.29.2's leaderboard keeps its stock 0.17 width and shows of a long
 * label only the first line it would wrap to: "This is a really long leaderboard label for width" draws "This is a
 * really", and a word wider than the column ("WWWW...") is cut at its first letter that does not fit. A |n in the
 * label still starts a line of its own ("Line one|nline two" draws both). DRAW_CUT_AT_WRAP draws text that way. */
#include "tests/test_font_build.h"

#define CUT_CHARS 4.5f // box advances; the wrap width of every test: room for four boxes, not five

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t cut_fonts[] = {
    { "cut.ttf", { 'A', 'B' }, 1000, 800 }, /* A and B: one 1000-unit box each */
};

static font_t *cut_font(void) {
    fb_use_fonts(cut_fonts, sizeof(cut_fonts) / sizeof(*cut_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("cut.ttf", FB_SIZE);
}

/* One box's advance (x) and one line's height (y): the size of "A". */
static vec2_t cut_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")); }

static drawText_t cut_text(font_t *font, cstring_t text) {
    float const width = CUT_CHARS * cut_box(font).x;
    return (drawText_t){
        .font = font, .text = text, .rect = { 0.0f, 0.0f, width, 1.0f }, .color = COLOR32_WHITE,
        .flags = DRAW_WORD_WRAP | DRAW_CUT_AT_WRAP, .textWidth = width,
        .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
}

TEST(renderer_font_cut_at_wrap, a_word_wider_than_the_line_keeps_only_what_fits) {
    font_t *font = cut_font();
    vec2_t const box = cut_box(font);
    drawText_t const dt = cut_text(font, "AAAAAAAAAA");
    vec2_t const size = R_GetTextSize(&dt);
    T_FEQ(size.x, 4.0f * box.x, 0.0001f);
    T_FEQ(size.y, box.y, 0.0001f);
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 4u);
}

TEST(renderer_font_cut_at_wrap, words_past_the_wrap_are_dropped) {
    font_t *font = cut_font();
    vec2_t const box = cut_box(font);
    drawText_t const dt = cut_text(font, "AA BB AA");
    uint32_t boxes = 0;
    font_test_quad_count = 0;
    R_DrawText(&dt);
    /* "AA " fills three boxes; "BB" would wrap, so it and all after it on the line are gone: one line high. */
    T_FEQ(R_GetTextSize(&dt).y, box.y, 0.0001f);
    FOR_LOOP(i, font_test_quad_count) if (font_test_quads[i].w > 0.0f) boxes++; /* the space's .notdef is empty */
    T_EQ(boxes, 2u);
}

TEST(renderer_font_cut_at_wrap, a_line_break_starts_a_line_of_its_own) {
    font_t *font = cut_font();
    vec2_t const box = cut_box(font);
    drawText_t const dt = cut_text(font, "AAAAAA|nBB");
    vec2_t const size = R_GetTextSize(&dt);
    T_FEQ(size.y, 2.0f * box.y, 0.0001f);
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 6u); /* four of the six A, then both B */
    T_FEQ(font_test_quads[4].x, font_test_quads[0].x, 0.0001f);
    T_ASSERT(font_test_quads[4].y > font_test_quads[3].y);
}

/* A label with no room for its first letter draws nothing: 1.29.2's leaderboard squeezed below a timer dialog shows a
 * row's value and none of its label (Map Tong Hop's "Team 1", #521). The line's first glyph drew whatever the room,
 * so its "T" sat over the value. Without the cut, a line still keeps its first glyph, so wrapping always advances. */
TEST(renderer_font_cut_at_wrap, a_line_with_no_room_for_its_first_letter_draws_nothing) {
    font_t *font = cut_font();
    float const rooms[] = { 0.5f * cut_box(font).x, 0.0f, -2.0f * cut_box(font).x }; /* a negative span too */
    FOR_LOOP(i, sizeof(rooms) / sizeof(*rooms)) {
        drawText_t dt = cut_text(font, "AB|nA");
        dt.rect.w = dt.textWidth = rooms[i];
        T_FEQ(R_GetTextSize(&dt).x, 0.0f, 0.0001f);
        font_test_quad_count = 0;
        R_DrawText(&dt);
        T_EQ(font_test_quad_count, 0u);
        dt.flags &= ~DRAW_CUT_AT_WRAP;
        font_test_quad_count = 0;
        R_DrawText(&dt);
        T_ASSERT(font_test_quad_count >= 2u); /* plain word wrap: one glyph a line at least */
    }
}
