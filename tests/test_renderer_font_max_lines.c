/* Text cut after its first lines (issue #516). 1.29.2's loading screen draws at most twelve lines of a map's loading
 * text, wrapped lines counted, and drops the rest (docs/games/warcraft-3/loading-screen.md). drawText_t.maxLines
 * draws and measures text that way; 0 leaves it uncapped. */
#include "tests/test_font_build.h"

#define CAP_CHARS 4.5f // box advances; the wrap width of every test: a long word keeps the fifth box, which begins inside

extern rect_t font_test_quads[64]; /* test_renderer_font.c's R_AddQuad records each drawn glyph's screen rect */
extern uint32_t font_test_quad_count;

static fbFont_t cap_fonts[] = {
    { "cap.ttf", { 'A', 'B' }, 1000, 800 }, /* A and B: one 1000-unit box each */
};

static font_t *cap_font(void) {
    fb_use_fonts(cap_fonts, sizeof(cap_fonts) / sizeof(*cap_fonts));
    R_SetFontFallbacks(NULL, 0);
    return R_LoadFont("cap.ttf", FB_SIZE);
}

/* One box's advance (x) and one line's height (y): the size of "A". */
static vec2_t cap_box(font_t *font) { return R_GetTextSize(&MAKE(drawText_t, .font = font, .text = "A")); }

static drawText_t cap_text(font_t *font, cstring_t text, uint8_t lines) {
    float const width = CAP_CHARS * cap_box(font).x;
    return (drawText_t){
        .font = font, .text = text, .rect = { 0.0f, 0.0f, width, 1.0f }, .color = COLOR32_WHITE,
        .flags = DRAW_WORD_WRAP, .textWidth = width, .maxLines = lines,
        .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP,
    };
}

TEST(renderer_font_max_lines, line_breaks_past_the_cap_are_dropped) {
    font_t *font = cap_font();
    vec2_t const box = cap_box(font);
    drawText_t const dt = cap_text(font, "A|nA|nB|nB", 2), all = cap_text(font, "A|nA|nB|nB", 0);
    T_FEQ(R_GetTextSize(&dt).y, 2.0f * box.y, 0.0001f);
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 2u);
    T_FEQ(R_GetTextSize(&all).y, 4.0f * box.y, 0.0001f); /* uncapped */
}

TEST(renderer_font_max_lines, wrapped_lines_count) {
    font_t *font = cap_font();
    vec2_t const box = cap_box(font);
    /* Twelve A wrap into AAAAA, AAAAA, AA; two lines keep ten boxes, and the B after the break is gone too. */
    drawText_t const dt = cap_text(font, "AAAAAAAAAAAA|nB", 2);
    T_FEQ(R_GetTextSize(&dt).y, 2.0f * box.y, 0.0001f);
    font_test_quad_count = 0;
    R_DrawText(&dt);
    T_EQ(font_test_quad_count, 10u);
}
