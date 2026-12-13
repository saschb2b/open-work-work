/* A colour code |cAARRGGBB cut short at the end of the text (issue #1070). The layout used to step ten bytes past
 * any "|c", so "Gold|c" or "|cffff" moved past the NUL and read and drew whatever followed in memory. A "|c" with
 * fewer than eight hex digits after it now draws as plain text (what 1.29.2 draws there is unmeasured); a whole code
 * still colours. Each text below sits in a buffer with more glyphs after its NUL: drawing them is the overread. */
#include "tests/test_font_build.h"

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph */
extern color32_t font_test_quad_colors[64];
extern uint32_t font_test_quad_count;

static fbFont_t cc_fonts[] = {
    { "colour.ttf", { 'A', 'c', 'f', '|' }, 1000, 800 }, /* every glyph of the short codes: one 1000-unit box */
};

static font_t *cc_font(void) {
    fb_use_fonts(cc_fonts, sizeof(cc_fonts) / sizeof(*cc_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("colour.ttf", FB_SIZE);
}

static drawText_t cc_text(font_t *font, cstring_t text) {
    return (drawText_t){ .font = font, .text = text, .rect = { 0.0f, 0.0f, 1.0f, 1.0f }, .color = COLOR32_WHITE,
                         .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP };
}

/* Glyphs R_DrawText emits for dt. */
static uint32_t cc_drawn(drawText_t const *dt) {
    font_test_quad_count = 0;
    R_DrawText(dt);
    return font_test_quad_count;
}

/* Text ends inside a code; text's own glyphs are all boxes, so it measures len boxes and draws len glyphs. */
static void cc_check_short(cstring_t text) {
    font_t *font = cc_font();
    drawText_t const one = cc_text(font, "A"), dt = cc_text(font, text);
    drawText_t mid = dt; /* centring measures the line with measure_line_width */
    mid.halign = FONT_JUSTIFYCENTER;
    uint32_t const len = (uint32_t)strlen(text);
    T_EQ(cc_drawn(&dt), len);
    T_FEQ(R_GetTextSize(&dt).x, len * R_GetTextSize(&one).x, 0.0001f);
    T_EQ(cc_drawn(&mid), len);
}

TEST(renderer_font_colour_codes, a_bare_bar_c_at_the_end_draws_as_text) {
    static char const buf[] = "A|c\0AAAAAAAAAAAAAAAA";
    cc_check_short(buf);
}

TEST(renderer_font_colour_codes, two_digits_at_the_end_draw_as_text) {
    static char const buf[] = "A|cff\0AAAAAAAAAAAAAAAA";
    cc_check_short(buf);
}

TEST(renderer_font_colour_codes, six_digits_at_the_end_draw_as_text) {
    static char const buf[] = "A|cffffff\0AAAAAAAAAAAAAAAA";
    cc_check_short(buf);
}

TEST(renderer_font_colour_codes, a_whole_code_colours_until_bar_r) {
    drawText_t const dt = cc_text(cc_font(), "|cffff0000A|rA");
    T_EQ(cc_drawn(&dt), 2u);
    color32_t const red = font_test_quad_colors[0], white = font_test_quad_colors[1];
    T_EQ(red.r, 255);
    T_EQ(red.g + red.b, 0);
    T_EQ(white.r + white.g + white.b, 3 * 255);
}
