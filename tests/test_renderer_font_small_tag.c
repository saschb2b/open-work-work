/* Battle Tanks uses a height of 0.0085 for its overhead label. The pen advanced at an 8 px em on
 * a 960-line screen, but the renderer clamped the glyphs to a 14 px em and drew letters over each other. */
#include "tests/test_font_build.h"

extern rect_t font_test_scene, font_test_quads[64];
extern uint32_t font_test_quad_count;

static fbFont_t fst_fonts[] = {
    { "small-tag.ttf", { 'A' }, 640, 800 },
};

TEST(renderer_font_small_tag, glyphs_fit_the_reference_steps_at_five_font_units) {
    size2_t const saved_size = tr.drawableSize;
    rect_t const saved_scene = font_test_scene;
    float const px = 960 / 0.6f;
    fb_use_fonts(fst_fonts, 1);
    R_SetFontFallbacks(NULL, 0);
    R_SetTextStepReference(30);
    tr.drawableSize = (size2_t){ 1280, 960 };
    font_test_scene = (rect_t){ 0, 0, 0.8f, 0.6f };
    font_t *font = R_LoadFont(fst_fonts[0].name, 5);
    drawText_t const tag = { .font = font, .text = "AA", .rect = { 0, 0, 1, 1 }, .color = COLOR32_WHITE,
                             .flags = DRAW_REFERENCE_STEPS, .stepEm = 0.0085f * 0.6f };
    font_test_quad_count = 0;
    R_DrawText(&tag);
    T_EQ(font_test_quad_count, 2);
    /* A's 50..450 box at the 48 px reference is 20 px wide. At 8 px its pen steps 3 px
     * and its own bitmap rounds out to 4 by 6. The old 14 px em painted 7 by 10. */
    T_FEQ((font_test_quads[1].x - font_test_quads[0].x) * px, 3, 0.01f);
    T_FEQ(font_test_quads[0].w * px, 4, 0.01f);
    T_FEQ(font_test_quads[0].h * px, 6, 0.01f);
    T_ASSERT(R_LoadFont(fst_fonts[0].name, 9) != font);
    T_ASSERT(R_LoadFont(fst_fonts[0].name, 5) == font);
    R_SetTextStepReference(0);
    tr.drawableSize = saved_size;
    font_test_scene = saved_scene;
}
