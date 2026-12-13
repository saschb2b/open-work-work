/* test_net_minimap_ping_tint.c — an authored minimap ping model is drawn in the ping's colour. 1.29.2 tints its
 * Minimap-Ping.mdl, whose four textures are plain (no team colour), green, red or the pinging player's colour; the
 * client drew the model untinted, so every ping looked the same whatever the game sent (issue #574,
 * docs/games/warcraft-3/alerts-and-minimap-pings.md#measured-in-1292). */
#include "test.h"
#include "../client/client.h"

void test_client_stubs_init(void);

static uint32_t mpt_draws;
static drawMinimapPing_t mpt_ping;

static bool mpt_draw(drawMinimapPing_t const *ping) { mpt_draws++; mpt_ping = *ping; return true; }
static bool mpt_to_minimap(vec2_t const *world, vec2_t *out) { *out = *world; return true; }
static void mpt_minimap(rect_t const *screen, cstring_t map, texture_t const *terrain) {
    (void)screen; (void)map; (void)terrain;
}

TEST(net, minimap_ping_model_is_drawn_in_the_ping_color) {
    uint8_t buf[64];
    sizeBuf_t msg;
    static char model; /* stands for a loaded model: the draw path only hands the pointer on */
    uiFrame_t frame = { .number = 1, .flags.type = FT_MINIMAP };
    __typeof__(re.DrawMinimapPing) old_draw = re.DrawMinimapPing;
    __typeof__(re.WorldToMinimap) old_to_minimap = re.WorldToMinimap;
    __typeof__(re.DrawMinimap) old_minimap = re.DrawMinimap;

    test_client_stubs_init(); CL_ClearMinimap(); cl.time = 1000;
    SZ_Init(&msg, buf, sizeof(buf));
    MSG_WriteByte(&msg, svc_minimap_ping);
    MSG_WriteFloat(&msg, 100.0f); MSG_WriteFloat(&msg, 200.0f); MSG_WriteFloat(&msg, 3.0f);
    MSG_WriteByte(&msg, 10); MSG_WriteByte(&msg, 200); MSG_WriteByte(&msg, 30); MSG_WriteByte(&msg, 255);
    MSG_WriteByte(&msg, MINIMAP_PING_ALERT);
    msg.readcount = 0; CL_ParseServerMessage(&msg);
    T_EQ(CL_MinimapPingCount(), 1);

    cl.minimap_model = (model_t *)(void *)&model;
    re.DrawMinimapPing = mpt_draw; re.WorldToMinimap = mpt_to_minimap; re.DrawMinimap = mpt_minimap;
    mpt_draws = 0;
    CL_LayoutDrawMinimap(&frame, &(rect_t){ 0, 0, 0.16f, 0.16f });
    T_EQ(mpt_draws, 1);
    T_EQ(mpt_ping.tint.r, 10); T_EQ(mpt_ping.tint.g, 200); T_EQ(mpt_ping.tint.b, 30); T_EQ(mpt_ping.tint.a, 255);
    /* The game's renderer opens the ping by its flags from its start (#749). */
    T_EQ(mpt_ping.flags, MINIMAP_PING_ALERT); T_EQ(mpt_ping.start_time, 1000);

    cl.minimap_model = NULL;
    re.DrawMinimapPing = old_draw; re.WorldToMinimap = old_to_minimap; re.DrawMinimap = old_minimap;
    CL_ClearMinimap();
}
