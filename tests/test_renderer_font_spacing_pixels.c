/* Portrait labels at 1024x768 (#1083). Synthetic boxes with the same edges as three measured digits. */
#include "tests/test_font_build.h"

extern rect_t font_test_scene, font_test_quads[64];
extern uint32_t font_test_quad_count;

static fbFont_t fp_fonts[] = {
    { "edge.ttf", { 'A' }, 640, 800, .left = 71, .width = 499 },
    { "middle.ttf", { 'A' }, 640, 800, .left = 61, .width = 501 },
    { "wide.ttf", { 'A' }, 640, 800, .left = 45, .width = 547 },
};

TEST(renderer_font_spacing, label_steps_use_whole_em_and_subpixel_edges) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    float const pixel = 0.8f / 1024;
    int const steps[] = { 7, 8, 9 };

    fb_use_fonts(fp_fonts, 3);
    R_SetFontFallbacks(NULL, 0);
    tr.drawableSize = (size2_t){ 1024, 768 };
    font_test_scene = (rect_t){ 0, 0, 0.8f, 0.6f };
    FOR_LOOP(i, 3) {
        drawText_t dt = { .font = R_LoadFont(fp_fonts[i].name, 11), .text = "AA",
                          .rect = { 0, 0, 1, 1 }, .color = COLOR32_WHITE };
        T_FEQ(R_GetTextSize(&dt).x, 2 * steps[i] * pixel, 0.00001f);
        font_test_quad_count = 0;
        R_DrawText(&dt);
        T_EQ(font_test_quad_count, 2);
        T_FEQ(font_test_quads[1].x - font_test_quads[0].x, steps[i] * pixel, 0.00001f);
    }
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
}
