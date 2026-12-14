/*
 * test_client_canvas_ultrawide.c — a window wider than the HUD root shows the world beside the centred console:
 * the world view fills the window (RDF_FILL_SCISSOR), only the root's bands outside the camera image stay black,
 * and a selection marquee beside the console is not clamped by it (docs/architecture/ui-canvas.md).
 */
#include "test.h"
#include "../../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

#define IMAGE_Y 0.22f // window fraction; V_RenderView's camera image starts this far above the window bottom
#define IMAGE_H 0.76f // window fraction; V_RenderView's camera image height

static rect_t fills[4];
static uint32_t fill_count;

static void capture_fill(rect_t const *rect, color32_t color) {
    T_EQ(color.a, 255); T_EQ(color.r, 0);
    if (fill_count < sizeof(fills) / sizeof(*fills)) fills[fill_count] = *rect;
    fill_count++;
}

static void parse_console_tile(void);

/* The world view V_RenderView hands the renderer while a map plays, under a console (the mask backs its holes). */
static void world_view(uint32_t width, uint32_t height) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_POLICY);
    test_client_stubs_set_window_size(width, height);
    cl.viewDef.viewport = MAKE(rect_t, 0, IMAGE_Y, 1, IMAGE_H);
    cl.viewDef.scissor = MAKE(rect_t, 0, 0, 1, 1);
    cl.viewDef.rdflags = RDF_FILL_SCISSOR;
    cl.playerstate.uiflags = 0;
    parse_console_tile();
    re.DrawFill = capture_fill;
    fill_count = 0;
}

/* WC3's policy centres the 4:3 root; at 32:9 the mask covers the root's columns only, above and below the camera
 * image, and leaves the sides to the world. */
TEST(client_canvas_ultrawide, world_mask_covers_only_the_hud_roots_bands) {
    world_view(3840, 1080);
    rect_t const root = SCR_LayoutSceneRect();
    T_EQ(UI_CANVAS_POLICY, UI_CANVAS_EXPAND_CENTER);
    T_FEQ(root.w, 0.8f, 0.0001f);
    T_ASSERT(root.x > 0.6f);
    SCR_DrawWorldMask();
    T_EQ(fill_count, 2);
    FOR_LOOP(i, 2) {
        T_FEQ(fills[i].x, root.x, 0.0001f);
        T_FEQ(fills[i].w, 0.8f, 0.0001f);
    }
    T_FEQ(fills[0].y, 0.0f, 0.0001f);
    T_FEQ(fills[0].h, (1.0f - IMAGE_Y - IMAGE_H) * UI_BASE_HEIGHT, 0.0001f);
    T_FEQ(fills[1].y, (1.0f - IMAGE_Y) * UI_BASE_HEIGHT, 0.0001f);
    T_FEQ(fills[1].y + fills[1].h, UI_BASE_HEIGHT, 0.0001f);
}

/* At 4:3 the root is the whole scene: the mask is the full-width black the world never drew there before. */
TEST(client_canvas_ultrawide, world_mask_spans_a_four_by_three_window) {
    world_view(1024, 768);
    SCR_DrawWorldMask();
    T_EQ(fill_count, 2);
    T_FEQ(fills[1].x, 0.0f, 0.0001f);
    T_FEQ(fills[1].w, 0.8f, 0.0001f);
}

/* Views that do not fill their scissor (the menu background, a world not yet loaded) get no mask. */
TEST(client_canvas_ultrawide, world_mask_waits_for_a_filled_world_view) {
    world_view(3840, 1080);
    cl.viewDef.rdflags = 0;
    SCR_DrawWorldMask();
    T_EQ(fill_count, 0);
}

/* A 4:3 console tile at the root's left edge, as ConsoleUI.fdf authors ConsoleTexture01. */
static void parse_console_tile(void) {
    uint8_t packet[256]; sizeBuf_t msg;
    uiFrame_t empty = {0}, tile = { .number = 1, .flags.type = FT_TEXTURE, .size = {0.256f, 0.176f} };
    tile.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MIN);
    tile.points.y[FPP_MAX] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MAX);
    SZ_Init(&msg, packet, sizeof(packet));
    MSG_WriteByte(&msg, LAYER_CONSOLE);
    MSG_WriteDeltaUIFrame(&msg, &empty, &tile, true);
    MSG_WriteByte(&msg, 0);
    MSG_WriteLong(&msg, 0); MSG_WriteShort(&msg, 0);
    CL_ParseLayout(&msg);
}

/* A marquee dragged down beside the console runs to the window bottom over the world; the same drag over the
 * console's columns still stops at the tile's top. */
TEST(client_canvas_ultrawide, selection_beside_the_console_is_not_clamped) {
    world_view(3840, 1080);
    cl.playerstate.uiflags = 0;
    parse_console_tile();
    float const scale = 3840.0f / CL_Canvas()->scene.w, tile_top = UI_BASE_HEIGHT - 0.176f;
    float const inside = (SCR_LayoutSceneRect().x + 0.1f) * scale;
    rect_t beside = { 100.0f, 300.0f, 50.0f, 770.0f }, over = { inside, 300.0f, 50.0f, 770.0f };
    SCR_LayoutClampSelectionRect(&beside);
    SCR_LayoutClampSelectionRect(&over);
    T_FEQ(beside.h, 770.0f, 0.01f);
    T_FEQ(over.y + over.h, tile_top / UI_BASE_HEIGHT * 1080.0f, 1.0f);
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}
