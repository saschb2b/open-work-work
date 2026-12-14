#ifdef BZ_TESTS
/*
 * t_minimap_indicator_once.c — a minimap ping does not rewrite CS_MINIMAP (#2207, #2138,
 * docs/architecture/fog-leaks.md). Every ping wrote the indicator model's configstring, and every new configstring
 * goes to every client, so each player saw the moment any other player got a ping: an attack alert, a finished
 * building, an ally's signal.
 */
#include "t_utils.h"
#include "../g_minimap_markers.h"

static uint32_t mio_writes;
static char mio_value[MAX_PATHLEN];

static void mio_configstring(uint32_t index, cstring_t value) {
    if (index == CS_MINIMAP) mio_writes++, snprintf(mio_value, sizeof(mio_value), "%s", value);
}
static void mio_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)ent, (void)position, (void)duration, (void)color, (void)flags;
}

TEST(wc3_minimap_indicator_once, a_ping_writes_no_configstring) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    __typeof__(gi.configstring) configstring = gi.configstring;
    vec2_t const spot = { 100.0f, 200.0f };
    reset_entities(); setup_test_world();
    g_edicts[0].client = &game.clients[0], g_edicts[0].inuse = true;
    game.clients[0].connected = true, game.clients[0].ps.number = 0;
    gi.MinimapPing = mio_ping, gi.configstring = mio_configstring, mio_writes = 0;
    G_SendMinimapPing(&game.clients[0], &spot, 2.0f, COLOR32_WHITE, 0);
    G_SendMinimapPing(&game.clients[0], &spot, 2.0f, COLOR32_WHITE, 0);
    T_EQ(mio_writes, 0u); /* each ping wrote it, and every client was sent it */
    G_PublishMinimapIndicator(); /* at map load */
    T_EQ(mio_writes, 1u);
    T_STREQ(mio_value, "UI\\Minimap\\Minimap-Ping.mdl");
    gi.MinimapPing = ping, gi.configstring = configstring;
    game.clients[0].connected = false;
}

#endif
