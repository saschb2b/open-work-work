#include "test.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

static uint32_t mask_fills;

static void count_mask(rect_t const *rect, color32_t color) {
    (void)rect;
    (void)color;
    mask_fills++;
}

TEST(client_canvas_mask, hidden_background_leaves_the_filled_world_visible) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_POLICY);
    test_client_stubs_set_window_size(1280, 720);
    cl.viewDef.viewport = MAKE(rect_t, 0, 0.22f, 1, 0.76f);
    cl.viewDef.rdflags = RDF_FILL_SCISSOR;
    re.DrawFill = count_mask;
    mask_fills = 0;
    cl.playerstate.uiflags = 1u << LAYER_BACKGROUND;
    SCR_DrawWorldMask();
    T_EQ(mask_fills, 0);
    cl.playerstate.uiflags = 0;
    SCR_DrawWorldMask();
    T_EQ(mask_fills, 2);
}
