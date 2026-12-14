#ifdef BZ_TESTS
/*
 * t_sound_point_sight.c — game_export.CanSeePoint, who hears a sound at a point (#2203, #2138,
 * docs/architecture/fog-leaks.md): a player that sees the point, as a unit standing there would be seen; the replay's
 * full view always.
 */
#include "t_utils.h"
#include "common/replay.h"

#define SPS_SIGHT 600.0f // world units; the viewer's one unit sees this far from the origin
#define SPS_NEAR 256.0f // world units; inside that sight
#define SPS_FAR 2000.0f // world units; far outside it

TEST(wc3_sound_point_sight, a_point_is_heard_where_it_is_seen) {
    gameClient_t *client = &game.clients[0];
    edict_t *viewer;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    client->connected = true, client->ps.number = 0, g_edicts[0].client = client;
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(1);
    viewer = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    viewer->svflags |= SVF_MONSTER, viewer->s.player = 0, viewer->health.value = viewer->health.max_value = 100;
    viewer->runtime.sight_radius.day = viewer->runtime.sight_radius.night = SPS_SIGHT;
    G_FowUpdate();
    T_ASSERT(globals.CanSeePoint(0, &MAKE(vec3_t, SPS_NEAR, 0, 0)));
    T_ASSERT(!globals.CanSeePoint(0, &MAKE(vec3_t, SPS_FAR, 0, 0)));
    T_ASSERT(!globals.CanSeePoint(1, &MAKE(vec3_t, SPS_NEAR, 0, 0))); /* Player 1 has nothing there */
    T_ASSERT(globals.CanSeePoint(BZ_REPLAY_OBSERVER, &MAKE(vec3_t, SPS_FAR, 0, 0)));
    client->connected = false;
    G_FowShutdown();
}

#endif
