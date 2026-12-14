/*
 * test_client_canvas_mask_console.c — the HUD root's black bands back the console's transparent holes, so they draw
 * only while a console layer is shown (#1344). A replay watched through a computer's perspective has no HUD (the
 * recorder drops its layouts, docs/architecture/replays.md#computer-players), and the bands were drawn anyway: black
 * boxes above and below the camera image where the world showed beside them.
 */
#include "test.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

static uint32_t mskc_fills;

static void mskc_count(rect_t const *rect, color32_t color) {
    (void)rect, (void)color;
    mskc_fills++;
}

/* The world view V_RenderView hands the renderer at 1280x720, with no layer authored, as CL_ReplayReset leaves it. */
static void mskc_world_view(void) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_POLICY);
    test_client_stubs_set_window_size(1280, 720);
    cl.viewDef.viewport = MAKE(rect_t, 0, 0.22f, 1, 0.76f);
    cl.viewDef.rdflags = RDF_FILL_SCISSOR;
    cl.playerstate.uiflags = 0;
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    re.DrawFill = mskc_count;
    mskc_fills = 0;
}

/* A computer's perspective: nothing is authored and nothing hidden, and the world fills the whole window. */
TEST(client_canvas_mask_console, no_console_leaves_the_world_unmasked) {
    mskc_world_view();
    SCR_DrawWorldMask();
    T_EQ(mskc_fills, 0);
}

/* A human's perspective or a game: the console is shown and its holes are backed; hidden, it takes them along. */
TEST(client_canvas_mask_console, a_shown_console_keeps_its_backing) {
    static uint32_t const empty_layout = 0;
    mskc_world_view();
    SCR_SetLayoutLayer(LAYER_CONSOLE, (handle_t)&empty_layout);
    SCR_DrawWorldMask();
    T_EQ(mskc_fills, 2);
    cl.playerstate.uiflags = 1u << LAYER_CONSOLE;
    mskc_fills = 0;
    SCR_DrawWorldMask();
    T_EQ(mskc_fills, 0);
    cl.playerstate.uiflags = 0;
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}
