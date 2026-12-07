/*
 * test_client_canvas_ultrawide.c — UIFLAG_REPEAT_WIDESCREEN_X: side tiles beside the centred HUD root repeat out to
 * the window edges at their authored width, so the console reaches any aspect without a gap and without stretching
 * (docs/architecture/ui-canvas.md).
 */
#include "test.h"
#include "../../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void SCR_DrawLayout(void);
void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

#define TILE_W 0.256f // UI scene units; retail ConsoleTexture05/06 width, hung this far outside the 4:3 root
#define SIDE_PIC 2 // cl.pics slot; the side tiles' image, so their draws can be told from the 4:3 tiles'

static struct { rect_t screen, uv; } side_draws[64]; // a 0.032-wide classic pillar needs 21 copies per side at 32:9
static uint32_t side_count;
static int fake_pics[3]; // stand-ins for texture_t: only their addresses are compared

static void capture_draw(drawImage_t const *image) {
    if (image->texture != cl.pics[SIDE_PIC] || side_count == sizeof(side_draws) / sizeof(*side_draws)) return;
    side_draws[side_count].screen = image->screen;
    side_draws[side_count++].uv = image->uv;
}

/* The unflagged 4:3 tiles draw through re.DrawImage; they are not what these tests measure. */
static void ignore_draw(texture_t const *texture, rect_t const *screen, rect_t const *uv, color32_t color) {
    (void)texture; (void)screen; (void)uv; (void)color;
}

static void write_tile(sizeBuf_t *msg, uint32_t number, int edge, float offset, uint32_t pic, uint32_t flags) {
    uiFrame_t empty = {0};
    uiFrame_t frame = { .number = number, .flags.type = FT_TEXTURE, .size = {TILE_W, 0.176f},
                        .tex = { .index = pic, .coord = {0, 0xff, 0, 0xff} } };
    frame.flagsvalue |= flags;
    frame.points.x[edge] = MAKE(uiFramePoint_t, .used = 1, .targetPos = edge, .offset = (int16_t)(offset * UI_FRAMEPOINT_SCALE));
    frame.points.y[FPP_MAX] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MAX);
    MSG_WriteDeltaUIFrame(msg, &empty, &frame, true);
    MSG_WriteByte(msg, 0);
}

/* Retail 1.29+ console as the game writes it for a wide client: 4:3 tiles on the root edges and the seamless side
 * tiles hanging TILE_W outside them, flagged to repeat. */
static void parse_console(void) {
    uint8_t packet[1024]; sizeBuf_t msg;
    SZ_Init(&msg, packet, sizeof(packet));
    MSG_WriteByte(&msg, LAYER_CONSOLE);
    write_tile(&msg, 1, FPP_MIN, 0.0f, 1, 0);
    write_tile(&msg, 2, FPP_MAX, 0.0f, 1, 0);
    write_tile(&msg, 3, FPP_MIN, -TILE_W, SIDE_PIC, UIFLAG_REPEAT_WIDESCREEN_X);
    write_tile(&msg, 4, FPP_MAX, TILE_W, SIDE_PIC, UIFLAG_REPEAT_WIDESCREEN_X);
    MSG_WriteLong(&msg, 0); MSG_WriteShort(&msg, 0);
    CL_ParseLayout(&msg);
}

static void draw_console(uint32_t width, uint32_t height) {
    test_client_stubs_init();
    re.DrawImageEx = capture_draw;
    re.DrawImage = ignore_draw;
    FOR_LOOP(i, 3) cl.pics[i] = (texture_t const *)&fake_pics[i];
    cl.playerstate.uiflags = 0;
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    test_client_stubs_set_window_size(width, height);
    parse_console();
    side_count = 0;
    SCR_DrawLayout();
}

/* Total side-tile width drawn on one side of the root, after checking that no copy is stretched: each copy shows
 * exactly its own share of the image (uv width over screen width is one image per TILE_W). */
static float side_extent(bool left, float *outer) {
    float root_mid = SCR_LayoutSceneRect().x + 0.4f, total = 0.0f;
    *outer = left ? 1e9f : -1e9f;
    FOR_LOOP(i, side_count) {
        rect_t const s = side_draws[i].screen;
        if ((s.x < root_mid) != left) continue;
        T_FEQ(side_draws[i].uv.w / s.w, 1.0f / TILE_W, 0.001f);
        total += s.w;
        *outer = left ? MIN(*outer, s.x) : MAX(*outer, s.x + s.w);
    }
    return total;
}

TEST(client_canvas_ultrawide, side_tiles_repeat_to_the_edges_of_a_32_9_window) {
    float outer;
    draw_console(3840, 1080);
    rect_t const root = SCR_LayoutSceneRect();
    float const scene = CL_Canvas()->scene.w;
    T_FEQ(root.x, (scene - 0.8f) * 0.5f, 0.0001f);
    T_FEQ(side_extent(true, &outer), root.x, 0.0001f);
    T_FEQ(outer, 0.0f, 0.0001f);
    T_FEQ(side_extent(false, &outer), root.x, 0.0001f);
    T_FEQ(outer, scene, 0.0001f);
    /* 0.667 units per side: two whole copies and a cut one, the cut one at the window edge. */
    T_EQ(side_count, 6);
    T_ASSERT(SCR_LayoutHitTest(1, 1079) && SCR_LayoutHitTest(3839, 1079));
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}

/* The cut copy at the outer edge keeps the half that continues its inner neighbour: the image's right part on the
 * left side, its left part on the right side. */
TEST(client_canvas_ultrawide, the_outermost_copy_keeps_the_part_next_to_its_neighbour) {
    draw_console(3840, 1080);
    FOR_LOOP(i, side_count) {
        rect_t const s = side_draws[i].screen, uv = side_draws[i].uv;
        if (s.w > TILE_W - 0.0001f) {
            T_FEQ(uv.x, 0.0f, 0.0001f); T_FEQ(uv.w, 1.0f, 0.0001f);
        } else if (s.x < 0.0001f) {
            T_FEQ(uv.x + uv.w, 1.0f, 0.0001f);
        } else {
            T_FEQ(uv.x, 0.0f, 0.0001f);
        }
    }
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}

/* Classic data takes the same policy as retail (the game's default): the 4:3 root stays undistorted at 32:9, and
 * the game's mirrored right side tile (TexCoord running right to left) repeats with every copy mirrored the same
 * way, the cut one keeping the part next to its neighbour. */
TEST(client_canvas_ultrawide, default_policy_centres_the_root_and_repeats_mirrored_tiles) {
    uint8_t packet[1024]; sizeBuf_t msg;
    uiFrame_t empty = {0};
    uiFrame_t side = { .number = 1, .flags.type = FT_TEXTURE, .size = {0.032f, 0.176f},
                       .tex = { .index = SIDE_PIC, .coord = {209, 177, 79, 0xff} } };
    test_client_stubs_init();
    re.DrawImageEx = capture_draw;
    FOR_LOOP(i, 3) cl.pics[i] = (texture_t const *)&fake_pics[i];
    cl.playerstate.uiflags = 0;
    test_client_stubs_set_window_size(3840, 1080);
    T_EQ(CL_Canvas()->policy, UI_CANVAS_POLICY);
    T_EQ(UI_CANVAS_POLICY, UI_CANVAS_EXPAND_CENTER);
    T_FEQ(SCR_LayoutSceneRect().w, 0.8f, 0.0001f);
    side.flagsvalue |= UIFLAG_REPEAT_WIDESCREEN_X;
    side.points.x[FPP_MIN] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MAX);
    side.points.y[FPP_MAX] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MAX);
    SZ_Init(&msg, packet, sizeof(packet));
    MSG_WriteByte(&msg, LAYER_CONSOLE);
    MSG_WriteDeltaUIFrame(&msg, &empty, &side, true);
    MSG_WriteByte(&msg, 0);
    MSG_WriteLong(&msg, 0); MSG_WriteShort(&msg, 0);
    CL_ParseLayout(&msg);
    side_count = 0;
    SCR_DrawLayout();
    float const start = 209.0f / 255.0f, span = (177.0f - 209.0f) / 255.0f, root_x = SCR_LayoutSceneRect().x;
    float drawn = 0.0f;
    T_ASSERT(side_count > 2);
    FOR_LOOP(i, side_count) {
        T_FEQ(side_draws[i].uv.x, start, 0.0001f);
        T_FEQ(side_draws[i].uv.w / side_draws[i].screen.w, span / 0.032f, 0.001f);
        drawn += side_draws[i].screen.w;
    }
    T_FEQ(drawn, CL_Canvas()->scene.w - root_x - 0.8f, 0.0001f);
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}

/* Up to about 2.19:1 the authored tiles already reach the edges: each side draws one tile at its authored rect. */
TEST(client_canvas_ultrawide, side_tiles_keep_their_authored_rect_up_to_their_reach) {
    size2_t sizes[] = { {1920,1080}, {2560,1200} };
    FOR_LOOP(n, sizeof(sizes) / sizeof(*sizes)) {
        float outer;
        draw_console(sizes[n].width, sizes[n].height);
        rect_t const root = SCR_LayoutSceneRect();
        T_EQ(side_count, 2);
        T_FEQ(side_extent(true, &outer), TILE_W, 0.0001f);
        T_FEQ(outer, root.x - TILE_W, 0.0001f);
        T_FEQ(side_extent(false, &outer), TILE_W, 0.0001f);
        T_FEQ(outer, root.x + 0.8f + TILE_W, 0.0001f);
        SCR_ClearLayoutLayer(LAYER_CONSOLE);
    }
}
