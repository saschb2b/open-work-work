#ifdef BZ_TESTS
/*
 * t_signal_ping_fog.c — an Alt-click signal on a unit pings only a unit its sender sees (#2199, #2138,
 * docs/architecture/fog-leaks.md). The client names the clicked unit by its entity number ("select N"), and the
 * signal pinged that entity's position after checking only that the slot was in use: a forged number pinged the exact
 * spot of any unit in fog, to the sender and its allies, every frame.
 */
#include "t_utils.h"

#define SPF_SIGHT 600.0f // world units; the sender's one unit sees this far from the origin
#define SPF_FAR 2000.0f // world units; far outside it

static uint32_t spf_count;
static vec2_t spf_spot;

static void spf_ping(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)duration; (void)color; (void)flags;
    spf_count++, spf_spot = *position;
}
static void spf_configstring(uint32_t index, cstring_t value) { (void)index; (void)value; }

static edict_t *spf_unit(uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

TEST(wc3_signal_ping_fog, a_signal_on_a_hidden_unit_pings_nothing) {
    __typeof__(gi.MinimapPing) ping = gi.MinimapPing;
    __typeof__(gi.configstring) configstring = gi.configstring;
    cstring_t signal[] = { "signal" };
    char hidden_num[16], seen_num[16];
    edict_t *seen, *hidden;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    G_FowInit(); G_FowConnectPlayer(0);
    spf_unit(0, 0, SPF_SIGHT);
    seen = spf_unit(1, 256.0f, 0);
    hidden = spf_unit(1, SPF_FAR, 0);
    G_FowUpdate();
    gi.MinimapPing = spf_ping, gi.configstring = spf_configstring, spf_count = 0;
    snprintf(hidden_num, sizeof(hidden_num), "%u", (unsigned)(hidden - g_edicts));
    snprintf(seen_num, sizeof(seen_num), "%u", (unsigned)(seen - g_edicts));
    cstring_t forged[] = { "select", hidden_num }, click[] = { "select", seen_num };
    T_ASSERT(G_SignalCommand(&g_edicts[0], 1, signal));
    T_ASSERT(G_SignalCommand(&g_edicts[0], 2, forged));
    T_EQ(spf_count, 0); /* it pinged (2000, 0), where the hidden unit stood */
    T_ASSERT(game.clients[0].cursor_signal); /* still signalling, as after a click on nothing */
    T_ASSERT(G_SignalCommand(&g_edicts[0], 2, click));
    T_EQ(spf_count, 1);
    T_ASSERT(Vector2_distance(&spf_spot, &seen->s.origin2) < 0.01f);
    gi.MinimapPing = ping, gi.configstring = configstring;
    game.clients[0].connected = false;
    G_FowShutdown();
}

#endif
