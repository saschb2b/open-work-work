/*
 * test_client_text_shadow.c — a label's shadow offset counts in screen widths and heights, as 1.29.2 takes an FDF
 * FontShadowOffset: 0.002 lay 3 by 2 pixels off at 1600x1200 and 2 by 2 at 1024x768, 0.001 lay 2 by 1 (#2987,
 * docs/ui-authoring.md). Taken as UI units it was 4 by 4, and a title stood in front of its own ghost.
 */
#include "test.h"
#include "../../client/client.h"

void test_client_stubs_init(void);

/* The shadow of a label with this FDF offset, in pixels of a screen this wide. */
static vec2_t tcs_pixels(float offset, float width) {
    uiFrame_t frame = { .number = 1, .flags = { .type = FT_STRING }, .color = COLOR32_WHITE };
    uiLabel_t label = { .shadowx = (int16_t)(offset * UI_FRAMEPOINT_SCALE), .shadow = { .a = 255 },
                        .shadowy = (int16_t)(-offset * UI_FRAMEPOINT_SCALE) };
    test_client_stubs_init();
    drawText_t const text = SCR_GetDrawText(&frame, 0.1f, "Scores", &label);
    return MAKE(vec2_t, text.shadowOffset.x * width / UI_BASE_WIDTH, text.shadowOffset.y * width / UI_BASE_WIDTH);
}

TEST(client_layout, a_labels_shadow_counts_in_screen_widths_and_heights) {
    vec2_t const title = tcs_pixels(0.002f, 1600), row = tcs_pixels(0.001f, 1600), small = tcs_pixels(0.002f, 1024);
    T_FEQ(title.x, 3.2f, 0.06f); /* the renderer puts it on whole pixels: 3 and 2 */
    T_FEQ(title.y, 2.4f, 0.06f);
    T_FEQ(row.x, 1.6f, 0.06f);
    T_FEQ(row.y, 1.2f, 0.06f);
    T_FEQ(small.x, 2.05f, 0.06f);
    T_FEQ(small.y, 1.54f, 0.06f);
}
