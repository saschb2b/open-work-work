/* test_net_brief_tooltip.c — with Enhanced Tooltips off (cl_enhanced_tooltips 0) a tooltip is a small box beside the
 * hovered frame, as 1.29.2 draws one (issue #778): its bottom-left on the frame's top-right, moved left or down only as
 * far as it must to stay on the screen. Measured at 800x600 (UI units, 1 px = 0.001): Train Footman's button
 * 618..656 x 462..500 put its box at 658..738 x 438..465; the Ankh's slot 554..589 x 485..520 at 589..727 x 441..485;
 * Set Rally Point at the card's right edge, 750..788 x 513..550, at 718..798 x 493..509
 * (docs/gameplay-and-sound-options.md#enhanced-tooltips). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

#define BT_EPS 0.0005f // UI units; half a pixel at 800x600

static struct {
    rect_t source;
    vec2_t size, canvas;
    vec2_t want; /* the box's top-left */
} const bt_rows[] = {
    { { 0.618f, 0.462f, 0.038f, 0.038f }, { 0.080f, 0.027f }, { 0.800f, 0.600f }, { 0.656f, 0.435f } },
    { { 0.554f, 0.485f, 0.035f, 0.035f }, { 0.138f, 0.044f }, { 0.800f, 0.600f }, { 0.589f, 0.441f } },
    /* the right edge: moved left until it fits */
    { { 0.750f, 0.513f, 0.038f, 0.037f }, { 0.080f, 0.016f }, { 0.800f, 0.600f }, { 0.720f, 0.497f } },
    /* a wide screen's canvas is wider: no move */
    { { 0.750f, 0.513f, 0.038f, 0.037f }, { 0.080f, 0.016f }, { 1.067f, 0.600f }, { 0.788f, 0.497f } },
    /* the top edge: moved down until it fits */
    { { 0.005f, 0.005f, 0.035f, 0.035f }, { 0.120f, 0.040f }, { 0.800f, 0.600f }, { 0.040f, 0.000f } },
};

TEST(client_screen, brief_tooltip_sits_beside_its_frame) {
    FOR_LOOP(i, sizeof(bt_rows) / sizeof(*bt_rows)) {
        rect_t const box = CL_BriefTooltipRect(&bt_rows[i].source, bt_rows[i].size, bt_rows[i].canvas);
        T_ASSERT(fabsf(box.x - bt_rows[i].want.x) < BT_EPS);
        T_ASSERT(fabsf(box.y - bt_rows[i].want.y) < BT_EPS);
        T_ASSERT(fabsf(box.w - bt_rows[i].size.x) < BT_EPS);
        T_ASSERT(fabsf(box.h - bt_rows[i].size.y) < BT_EPS);
    }
}
