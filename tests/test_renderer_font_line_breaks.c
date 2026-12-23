/* Line breaks in drawn text (issue #427): retail 1.29.2's text tokenizer (Warcraft III.exe at 0x7ea100) breaks the
 * line at '\n', at '\r', and at "\r\n" as one break. Maps written on Windows keep CRLF inside their strings (Fight Of
 * Characters' opening message: "...|r\r\n\r\n|c00ff8040*..."), and the CR drew as a .notdef box at each line end.
 * The font is built in memory (tests/test_font_build.h): 'A' and 'B' are boxes, CR and LF the empty .notdef that
 * still advances, so a CR laid out as a glyph widens its line. */
#include "tests/test_font_build.h"

static fbFont_t lb_fonts[] = {
    { "line-breaks.ttf", { 'A', 'B' }, 500, 800 },
};

static void fb_setup(void) { fb_use_fonts(lb_fonts, sizeof(lb_fonts) / sizeof(*lb_fonts)); }

static vec2_t lb_size(cstring_t text, uint32_t flags, float width) {
    return R_GetTextSize(&MAKE(drawText_t, .font = R_LoadFont("line-breaks.ttf", FB_SIZE), .text = text,
                               .flags = flags, .textWidth = width));
}

static void lb_same(cstring_t text, cstring_t want) {
    vec2_t const got = lb_size(text, 0, 0.0f), ref = lb_size(want, 0, 0.0f);
    T_FEQ(got.x, ref.x, 0.000001f);
    T_FEQ(got.y, ref.y, 0.000001f);
}

TEST(renderer_font_line_breaks, crlf_is_one_line_break_and_draws_nothing) {
    fb_setup();
    R_SetFontFallbacks(NULL, 0);
    lb_same("A\r\nB", "A\nB");
    lb_same("AB\r\n", "AB\n");
    /* The blank lines between the map's messages: each CRLF one break, not two. */
    lb_same("A\r\n\r\nB\r\n\r\n", "A\n\nB\n\n");
}

TEST(renderer_font_line_breaks, lone_cr_breaks_the_line) {
    fb_setup();
    lb_same("A\rB", "A\nB");
    lb_same("A\r\rB", "A\n\nB");
    /* LF then CR is two breaks: only CR followed by LF joins. */
    lb_same("A\n\rB", "A\n\nB");
}

TEST(renderer_font_line_breaks, cr_does_not_count_toward_word_wrap) {
    fb_setup();
    /* "A A" fits exactly; a CR after the last word must not push that word onto a line of its own. */
    float const width = lb_size("A A", 0, 0.0f).x;
    T_FEQ(lb_size("A A\r\nB", DRAW_WORD_WRAP, width).y, lb_size("A A\nB", DRAW_WORD_WRAP, width).y, 0.000001f);
    T_FEQ(lb_size("A A\rB", DRAW_WORD_WRAP, width).y, lb_size("A A\nB", DRAW_WORD_WRAP, width).y, 0.000001f);
}

/* A script's "\t", "\b" and "\f" (#3364): 1.29.2 draws "AB" for each (tools/parity/probes/input-escape-texts.j). */
TEST(renderer_font_line_breaks, other_control_characters_take_no_room) {
    fb_setup();
    lb_same("A\tB", "AB");
    lb_same("A\bB", "AB");
    lb_same("A\f\fB", "AB");
}
