/* Text with its font's own spacing (DRAW_OWN_SPACING, #2958). The launcher's Noto Sans was stepped by 1.29.2's rule
 * for its game texts, the ink box rounded out to whole pixels, which drops the side bearings: "ll", "il" and "ni" ran
 * together and "f a" stood apart. With the flag a glyph steps by its advance and kern, unrounded, and draws at its side
 * bearing on quarter pixels. The box glyph spans x 50 to 450 of 1000 units and advances 640. */
#include "tests/test_font_build.h"
#include "common/ui_constants.h"

#define FOS_UNIT (FB_SIZE / 1000.0f / UI_FONT_COORD_SCALE) // UI units per font unit at FB_SIZE
#define FOS_PIXEL (0.8f / 1100) // UI units; one pixel of an 1100-pixel-wide screen showing the 0.8-wide UI: a 22 px em
#define FOS_EPS (FOS_PIXEL * 0.01f) // UI units; a hundredth of that pixel

extern rect_t font_test_scene, font_test_quads[64];
extern size2_t font_test_texels[64];
extern uint32_t font_test_quad_count;

static fbFont_t fos_fonts[] = {
    { "own-box.ttf", { 'A', 'B' }, 640, 800 },
    { "own-kern.ttf", { 'A', 'B' }, 640, 800, .kern = -100 },
};

static drawText_t fos_text(cstring_t font, cstring_t text, uint8_t flags) {
    fb_use_fonts(fos_fonts, 2);
    R_SetFontFallbacks(NULL, 0);
    return (drawText_t){ .font = R_LoadFont(font, FB_SIZE), .text = text, .rect = { 0, 0, 1, 1 }, .flags = flags,
                         .color = COLOR32_WHITE, .halign = FONT_JUSTIFYLEFT, .valign = FONT_JUSTIFYTOP };
}

static float fos_width(cstring_t font, cstring_t text, uint8_t flags) {
    drawText_t const draw = fos_text(font, text, flags);
    return R_GetTextSize(&draw).x;
}

static size2_t fos_screen_size;
static rect_t fos_screen_scene;

static void fos_screen(bool on) {
    if (on) {
        fos_screen_size = tr.drawableSize, fos_screen_scene = font_test_scene;
        tr.drawableSize = (size2_t){ 1100, 825 }, font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    } else
        tr.drawableSize = fos_screen_size, font_test_scene = fos_screen_scene;
}

TEST(renderer_font_own_spacing, a_glyph_steps_by_its_advance_and_its_whole_kern) {
    T_FEQ(fos_width("own-box.ttf", "AAAA", DRAW_OWN_SPACING), 4 * 640 * FOS_UNIT, FOS_UNIT);
    T_FEQ(fos_width("own-kern.ttf", "AA", DRAW_OWN_SPACING), (2 * 640 - 100) * FOS_UNIT, FOS_UNIT);
    T_FEQ(fos_width("own-box.ttf", "AAAA", 0), 4 * 400 * FOS_UNIT, FOS_UNIT); /* the game's texts: the ink box */
}

TEST(renderer_font_own_spacing, on_a_screen_neither_the_advance_nor_the_kern_rounds_to_pixels) {
    static kernPair_t const pair = { 'A', 'A', 1 };
    fos_screen(true);
    R_SetKernPairs(&pair, 1); /* a game's pixels for a pair belong to the game's texts */
    T_FEQ(fos_width("own-box.ttf", "AAAA", DRAW_OWN_SPACING), 4 * 14.08f * FOS_PIXEL, FOS_EPS); /* 0.64 of 22 px */
    T_FEQ(fos_width("own-kern.ttf", "AA", DRAW_OWN_SPACING), (2 * 14.08f - 2.2f) * FOS_PIXEL, FOS_EPS);
    R_SetKernPairs(NULL, 0);
    T_FEQ(fos_width("own-box.ttf", "AAAA", 0), 4 * 9 * FOS_PIXEL, FOS_EPS); /* the box, 1.1 to 9.9, rounded out */
    fos_screen(false);
}

/* Four texels to a pixel across: a glyph's bitmap is baked at four times the width, so each of the four positions
 * within a pixel samples its own coverage. stb_truetype's filter for that starts 3/8 pixel left of the ink's texel. */
TEST(renderer_font_own_spacing, a_glyph_draws_at_its_side_bearing_on_quarter_pixels) {
    drawText_t const draw = fos_text("own-box.ttf", "AAA", DRAW_OWN_SPACING);
    float const pens[] = { 0.0f, 14.0f, 28.25f }; /* pixels; 14.08 and 28.16 at the nearest quarter */

    fos_screen(true);
    font_test_quad_count = 0;
    R_DrawText(&draw);
    T_EQ(font_test_quad_count, 3);
    FOR_LOOP(i, 3) {
        rect_t const q = font_test_quads[i];
        T_FEQ(q.x, (pens[i] + 1.0f - 0.375f) * FOS_PIXEL, FOS_EPS); /* the ink starts 1.1 pixels in, on texel 4 */
        T_FEQ(q.w, font_test_texels[i].width / 4.0f * FOS_PIXEL, FOS_EPS);
        T_FEQ(q.h, font_test_texels[i].height * FOS_PIXEL, FOS_EPS);
        T_FEQ(q.y / FOS_PIXEL, roundf(q.y / FOS_PIXEL), 0.01f); /* the baseline stays on whole pixels */
    }
    fos_screen(false);
}

/* One font size draws both kinds of text in one frame: each has its own glyph pages. */
TEST(renderer_font_own_spacing, the_games_texts_keep_their_own_pages) {
    drawText_t const own = fos_text("own-box.ttf", "A", DRAW_OWN_SPACING), game = fos_text("own-box.ttf", "A", 0);

    fos_screen(true);
    font_test_quad_count = 0;
    R_DrawText(&own), R_DrawText(&game), R_DrawText(&own);
    T_EQ(font_test_quad_count, 3);
    T_FEQ(font_test_quads[1].x, 0.0f, FOS_EPS); /* at the pen, its bearing dropped */
    T_FEQ(font_test_quads[1].w, font_test_texels[1].width * FOS_PIXEL, FOS_EPS);
    T_FEQ(font_test_quads[2].x, font_test_quads[0].x, FOS_EPS);
    T_FEQ(font_test_quads[2].w, font_test_quads[0].w, FOS_EPS);
    fos_screen(false);
}
