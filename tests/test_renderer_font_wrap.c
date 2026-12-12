/* Line breaking of text without spaces (issue #424). 1.29.2 breaks a line only at a space: a word that does not fit
 * the rest of the line moves to the next one, and a word wider than a whole line breaks before its first character
 * that does not fit. Chinese and Japanese are written without spaces, so that last rule is what wraps them; Han,
 * kana and CJK punctuation are no break points of their own (docs/text-line-breaking.md). */
#include "tests/test_font_build.h"

#define WRAP_CHARS 4.5f // box advances; the wrap width of every test: room for four boxes, not five

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t wrap_fonts[] = {
    { "wrap.ttf", { 'A', 0x3042, 0x4E2D, 0x6587 }, 1000, 800 }, /* A, あ, 中, 文: one 1000-unit box; space .notdef */
};

static font_t *wrap_font(void) {
    fb_use_fonts(wrap_fonts, sizeof(wrap_fonts) / sizeof(*wrap_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("wrap.ttf", FB_SIZE);
}

/* One box's advance (x) and one line's height (y): the size of "A" unwrapped. */
static vec2_t wrap_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")); }

/* text laid out in lines WRAP_CHARS boxes wide: its widest line in box advances and its number of lines. */
static vec2_t wrap_size(cstring_t text) {
    font_t *font = wrap_font();
    vec2_t const box = wrap_box(font);
    drawText_t const dt = { .font = font, .text = text, .flags = DRAW_WORD_WRAP, .textWidth = WRAP_CHARS * box.x };
    vec2_t const size = R_GetTextSize(&dt);
    return MAKE(vec2_t, size.x / box.x, size.y / box.y);
}

TEST(renderer_font_wrap, unspaced_chinese_breaks_before_the_first_character_that_does_not_fit) {
    vec2_t const size = wrap_size("中文中文中文中文中文"); /* ten boxes: four, four, two */
    T_FEQ(size.x, 4.0f, 0.0001f);
    T_FEQ(size.y, 3.0f, 0.0001f);
}

TEST(renderer_font_wrap, unspaced_kana_breaks_the_same_way) {
    vec2_t const size = wrap_size("あああああああああ"); /* nine boxes: four, four, one */
    T_FEQ(size.x, 4.0f, 0.0001f);
    T_FEQ(size.y, 3.0f, 0.0001f);
}

TEST(renderer_font_wrap, a_latin_word_wider_than_the_line_breaks_the_same_way) {
    /* The rule is not about scripts: 1.29.2 breaks an over-long Latin word at its overflowing letter too. */
    vec2_t const size = wrap_size("AAAAAAAAAA");
    T_FEQ(size.x, 4.0f, 0.0001f);
    T_FEQ(size.y, 3.0f, 0.0001f);
}

TEST(renderer_font_wrap, a_word_that_does_not_fit_the_rest_of_the_line_starts_the_next_one) {
    /* "A " then a word of four: it fits a line of its own, so it moves there whole. */
    vec2_t size = wrap_size("A 中文中文");
    T_FEQ(size.x, 4.0f, 0.0001f);
    T_FEQ(size.y, 2.0f, 0.0001f);
    /* A word of ten moves too, rather than filling the first line after "A ", then breaks: "A ", 4, 4, 2. */
    size = wrap_size("A 中文中文中文中文中文");
    T_FEQ(size.x, 4.0f, 0.0001f);
    T_FEQ(size.y, 4.0f, 0.0001f);
}

TEST(renderer_font_wrap, right_aligned_lines_of_a_broken_word_align_by_their_own_width) {
    font_t *font = wrap_font();
    float const box = wrap_box(font).x;
    drawText_t const dt = {
        .font = font, .text = "中文中文中文中文中文", .rect = { 0.0f, 0.0f, WRAP_CHARS * box, 1.0f },
        .color = COLOR32_WHITE, .flags = DRAW_WORD_WRAP, .textWidth = WRAP_CHARS * box,
        .halign = FONT_JUSTIFYRIGHT, .valign = FONT_JUSTIFYTOP,
    };
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 10u);
    /* Lines of four, four and two boxes end at the right edge: the last starts two boxes right of the first. */
    T_FEQ(font_test_quads[4].x, font_test_quads[0].x, 0.0001f);
    T_FEQ(font_test_quads[8].x - font_test_quads[0].x, 2.0f * box, 0.0001f);
    T_ASSERT(font_test_quads[8].y > font_test_quads[4].y && font_test_quads[4].y > font_test_quads[0].y);
}
