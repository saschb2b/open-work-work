/*
 * test_client_canvas.c — client UI canvas: policy resolution, pointer/layout agreement, renderer push, and a
 * window that never reaches the server (docs/architecture/ui-canvas.md).
 */
#include "test.h"
#include "../../client/ui_layout.h"

void CL_ParseLayout(sizeBuf_t *msg);
void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);
rect_t test_client_stubs_ui_scene(void);
extern char test_forwarded_command[128];

static bool rect_eq(rect_t a, rect_t b) {
    return fabsf(a.x - b.x) < 0.0001f && fabsf(a.y - b.y) < 0.0001f &&
           fabsf(a.w - b.w) < 0.0001f && fabsf(a.h - b.h) < 0.0001f;
}

/* Console tile anchored on x edge `edge` with an authored offset; retail hangs its wide tiles 0.256 outside
 * the root. */
static void write_console_tile(sizeBuf_t *msg, uint32_t number, int edge, float offset) {
    uiFrame_t empty = {0};
    uiFrame_t frame = { .number = number, .flags.type = FT_TEXTURE, .size = {0.256f, 0.176f} };
    int16_t wire = (int16_t)(offset * UI_FRAMEPOINT_SCALE);
    frame.points.x[edge] = MAKE(uiFramePoint_t, .used = 1, .targetPos = edge, .offset = wire);
    frame.points.y[FPP_MAX] = MAKE(uiFramePoint_t, .used = 1, .targetPos = FPP_MAX);
    MSG_WriteDeltaUIFrame(msg, &empty, &frame, true);
    MSG_WriteByte(msg, 0);
}

/* Retail 1.30+ console: 4:3 tiles on both root edges plus extension tiles hanging outside the root. */
static void parse_retail_console(void) {
    uint8_t packet[1024]; sizeBuf_t msg;
    SZ_Init(&msg, packet, sizeof(packet));
    MSG_WriteByte(&msg, LAYER_CONSOLE);
    write_console_tile(&msg, 1, FPP_MIN, 0.0f);
    write_console_tile(&msg, 2, FPP_MAX, 0.0f);
    write_console_tile(&msg, 3, FPP_MIN, -0.256f);
    write_console_tile(&msg, 4, FPP_MAX, 0.256f);
    MSG_WriteLong(&msg, 0); MSG_WriteShort(&msg, 0);
    CL_ParseLayout(&msg);
}

TEST(client_canvas, stretch_policy_keeps_the_authored_scene_at_every_aspect) {
    size2_t sizes[] = { {1024,768}, {1920,1200}, {1920,1080}, {3440,1440}, {720,1280}, {1024,768} };
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    FOR_LOOP(i, sizeof(sizes) / sizeof(sizes[0])) {
        test_client_stubs_set_window_size(sizes[i].width, sizes[i].height);
        uiCanvas_t const *canvas = CL_Canvas();
        vec2_t corner = SCR_ScreenToUI(sizes[i].width, sizes[i].height);
        T_ASSERT(rect_eq(canvas->scene, MAKE(rect_t, 0, 0, 0.8f, 0.6f)));
        T_ASSERT(rect_eq(SCR_LayoutSceneRect(), canvas->scene));
        T_ASSERT(rect_eq(test_client_stubs_ui_scene(), canvas->scene));
        T_FEQ(SCR_UICanvasWidth(), 0.8f, 0.0001f);
        T_FEQ(corner.x, 0.8f, 0.0001f); T_FEQ(corner.y, 0.6f, 0.0001f);
    }
}

TEST(client_canvas, expand_center_widens_the_scene_and_centers_the_hud_root) {
    struct { size2_t size; float width, root_x; } cases[] = {
        { {1024,768}, 0.8f, 0.0f },
        { {1280,1024}, 0.8f, 0.0f },
        { {720,1280}, 0.8f, 0.0f },
        { {1920,1200}, 0.96f, 0.08f },
        { {1280,720}, 1.0666667f, 0.1333333f },
        { {2560,1080}, 1.4222222f, 0.3111111f },
        { {3840,1080}, 2.1333334f, 0.6666667f },
    };
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        test_client_stubs_set_window_size(cases[i].size.width, cases[i].size.height);
        uiCanvas_t const *canvas = CL_Canvas();
        vec2_t middle = SCR_ScreenToUI(cases[i].size.width / 2, cases[i].size.height / 2);
        T_ASSERT(rect_eq(canvas->scene, MAKE(rect_t, 0, 0, cases[i].width, 0.6f)));
        T_ASSERT(rect_eq(canvas->root, MAKE(rect_t, cases[i].root_x, 0, 0.8f, 0.6f)));
        T_ASSERT(rect_eq(SCR_LayoutSceneRect(), canvas->root));
        T_ASSERT(rect_eq(test_client_stubs_ui_scene(), canvas->scene));
        T_FEQ(middle.x, cases[i].width * 0.5f, 0.0001f); T_FEQ(middle.y, 0.3f, 0.0001f);
    }
}

TEST(client_canvas, expand_policy_gives_the_hud_root_the_whole_widened_scene) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND);
    test_client_stubs_set_window_size(1280, 720);
    T_ASSERT(rect_eq(CL_Canvas()->scene, MAKE(rect_t, 0, 0, 1.0666667f, 0.6f)));
    T_ASSERT(rect_eq(SCR_LayoutSceneRect(), CL_Canvas()->scene));
}

TEST(client_canvas, zero_sized_window_keeps_the_last_canvas) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    test_client_stubs_set_window_size(1280, 720);
    uiCanvas_t before = *CL_Canvas();
    test_client_stubs_set_window_size(0, 0);
    test_client_stubs_set_window_size(1280, 0);
    T_ASSERT(rect_eq(CL_Canvas()->scene, before.scene));
    T_EQ(CL_Canvas()->window.width, 1280); T_EQ(CL_Canvas()->window.height, 720);
    T_FEQ(SCR_ScreenToUI(1280, 720).x, before.scene.w, 0.0001f);
}

/* Retail tiles cover 0.8 + 2 * 0.256 = 1.312 scene units, so extension chrome reaches the window edge up to
 * about 2.19:1; a 21:9 window keeps the authored gap beyond the tiles, exactly like retail 1.30+. */
TEST(client_canvas, console_edges_capture_input_under_both_policies) {
    size2_t sizes[] = { {1024,768}, {1920,1200}, {1920,1080}, {2560,1200}, {1024,768} };
    UICANVASPOLICY policies[] = { UI_CANVAS_STRETCH, UI_CANVAS_EXPAND_CENTER };
    test_client_stubs_init();
    cl.playerstate.uiflags = 0;
    parse_retail_console();
    FOR_LOOP(p, 2) {
        test_client_stubs_set_canvas_policy(policies[p]);
        FOR_LOOP(i, sizeof(sizes) / sizeof(sizes[0])) {
            int w = sizes[i].width, h = sizes[i].height;
            test_client_stubs_set_window_size(w, h);
            T_ASSERT(SCR_LayoutHitTest(1, h - 1));
            T_ASSERT(SCR_LayoutHitTest(w - 1, h - 1));
            T_ASSERT(SCR_LayoutHitTest(w / 10, h * 9 / 10));
            T_ASSERT(SCR_LayoutHitTest(w * 9 / 10, h * 9 / 10));
            T_ASSERT(!SCR_LayoutHitTest(w / 2, h / 2));
            T_ASSERT(!SCR_LayoutHitTest(w / 2, h - 1));
        }
    }
    /* Under the stretched policy the extension tiles sit outside the scene: only the 4:3 tiles are reachable. */
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    test_client_stubs_set_window_size(3440, 1440);
    T_ASSERT(SCR_LayoutHitTest(1, 1439) && SCR_LayoutHitTest(3439, 1439));
    /* Under the centered policy the 4:3 tiles end at the root edges; the extension tiles reach 0.256 further. */
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    test_client_stubs_set_window_size(3440, 1440);
    rect_t root = SCR_LayoutSceneRect();
    float scale = 3440.0f / CL_Canvas()->scene.w;
    T_ASSERT(!SCR_LayoutHitTest(1, 1439) && !SCR_LayoutHitTest(3439, 1439));
    T_ASSERT(SCR_LayoutHitTest((int)((root.x - 0.256f) * scale) + 2, 1439));
    T_ASSERT(!SCR_LayoutHitTest((int)((root.x - 0.256f) * scale) - 2, 1439));
    T_ASSERT(SCR_LayoutHitTest((int)((root.x + 0.8f + 0.256f) * scale) - 2, 1439));
    T_ASSERT(!SCR_LayoutHitTest((int)((root.x + 0.8f + 0.256f) * scale) + 2, 1439));
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
}

/* Console art masks input only while its server-authored layer is visible. */
TEST(client_canvas, console_texture_input_follows_layer_visibility) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    test_client_stubs_set_window_size(1024, 768);
    cl.playerstate.uiflags = 0;
    parse_retail_console();
    T_ASSERT(SCR_LayoutHitTest(1, 767));
    cl.playerstate.uiflags = 1 << LAYER_CONSOLE;
    T_ASSERT(!SCR_LayoutHitTest(1, 767));
    cl.playerstate.uiflags = 0;
    T_ASSERT(SCR_LayoutHitTest(1, 767));
    SCR_ClearLayoutLayer(LAYER_CONSOLE);
    T_ASSERT(!SCR_LayoutHitTest(1, 767));
}

TEST(client_canvas, world_projection_matches_the_pointer_canvas) {
    size2_t sizes[] = { {1024,768}, {1920,1200}, {1920,1080}, {3440,1440} };
    UICANVASPOLICY policies[] = { UI_CANVAS_STRETCH, UI_CANVAS_EXPAND_CENTER, UI_CANVAS_EXPAND };
    test_client_stubs_init();
    Matrix4_identity(&cl.viewDef.viewProjectionMatrix);
    cl.viewDef.viewport = cl.viewDef.scissor = MAKE(rect_t, 0, 0.22f, 1, 0.76f);
    FOR_LOOP(p, 3) {
        test_client_stubs_set_canvas_policy(policies[p]);
        FOR_LOOP(i, sizeof(sizes) / sizeof(sizes[0])) {
            vec2_t screen;
            test_client_stubs_set_window_size(sizes[i].width, sizes[i].height);
            T_ASSERT(SCR_ProjectWorldPoint(&MAKE(vec3_t, 0, 0, 0), &screen));
            T_FEQ(screen.x, CL_Canvas()->scene.w * 0.5f, 0.0001f); T_FEQ(screen.y, 0.24f, 0.0001f);
            T_ASSERT(SCR_ProjectWorldPoint(&MAKE(vec3_t, 1, 0, 0), &screen));
            T_FEQ(screen.x, SCR_ScreenToUI(sizes[i].width, 0).x, 0.0001f);
            T_ASSERT(!SCR_ProjectWorldPoint(&MAKE(vec3_t, 1.1f, 0, 0), &screen));
        }
    }
}

/* A drag across the 4:3 boundary re-lays out every step and never costs a round trip: what the server authors
 * does not depend on the window, so the client tells it nothing. */
TEST(client_canvas, resize_across_the_4_3_boundary_stays_on_the_client) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    cls.state = ca_active;
    FOR_LOOP(i, 40) {
        test_client_stubs_set_window_size(i & 1 ? 1280 : 1024, i & 1 ? 720 : 768);
        CL_CanvasWindowChanged();
        T_FEQ(SCR_LayoutSceneRect().x, i & 1 ? 0.1333333f : 0.0f, 0.0001f);
    }
    T_STREQ(test_forwarded_command, "");
    T_EQ(cls.netchan.message.cursize, 0);
    cls.state = ca_disconnected;
}

/* An edition switch re-resolves the policy with no window event, and layout follows at once. */
TEST(client_canvas, policy_change_re_resolves_without_a_window_event) {
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    test_client_stubs_set_window_size(1280, 720);
    T_ASSERT(rect_eq(SCR_LayoutSceneRect(), MAKE(rect_t, 0, 0, 0.8f, 0.6f)));
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    T_ASSERT(rect_eq(SCR_LayoutSceneRect(), MAKE(rect_t, 0.1333333f, 0, 0.8f, 0.6f)));
    T_ASSERT(rect_eq(test_client_stubs_ui_scene(), CL_Canvas()->scene));
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    T_ASSERT(rect_eq(SCR_LayoutSceneRect(), MAKE(rect_t, 0, 0, 0.8f, 0.6f)));
}

/* Toggling ui_hud_mode reports ui_hud immediately when active and reverts cleanly to Classic. */
TEST(client_canvas, hud_mode_cvar_syncs_ui_hud_immediately_and_falls_back_at_4_3) {
    test_client_stubs_init();
    Cvar_Set("ui_hud_mode", "0");
    test_client_stubs_set_canvas_policy(UI_CANVAS_STRETCH);
    test_client_stubs_set_window_size(1280, 720);
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    CL_CanvasWriteHud();
    T_EQ(cls.netchan.message.cursize, 0); /* Classic sends nothing ahead of begin */
    cls.state = ca_active;
    T_ASSERT(!CL_Canvas()->full_width);
    T_STREQ(test_forwarded_command, "");

    Cvar_Set("ui_hud_mode", "1");
    CL_CanvasWindowChanged();
    T_ASSERT(CL_Canvas()->full_width);
    T_FEQ(CL_Canvas()->scene.w, 1.0666667f, 0.0001f);
    T_STREQ(test_forwarded_command, "ui_hud 1");
    test_forwarded_command[0] = '\0';

    /* Narrowing to 4:3 in Modern mode falls back cleanly to standard 4:3. */
    test_client_stubs_set_window_size(1024, 768);
    CL_CanvasWindowChanged();
    T_ASSERT(!CL_Canvas()->full_width);
    T_STREQ(test_forwarded_command, "ui_hud 0");
    test_forwarded_command[0] = '\0';

    /* Widening again restores Modern; toggling back to Classic reverts immediately. */
    test_client_stubs_set_window_size(1280, 720);
    CL_CanvasWindowChanged();
    T_ASSERT(CL_Canvas()->full_width);
    T_STREQ(test_forwarded_command, "ui_hud 1");
    test_forwarded_command[0] = '\0';
    Cvar_Set("ui_hud_mode", "0");
    CL_CanvasWindowChanged();
    T_ASSERT(!CL_Canvas()->full_width);
    T_FEQ(CL_Canvas()->scene.w, 0.8f, 0.0001f);
    T_STREQ(test_forwarded_command, "ui_hud 0");
    cls.state = ca_disconnected;
}

/* Dedicated/headless begin paths have no renderer export; CL_CanvasWriteHud must not dereference NULL hooks. */
TEST(client_canvas, write_hud_handles_missing_renderer_hooks_and_writes_modern_before_begin) {
    test_client_stubs_init();
    Cvar_Set("ui_hud_mode", "1");
    test_client_stubs_set_canvas_policy(UI_CANVAS_EXPAND_CENTER);
    test_client_stubs_set_window_size(1280, 720);
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    CL_CanvasWriteHud();
    T_ASSERT(CL_Canvas()->full_width);
    T_ASSERT(cls.netchan.message.cursize > 1);
    T_EQ(cls.netchan.message.data[0], clc_stringcmd);
    T_STREQ((cstring_t)(cls.netchan.message.data + 1), "ui_hud 1");

    size2_t (*saved_win)(void) = re.GetWindowSize;
    void (*saved_scene)(rect_t const *) = re.SetUIScene;
    re.GetWindowSize = NULL;
    re.SetUIScene = NULL;
    Cvar_Set("ui_hud_mode", "0");
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    CL_CanvasWriteHud();
    T_ASSERT(!CL_Canvas()->full_width);
    T_EQ(cls.netchan.message.cursize, 0);
    CL_CanvasWindowChanged();
    re.GetWindowSize = saved_win;
    re.SetUIScene = saved_scene;
}

