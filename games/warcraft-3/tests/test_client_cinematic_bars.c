/*
 * test_client_cinematic_bars.c — the two bars of a cutscene as 1.29.2 draws them (#2978). Their texture is see-through
 * and stands on black, because the world is drawn only between them; ours kept the world behind them, since the black
 * bands went with the console a cutscene hides. The bars also reach past both window sides by their border's corner
 * size, so the corners never show, and count their stones from the HUD root's left side.
 */
#include "test.h"
#include "../../client/client.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

static rect_t cbar_fill[4];
static uint32_t cbar_fills;
static drawBackdrop_t cbar_drawn;

static void cbar_count(rect_t const *rect, color32_t color) {
    T_EQ(color.a, 255); T_EQ(color.r + color.g + color.b, 0);
    if (cbar_fills < 4) cbar_fill[cbar_fills] = *rect;
    cbar_fills++;
}

static void cbar_capture(drawBackdrop_t const *bd) { cbar_drawn = *bd; }

/* A cutscene's view: the bars' layer is written, the console hidden (ShowInterface(false)). */
static void cbar_view(uint32_t width, uint32_t height) {
    static uint32_t const empty_layout = 0;
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_POLICY);
    test_client_stubs_set_window_size(width, height);
    cl.viewDef.viewport = MAKE(rect_t, 0, 0.13f / 0.6f, 1, 0.45f / 0.6f);
    cl.viewDef.rdflags = RDF_FILL_SCISSOR;
    FOR_LOOP(layer, MAX_LAYOUT_LAYERS) SCR_ClearLayoutLayer(layer);
    SCR_SetLayoutLayer(LAYER_CONSOLE, (handle_t)&empty_layout);
    SCR_SetLayoutLayer(LAYER_CINEMATIC, (handle_t)&empty_layout);
    cl.playerstate.uiflags = 1u << LAYER_CONSOLE;
    re.DrawFill = cbar_count;
    cbar_fills = 0;
}

static void cbar_done(void) {
    cl.playerstate.uiflags = 0;
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
    SCR_ClearLayoutLayer(LAYER_CINEMATIC);
    test_client_stubs_init();
}

/* Black from the window's top to 0.02 and from 0.47 to its bottom, across the whole width, not only the HUD root's. */
TEST(client_cinematic_bars, the_bars_stand_on_black_over_the_whole_width) {
    static uint32_t const sizes[][2] = { { 1024, 768 }, { 1280, 720 } };
    FOR_LOOP(i, 2) {
        cbar_view(sizes[i][0], sizes[i][1]);
        SCR_DrawWorldMask();
        T_EQ(cbar_fills, 2u);
        T_FEQ(cbar_fill[0].x, 0.f, .0001f); T_FEQ(cbar_fill[0].w, SCR_UICanvasWidth(), .0001f);
        T_FEQ(cbar_fill[0].y, 0.f, .0001f); T_FEQ(cbar_fill[0].h, .02f, .0001f);
        T_FEQ(cbar_fill[1].x, 0.f, .0001f); T_FEQ(cbar_fill[1].w, SCR_UICanvasWidth(), .0001f);
        T_FEQ(cbar_fill[1].y, .47f, .0001f); T_FEQ(cbar_fill[1].h, .13f, .0001f);
    }
    cbar_done();
}

/* The normal interface hides the bars' layer, which stays written: the bands are the console's again. */
TEST(client_cinematic_bars, the_interface_takes_the_bands_back_to_the_hud_root) {
    cbar_view(1280, 720);
    cl.playerstate.uiflags = 1u << LAYER_CINEMATIC;
    SCR_DrawWorldMask();
    T_EQ(cbar_fills, 2u);
    T_FEQ(cbar_fill[0].w, SCR_LayoutSceneRect().w, .0001f);
    T_ASSERT(cbar_fill[0].w < SCR_UICanvasWidth() - .1f);
    cbar_done();
}

TEST(client_cinematic_bars, the_corners_lie_outside_the_window) {
    uiBackdrop_t const art = { .Background = 2, .EdgeFile = 3, .CornerSize = .04f, .BackgroundSize = .256f };
    uiFrame_t frame = { .flags = { .type = FT_BACKDROP }, .buffer = { (void *)&art, sizeof(art) } };
    cbar_view(1280, 720);
    cl.pics[2] = (texture_t *)(uintptr_t)2, cl.pics[3] = (texture_t *)(uintptr_t)3;
    re.DrawBackdrop = cbar_capture;
    float const width = SCR_UICanvasWidth();
    rect_t const screen = { 0, 0, width, .0275f };

    frame.flagsvalue |= UIFLAG_EXTEND_WIDESCREEN_X;
    SCR_LayoutDrawBackdrop(&frame, &screen);
    T_FEQ(cbar_drawn.screen.x, -.04f, .0001f); T_FEQ(cbar_drawn.screen.w, width + .08f, .0001f);
    T_FEQ(cbar_drawn.screen.y, 0.f, .0001f); T_FEQ(cbar_drawn.screen.h, .0275f, .0001f);
    T_FEQ(cbar_drawn.span, (width + UI_BASE_WIDTH) / 2 + .04f, .0001f); /* 0.973: 22.3 stones across 1280 px */

    /* Every other backdrop keeps its rectangle and counts its own width. */
    frame.flagsvalue &= ~(uint32_t)UIFLAG_EXTEND_WIDESCREEN_X;
    SCR_LayoutDrawBackdrop(&frame, &screen);
    T_FEQ(cbar_drawn.screen.x, 0.f, .0001f); T_FEQ(cbar_drawn.screen.w, width, .0001f);
    T_FEQ(cbar_drawn.span, 0.f, .0001f);
    cl.pics[2] = cl.pics[3] = NULL;
    cbar_done();
}
