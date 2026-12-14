/* Glyphs drawn one texel to one screen pixel (#1429: Chinese tooltips read thin and blotchy). Glyph pages were baked at
 * twice the font size whatever the screen and scaled by the GPU: a size 10 tooltip baked 20 px tall drew 12 px tall at
 * 720 lines, so the bilinear sampling skipped texels and thin strokes broke up. 1.29.2 rasterizes each glyph at the
 * screen's whole-pixel em (docs/text-glyph-spacing.md), so a page now bakes at that em and each glyph lands on whole
 * pixels. The font's box glyph spans x 50 to 450 and y 0 to 700 of 1000 units. */
#include "tests/test_font_build.h"

extern rect_t font_test_scene, font_test_quads[64];
extern size2_t font_test_texels[64];
extern uint32_t font_test_quad_count;

static fbFont_t frs_fonts[] = {
    { "raster-box.ttf", { 'A' }, 640, 800 },
};

/* Draw "AA" at a fractional UI position on a width x height screen showing the 0.8 x 0.6 UI, and check each glyph's
 * quad is its bitmap's size in whole pixels, on whole pixels. */
static void frs_check_one_to_one(uint32_t width, uint32_t height) {
    float const px = width / 0.8f, py = height / 0.6f; /* screen pixels per UI unit */

    tr.drawableSize = (size2_t){ width, height };
    font_test_quad_count = 0;
    R_DrawText(&MAKE(drawText_t, .font = R_LoadFont("raster-box.ttf", FB_SIZE), .text = "AA",
                     .rect = { 0.10013f, 0.20027f, 1.0f, 1.0f }, .color = COLOR32_WHITE));
    T_EQ(font_test_quad_count, 2);
    FOR_LOOP(i, 2) {
        rect_t const q = font_test_quads[i];
        T_FEQ(q.w * px, (float)font_test_texels[i].width, 0.01f);
        T_FEQ(q.h * py, (float)font_test_texels[i].height, 0.01f);
        T_FEQ(q.x * px, roundf(q.x * px), 0.01f);
        T_FEQ(q.y * py, roundf(q.y * py), 0.01f);
    }
}

TEST(renderer_font_raster, a_glyph_draws_one_texel_to_one_screen_pixel) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;

    fb_use_fonts(frs_fonts, 1);
    R_SetFontFallbacks(NULL, 0);
    font_test_scene = (rect_t){ 0.0f, 0.0f, 0.8f, 0.6f };
    /* A 25.6 px em (26 whole), then a 38.4 px one (38): the page bakes again for the new screen. */
    frs_check_one_to_one(1280, 960);
    T_EQ(font_test_texels[0].height, 19); /* the box's 700 units at the 26 px em: 18.2, rounded out to whole pixels */
    frs_check_one_to_one(1920, 1440);
    T_EQ(font_test_texels[0].height, 27); /* 26.6 at the 38 px em */
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
}
