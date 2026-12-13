#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static edict_t *viewer_peasant(uint32_t owner, vec2_t point) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','p','e','a'), point.x, point.y);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->runtime.sight_radius.day = u->runtime.sight_radius.night = 256;
    u->health.value = u->health.max_value = 220;
    return u;
}

/* terrain-viewers.j (#1143). Only player 0 has a client. Player 1 is the computer and
 * player 2 gets shared sight despite being absent from the playing slots. */
TEST(wc3_terrain_viewers, shared_and_computer_sight_does_not_require_a_connection) {
    vec2_t const start = { 256, 256 }, end = { 896, 896 };
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    uint32_t const saved = level.alliances[0][2];
    level.alliances[0][2] |= 1u << ALLIANCE_SHARED_VISION;
    edict_t *u = viewer_peasant(0, start);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &start), WC3_FOG_STATE_VISIBLE);
    T_EQ(G_FowPointState(1, &start), WC3_FOG_STATE_MASKED);
    T_EQ(G_FowPointState(2, &start), WC3_FOG_STATE_VISIBLE);
    u->s.origin2 = end;
    G_FowUpdate();
    T_EQ(G_FowPointState(2, &start), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(2, &end), WC3_FOG_STATE_VISIBLE);
    u->s.player = 1;
    G_FowUpdate();
    T_EQ(G_FowPointState(2, &end), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(1, &end), WC3_FOG_STATE_VISIBLE);
    u->inuse = false;
    for (uint32_t p = PLAYER_NEUTRAL_AGGRESSIVE; p <= PLAYER_NEUTRAL_PASSIVE; p++) viewer_peasant(p, start);
    G_FowUpdate();
    T_EQ(G_FowPointState(1, &end), WC3_FOG_STATE_FOGGED);
    for (uint32_t p = PLAYER_NEUTRAL_AGGRESSIVE; p <= PLAYER_NEUTRAL_PASSIVE; p++)
        T_EQ(G_FowPointState(p, &start), WC3_FOG_STATE_MASKED);
    T_ASSERT(!level.fow.players[1].client_connected);
    T_ASSERT(!level.fow.players[2].client_connected);
    level.alliances[0][2] = saved;
    G_FowShutdown();
}
#endif
