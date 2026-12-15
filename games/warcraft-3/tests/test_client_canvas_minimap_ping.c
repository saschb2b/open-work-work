#include "client/client.h"
#include "shared/test.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);

static char minimap_asset_handles[2];
static unsigned minimap_asset_loads, minimap_asset_releases;
static model_t *minimap_asset_released;
static rect_t minimap_fills[3];
static unsigned minimap_fill_count;

static model_t *minimap_test_load(cstring_t name) {
    minimap_asset_loads++;
    if (!strcmp(name, "ping.mdx")) return (model_t *)(void *)&minimap_asset_handles[0];
    if (!strcmp(name, "new-ping.mdx")) return (model_t *)(void *)&minimap_asset_handles[1];
    return NULL;
}

static void minimap_test_release(model_t *model) {
    minimap_asset_releases++;
    minimap_asset_released = model;
}

static void minimap_test_configstring(cstring_t value) {
    uint8_t bytes[128];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_configstring);
    MSG_WriteShort(&msg, CS_MINIMAP);
    MSG_WriteString(&msg, value);
    CL_ParseServerMessage(&msg);
}

static void minimap_test_ping(unsigned flags) {
    uint8_t bytes[32];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_minimap_ping);
    MSG_WriteFloat(&msg, 0.1f);
    MSG_WriteFloat(&msg, 0.55f);
    MSG_WriteFloat(&msg, 3.0f);
    MSG_WriteByte(&msg, 40);
    MSG_WriteByte(&msg, 80);
    MSG_WriteByte(&msg, 255);
    MSG_WriteByte(&msg, 255);
    MSG_WriteByte(&msg, flags);
    CL_ParseServerMessage(&msg);
}

static void minimap_test_fill(rect_t const *rect, color32_t color) {
    if (minimap_fill_count < sizeof(minimap_fills) / sizeof(*minimap_fills))
        minimap_fills[minimap_fill_count] = *rect;
    minimap_fill_count++;
}

static void minimap_test_draw(rect_t const *screen, cstring_t map, texture_t const *terrain) {}

static bool minimap_test_project(vec2_t const *point, vec2_t *screen) {
    *screen = *point;
    return true;
}

TEST(client_canvas_minimap_ping, signon_registers_and_reloads_the_minimap_indicator) {
    model_t *first = (model_t *)(void *)&minimap_asset_handles[0];
    model_t *second = (model_t *)(void *)&minimap_asset_handles[1];
    test_client_stubs_init();
    re.LoadModel = minimap_test_load;
    re.ReleaseModel = minimap_test_release;
    minimap_asset_loads = minimap_asset_releases = 0;
    minimap_asset_released = NULL;

    minimap_test_configstring("ping.mdx");
    T_EQ(minimap_asset_loads, 0u);
    CL_RegisterConfigString(CS_MINIMAP);
    T_EQ(minimap_asset_loads, 1u);
    T_EQ(cl.minimap_model, first);
    cl.refresh_prepped = true;
    minimap_test_configstring("ping.mdx");
    T_EQ(minimap_asset_loads, 1u);
    T_EQ(minimap_asset_releases, 0u);
    minimap_test_configstring("new-ping.mdx");
    T_EQ(minimap_asset_loads, 2u);
    T_EQ(minimap_asset_releases, 1u);
    T_EQ(minimap_asset_released, first);
    T_EQ(cl.minimap_model, second);

    /* A fresh signon can replace the resource even if a refresh still holds the old model. */
    cl.refresh_prepped = false;
    minimap_test_configstring("ping.mdx");
    T_EQ(minimap_asset_loads, 2u);
    T_EQ(cl.minimap_model, second);
    CL_RegisterConfigString(CS_MINIMAP);
    T_EQ(minimap_asset_loads, 3u);
    T_EQ(minimap_asset_releases, 2u);
    T_EQ(minimap_asset_released, second);
    T_EQ(cl.minimap_model, first);

    cl.refresh_prepped = true;
    minimap_test_configstring("");
    T_EQ(minimap_asset_loads, 3u);
    T_EQ(minimap_asset_releases, 3u);
    T_EQ(minimap_asset_released, first);
    T_NULL(cl.minimap_model);
}

TEST(client_canvas_minimap_ping, missing_indicator_draws_a_pixel_sized_marker_at_both_canvas_sizes) {
    size2_t const sizes[] = { {1024, 768}, {1920, 1080} };
    uiFrame_t const frame = { .number = 1, .flags.type = FT_MINIMAP };
    rect_t const minimap = { 0, 0.45f, 0.15f, 0.15f };
    test_client_stubs_init();
    re.LoadModel = minimap_test_load;
    re.ReleaseModel = minimap_test_release;
    re.DrawFill = minimap_test_fill;
    re.DrawMinimap = minimap_test_draw;
    re.WorldToMinimap = minimap_test_project;
    minimap_test_configstring("missing.mdx");
    CL_RegisterConfigString(CS_MINIMAP);
    T_NULL(cl.minimap_model);

    FOR_LOOP(i, sizeof(sizes) / sizeof(*sizes)) {
        test_client_stubs_set_window_size(sizes[i].width, sizes[i].height);
        CL_CanvasWindowChanged();
        CL_ClearMinimap();
        cl.time = 1000;
        minimap_test_ping(i ? MINIMAP_PING_EXTRA_EFFECTS : 0);
        minimap_fill_count = 0;
        CL_LayoutDrawMinimap(&frame, &minimap);
        float const px = sizes[i].width / CL_Canvas()->scene.w;
        float const py = sizes[i].height / CL_Canvas()->scene.h;
        T_EQ(minimap_fill_count, i ? 3u : 2u);
        T_FEQ(minimap_fills[0].w * px, 6, 0.001f);
        T_FEQ(minimap_fills[0].h * py, 2, 0.001f);
        T_FEQ(minimap_fills[0].x + minimap_fills[0].w * 0.5f, 0.1f, 0.0001f);
        T_FEQ(minimap_fills[0].y + minimap_fills[0].h * 0.5f, 0.55f, 0.0001f);
        if (i) {
            T_FEQ(minimap_fills[2].w * px, 10, 0.001f);
            T_FEQ(minimap_fills[2].h * py, 1, 0.001f);
        }
    }
    CL_ClearMinimap();
}
