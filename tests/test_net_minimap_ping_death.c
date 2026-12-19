/* test_net_minimap_ping_death.c — the client keeps a minimap ping past its duration while the game's renderer still
 * draws it. 1.29.2 fades a ping out with its model's Death (about 0.2 s) after its duration (#749,
 * docs/games/warcraft-3/alerts-and-minimap-pings.md#the-pings-model); the client dropped every ping at its duration,
 * so the renderer never got to play it. The renderer answers whether anything of the ping is left to draw. */
#include "test.h"
#include "../client/client.h"

void test_client_stubs_init(void);

static uint32_t mpd_draws, mpd_left; /* draws seen; the renderer's answer while cl.time < mpd_left */
static drawMinimapPing_t mpd_ping;

static bool mpd_draw(drawMinimapPing_t const *ping) { mpd_draws++, mpd_ping = *ping; return cl.time < mpd_left; }
static bool mpd_to_minimap(vec2_t const *world, vec2_t *out) { *out = *world; return true; }
static void mpd_minimap(rect_t const *screen, cstring_t map, texture_t const *terrain) {
    (void)screen; (void)map; (void)terrain;
}

static void mpd_send(float duration) {
    uint8_t buf[64];
    sizeBuf_t msg;
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, svc_minimap_ping);
    MSG_WriteFloat(&msg, 100.0f); MSG_WriteFloat(&msg, 200.0f); MSG_WriteFloat(&msg, duration);
    MSG_WriteByte(&msg, 0); MSG_WriteByte(&msg, 255); MSG_WriteByte(&msg, 0); MSG_WriteByte(&msg, 255);
    MSG_WriteByte(&msg, 0);
    msg.readcount = 0; CL_ParseServerMessage(&msg);
}

TEST(net, minimap_ping_stays_while_the_renderer_draws_its_end) {
    static char model; /* stands for a loaded model: the draw path only hands the pointer on */
    uiFrame_t frame = { .number = 1, .flags.type = FT_MINIMAP };
    rect_t const rect = { 0, 0, 0.16f, 0.16f };
    __typeof__(re.DrawMinimapPing) old_draw = re.DrawMinimapPing;
    __typeof__(re.WorldToMinimap) old_to_minimap = re.WorldToMinimap;
    __typeof__(re.DrawMinimap) old_minimap = re.DrawMinimap;

    test_client_stubs_init(); CL_ClearMinimap(); cl.time = 1000;
    re.DrawMinimapPing = mpd_draw; re.WorldToMinimap = mpd_to_minimap; re.DrawMinimap = mpd_minimap;
    cl.minimap_model = (model_t *)(void *)&model;
    mpd_send(2.0f);
    mpd_left = 3333, mpd_draws = 0;
    cl.time = 3100; /* past the 2 s: the renderer is fading it out */
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(mpd_draws, 1);
    T_EQ(mpd_ping.start_time, 1000); T_EQ(mpd_ping.end_time, 3000);
    T_EQ(CL_MinimapPingCount(), 1);
    cl.time = 3333; /* the renderer has nothing left: the slot is free */
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(CL_MinimapPingCount(), 0);
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(mpd_draws, 2);

    /* Without a model the generic marker ends at the duration. */
    cl.minimap_model = NULL; cl.time = 1000;
    mpd_send(2.0f);
    cl.time = 3000;
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(CL_MinimapPingCount(), 0);

    /* #2108: cl.time stands in a pause. A marker that arrives in one, and one from before it, run out on the HUD's
     * clock; both stayed until the pause ended. */
    cl.time = 1000;
    mpd_send(2.0f);
    cl.viewDef.hud_ahead = 1000;
    mpd_send(2.0f);
    cl.viewDef.hud_ahead = 2000;
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(CL_MinimapPingCount(), 1);
    cl.viewDef.hud_ahead = 3000;
    CL_LayoutDrawMinimap(&frame, &rect);
    T_EQ(CL_MinimapPingCount(), 0);
    cl.viewDef.hud_ahead = 0;

    re.DrawMinimapPing = old_draw; re.WorldToMinimap = old_to_minimap; re.DrawMinimap = old_minimap;
    CL_ClearMinimap();
}
